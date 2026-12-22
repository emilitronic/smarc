// **********************************************************************
// smesh/tests/unit/dma/tb_dma_reader_stream.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Oct 1 2026

// Check streamed rows, masks, and backpressure on real memory reads.

#include <cascade/Cascade.hpp>
#include <descore/Parameter.hpp>

#include "DmaReader.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>

namespace {

constexpr std::uint64_t kBase = 0x80001000;
constexpr unsigned kCols = 5 * smesh::kDim + 2;
constexpr unsigned kRows = 6;
constexpr unsigned kBeats = (kCols + smesh::kMemBeatBytes - 1) / smesh::kMemBeatBytes;
constexpr unsigned kRequests = smesh::kDefaultConfig.max_in_flight_mem_reqs + 2;
constexpr unsigned kTotalBeats = kBeats + kRequests - 1;
constexpr unsigned kTotalRows = kRows + kRequests - 1;

class Driver : public Component {
  DECLARE_COMPONENT(Driver);

 public:
  Driver(std::string name, COMPONENT_CTOR);

  Clock(clk);
  FifoOutput(smesh::DmaReadReq, req_out);
  Input(bit, resp_val);
  Input(smesh::DmaReadResp, resp_bits);
  Output(bit, resp_rdy);
  Input(u16, mem_delivered);
  Output(u16, cycle);

  void updateRequest();
  void updateReady();
  void updateCheck();
  void reset();
  bool passed() const;

 private:
  Register(u16, cycle_D_);
  unsigned sent_ = 0;
  bool saw_early_row_ = false;
  bool saw_stall_ = false;
  bool data_ok_ = true;
  unsigned received_ = 0;
};

Driver::Driver(std::string /*name*/, IMPL_CTOR) {
  cycle <= cycle_D_;
  UPDATE(updateRequest).writes(req_out);
  UPDATE(updateReady).reads(cycle).writes(resp_rdy);
  UPDATE(updateCheck).reads(cycle, resp_val, resp_bits, resp_rdy, mem_delivered)
      .writes(cycle_D_);
}

void Driver::updateRequest() {
  if (Sim::state == Sim::SimResetting || sent_ == kRequests || req_out.full()) return;
  smesh::DmaReadReq req{};
  req.vaddr = kBase + (sent_ == 0 ? 0 : 64 + (sent_ - 1) * 8);
  req.laddr = smesh::makeSpAddr(sent_ == 0 ? 2 : 8 + sent_ - 1);
  req.cols = u16(sent_ == 0 ? kCols : 2);
  req.block_stride = 1;
  req.scale = 0x3f800000u;
  req.cmd_id = sent_ % 2 == 0 ? 7 : 8;
  req_out.push(req);
  ++sent_;
}

void Driver::updateReady() {
  resp_rdy = bit(cycle >= 35);
}

void Driver::updateCheck() {
  if (Sim::state == Sim::SimResetting) return;
  cycle_D_ = u16(static_cast<std::uint16_t>(*cycle) + 1);
  if (resp_val == 0) return;

  if (received_ == 0 && mem_delivered < kTotalBeats) saw_early_row_ = true;
  if (resp_rdy == 0) saw_stall_ = true;
  const auto& row = *resp_bits;
  const bool first = received_ < kRows;
  const auto job = first ? 0 : received_ - kRows + 1;
  const unsigned cols = first ? std::min<unsigned>(smesh::kDim, kCols - received_ * smesh::kDim) : 2;
  const auto address = smesh::makeSpAddr(2 + received_);
  const auto element_bytes = sizeof(smesh::Elem);
  data_ok_ &= received_ < kTotalRows && row.laddr.raw == address.raw &&
              static_cast<unsigned>(row.len) == cols &&
              static_cast<std::uint32_t>(row.mask) == (1u << cols) - 1u &&
              static_cast<unsigned>(row.bytes_read) == cols * element_bytes &&
              row.cmd_id == (job % 2 == 0 ? 7 : 8) && row.last == 1 && row.has_acc_bitwidth == 0 &&
              row.scale == 0x3f800000u && row.repeats == 0;
  for (unsigned byte = 0; byte < row.data.size(); ++byte) {
    const auto expected = byte >= cols * element_bytes
        ? 0u : (0x20 + (first ? received_ * smesh::kDim : 64 + (job - 1) * 8) + byte) & 0xffu;
    data_ok_ &= row.data[byte] == expected;
  }
  if (resp_rdy == 1) ++received_;
}

void Driver::reset() {
  cycle_D_.reset(0);
  resp_rdy.reset(0);
  sent_ = 0;
  saw_early_row_ = false;
  saw_stall_ = false;
  data_ok_ = true;
  received_ = 0;
}

bool Driver::passed() const {
  return sent_ == kRequests && saw_early_row_ && saw_stall_ && data_ok_ && received_ == kTotalRows;
}

class Memory : public Component {
  DECLARE_COMPONENT(Memory);

 public:
  Memory(std::string name, COMPONENT_CTOR);

  Clock(clk);
  FifoInput(smem::MemReq, req_in);
  FifoOutput(smem::MemResp, resp_out);
  Input(u16, cycle);
  Output(u16, delivered);

  void updateResponse();
  void updateAccept();
  void reset();
  bool passed() const;

 private:
  struct PendingBeat {
    bit valid = 0;
    smem::MemReq req{};
    u16 due = 0;
  };
  using Pending = std::array<PendingBeat, kTotalBeats>;

  Output(Pending, pending_Q_);
  Register(Pending, pending_D_);
  Output(u16, response_slot_);
  Output(u16, requested_Q_);
  Register(u16, requested_D_);
  Register(u16, delivered_D_);
  bool requests_ok_ = true;
  bool saw_overlap_ = false;
  bool saw_reorder_ = false;
  bool saw_request_overlap_ = false;
};

Memory::Memory(std::string /*name*/, IMPL_CTOR) {
  pending_Q_ <= pending_D_;
  requested_Q_ <= requested_D_;
  delivered <= delivered_D_;
  UPDATE(updateResponse).reads(pending_Q_, cycle, resp_out, delivered)
      .writes(resp_out, response_slot_, delivered_D_);
  UPDATE(updateAccept).reads(pending_Q_, response_slot_, req_in, cycle, requested_Q_)
      .writes(pending_D_, requested_D_);
}

void Memory::updateResponse() {
  response_slot_ = kTotalBeats;
  const auto pending = *pending_Q_;
  if (resp_out.full()) return;
  unsigned slot = 0;
  while (slot < kTotalBeats && (pending[slot].valid == 0 || cycle < pending[slot].due)) ++slot;
  if (slot == kTotalBeats) return;
  const auto& req = pending[slot].req;
  smem::MemResp resp{};
  resp.id = req.id;
  for (unsigned byte = 0; byte < static_cast<std::uint16_t>(req.size); ++byte) {
    const auto offset = static_cast<std::uint64_t>(req.addr) - kBase + byte;
    resp.rdata |= std::uint64_t{(0x20 + offset) & 0xffu} << (8 * byte);
  }
  resp_out.push(resp);
  response_slot_ = slot;
  for (unsigned earlier = 0; earlier < slot; ++earlier) {
    if (pending[earlier].valid == 1) saw_reorder_ = true;
  }
  delivered_D_ = u16(static_cast<std::uint16_t>(*delivered) + 1);
}

void Memory::updateAccept() {
  auto pending = *pending_Q_;
  const auto returned = unsigned(*response_slot_);
  if (returned < kTotalBeats) pending[returned].valid = 0;
  if (req_in.empty()) {
    if (returned < kTotalBeats) pending_D_ = pending;
    return;
  }
  const auto req = req_in.pop();
  const unsigned index = static_cast<std::uint16_t>(*requested_Q_);
  assert_always(index < kTotalBeats, "Unexpected extra DMA memory request");
  const auto offset = index < kBeats ? index * smesh::kMemBeatBytes : 64 + (index - kBeats) * 8;
  requests_ok_ &= req.write == 0 &&
                  static_cast<std::uint64_t>(req.addr) == kBase + offset &&
                  static_cast<std::uint16_t>(req.size) ==
                      (index < kBeats ? std::min<unsigned>(smesh::kMemBeatBytes, kCols - offset) : 2);
  for (const auto& beat : pending) {
    if (beat.valid == 1) {
      saw_overlap_ = true;
      requests_ok_ &= beat.req.id != req.id;
    }
  }
  if (index >= kBeats && pending[kBeats - 1].valid == 1) saw_request_overlap_ = true;
  pending[index].valid = 1;
  pending[index].req = req;
  // Return beat 1 before beat 0, but leave the final beat outstanding.
  pending[index].due = u16(static_cast<std::uint16_t>(*cycle) +
      (index == 0 ? 10 : index == kBeats - 1 ? 25 : 2));
  pending_D_ = pending;
  requested_D_ = u16(index + 1);
}

void Memory::reset() {
  pending_D_.reset(Pending{});
  requested_D_.reset(0);
  delivered_D_.reset(0);
  response_slot_.reset(kTotalBeats);
  requests_ok_ = true;
  saw_overlap_ = false;
  saw_reorder_ = false;
  saw_request_overlap_ = false;
}

bool Memory::passed() const {
  return requests_ok_ && saw_overlap_ && saw_reorder_ && saw_request_overlap_ &&
      requested_Q_ == kTotalBeats && delivered == kTotalBeats;
}

} // namespace

int main(int argc, char* argv[]) {
  descore::parseTraces(argc, argv);
  Parameter::parseCommandLine(argc, argv);
  Sim::parseDumps(argc, argv);

  Driver driver("Driver");
  Memory memory("Memory");
  smesh::DmaReader reader("DmaReader");
  reader.req_in << driver.req_out;
  memory.req_in << reader.mem_req;
  reader.mem_resp << memory.resp_out;
  driver.resp_val << reader.resp_val;
  driver.resp_bits << reader.resp_bits;
  reader.resp_rdy << driver.resp_rdy;
  driver.mem_delivered << memory.delivered;
  memory.cycle << driver.cycle;

  Clock clk;
  driver.clk << clk;
  memory.clk << clk;
  reader.clk << clk;
  clk.generateClock();

  Cascade::params.MaxResetIterations = 1;
  Sim::init();
  Sim::reset();
  for (int step = 0; step < 100; ++step) Sim::run();
  const bool pass = driver.passed() && memory.passed();
  std::printf("[DMA_READER_STREAM] %s beat=%zu\n",
              pass ? "PASS" : "FAIL", smesh::kMemBeatBytes);
  return pass ? 0 : 1;
}
