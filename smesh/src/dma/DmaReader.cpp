// **********************************************************************
// smesh/src/dma/DmaReader.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jul 6 2026
/*
Not unreasonably minimal DMA reader implementation.

Configurations in: 
smesh/include/common/SmeshConfig.hpp (dma_max_bytes, mem_beat_bytes) and 
smesh/include/common/SmeshTypes.hpp (kMemBeatBytes=mem_beat_bytes)
*/

#include "DmaReader.hpp"

#include <algorithm>

namespace smesh {

DmaReader::DmaReader(std::string /*name*/, IMPL_CTOR) {
  pending_Q_ <= pending_D_;
  state_Q_   <= state_D_;
  UPDATE(updateRespView).reads(pending_Q_).writes(resp_val, resp_bits);
  UPDATE(update).reads(req_in, mem_resp, pending_Q_, state_Q_, resp_rdy)
      .writes(mem_req, pending_D_, state_D_);
}

void DmaReader::updateRespView() {
  const auto pending = *pending_Q_;
  resp_val  = bit(pending.count != 0);
  resp_bits = pending.count != 0 ? pending.first : DmaReadResp{};
}

void DmaReader::update() {
  auto pending         = *pending_Q_;
  auto state           = *state_Q_;
  auto pending_count   = static_cast<unsigned>(static_cast<std::uint8_t>(pending.count));
  bool pending_changed = false;
  bool state_changed   = false;

  // remove completed row from pending buffer if consumer ready to accept it
  if (pending_count > 0 && resp_rdy == 1) {
    pending.first  = pending_count == 2 ? pending.second : DmaReadResp{};
    pending.second = DmaReadResp{};
    --pending_count;
    pending_changed = true;
  }

  // Save each memory response in the slot identified by its transaction ID.
  if (!mem_resp.empty()) {
    const auto resp = mem_resp.pop();
    const auto id = static_cast<std::uint16_t>(resp.id);
    const auto slot = id / kBeatSlots;
    const auto beat = id % kBeatSlots;
    const auto offset = beat * kMemBeatBytes;
    assert_always(slot < kRequestSlots && state.outstanding > 0 &&
                  (slot + kRequestSlots - state.head) % kRequestSlots < state.count,
                  "DmaReader response for inactive request slot");
    auto& request = state.requests[slot];
    assert_always(offset < request.bytes_requested && request.beats[beat].valid == 0 &&
                  (slot != state.head || (offset >= state.bytes_received &&
                   !(state.beat_bytes != 0 && beat == state.bytes_received / kMemBeatBytes))),
                  "DmaReader unexpected memory response ID");
    assert_always(static_cast<std::uint8_t>(resp.err) == 0, "DmaReader memory response reported an error");
    request.beats[beat].data = static_cast<std::uint64_t>(resp.rdata);
    request.beats[beat].valid = 1;
    --state.outstanding;
    state_changed = true;
    trace("dma_reader: response data=0x%llx xact_id=%u cmd_id=%u outstanding=%u\n",
          static_cast<unsigned long long>(resp.rdata), unsigned(id),
          unsigned(request.active.cmd_id), unsigned(state.outstanding));
  }

  // Feed the row assembler the next beat in address order, not arrival order.
  auto& head = state.requests[state.head];
  const auto next_beat = state.bytes_received / kMemBeatBytes;
  if (state.count != 0 && state.beat_bytes == 0 &&
      state.bytes_received < head.total_bytes && head.beats[next_beat].valid == 1) {
    state.beat_data   = head.beats[next_beat].data;
    state.beat_bytes  = static_cast<std::uint16_t>(std::min<std::size_t>(
        kMemBeatBytes, head.total_bytes - state.bytes_received));
    state.beat_offset = 0;
    head.beats[next_beat].valid = 0;
    state_changed = true;
  }

  const auto element_bytes = head.active.has_acc_bitwidth == 1 ? sizeof(Acc) : sizeof(Elem);
  const auto row_bytes     = kDim * element_bytes; // bytes that make up a complete row

  // assemble received data: move bytes from saved memory beat into current o/p row one byte at a time
  // stop when beat is consumed or two-entry o/p buffer is full (pending_count == 2)
  while (state.beat_offset < state.beat_bytes && pending_count < 2) {
    //select next byte from beat and place it in next available position in row_data
    state.row_data[state.row_fill++] = static_cast<std::uint8_t>(state.beat_data >> (8 * state.beat_offset++));
    ++state.bytes_received;
    state_changed = true;
    // when row is filled or all bytes for active req have been received, form a DmaReadResp and place it in pending buffer
    if (state.row_fill == row_bytes || state.bytes_received == head.total_bytes) {
      const auto cols      = state.row_fill / element_bytes; // how many elements are present
      const auto row_index = (state.bytes_received - state.row_fill) / row_bytes;
      DmaReadResp row{};
      row.data             = state.row_data;
      row.laddr            = head.active.laddr + row_index * static_cast<std::uint16_t>(head.active.block_stride);
      row.mask             = u32((std::uint64_t{1} << cols) - 1u);
      row.has_acc_bitwidth = head.active.has_acc_bitwidth;
      row.scale            = head.active.scale;
      row.repeats          = head.active.repeats;
      row.len              = u16(cols);
      row.bytes_read       = u16(state.row_fill);
      row.pixel_repeats    = head.active.pixel_repeats;
      row.cmd_id           = head.active.cmd_id;
      row.last             = 1;
      // append completed row to pending buffer
      if (pending_count == 0) pending.first = row;
      else pending.second = row;
      ++pending_count;
      pending_changed      = true;
      state.row_data       = {}; // clear partial-row buffer so subsequent bytes can form next row
      state.row_fill       = 0;
      trace("dma_reader: row addr=0x%x cols=%u bytes=%u cmd_id=%u\n",
            static_cast<unsigned>(row.laddr.raw), static_cast<unsigned>(cols),
            static_cast<unsigned>(row.bytes_read), static_cast<unsigned>(row.cmd_id));
    }
  }

  // detect that every byte in currently saved mem beat has been consumed by row-assembly loop
  // when beat_offset = beat_bytes, all req'd bytes from resp have been read
  if (state.beat_bytes != 0 && state.beat_offset == state.beat_bytes) {
    state.beat_bytes  = 0; // no saved beat left to process
    state.beat_offset = 0; // reset offset for next resp beat
    state_changed     = true;
  }

  // Retire the head after all its bytes have reached the output row buffer.
  if (state.count != 0 && state.bytes_received == head.total_bytes && state.beat_bytes == 0) {
    trace("dma_reader: retire slot=%u cmd_id=%u\n", unsigned(state.head), unsigned(head.active.cmd_id));
    state.head = (state.head + 1) % kRequestSlots;
    --state.count;
    state.bytes_received = 0;
    state_changed      = true;
  }
  
  // Capture the next read request into a free slot at the tail of the queue.
  if (state.count < kRequestSlots && !req_in.empty()) {
    const auto tail = (state.head + state.count) % kRequestSlots;
    auto& request = state.requests[tail];
    request = RequestSlot{};
    request.active = req_in.pop();
    assert_always(request.active.all_zeros == 0,
                  "Zero-fill requests must use ZeroWriter, not DmaReader");
    const auto bytes_per_element = request.active.has_acc_bitwidth == 1 ? sizeof(Acc) : sizeof(Elem);
    request.total_bytes = static_cast<std::uint32_t>(request.active.cols) * bytes_per_element;
    assert_always(request.total_bytes > 0 && request.total_bytes <= kMaxReadBytes, "DmaReader request exceeds its configured row capacity");
    assert_always(request.active.cols <= kDim || request.active.block_stride > 0, "DmaReader needs a local block stride for multi-row requests");
    ++state.count;
    state_changed                = true;
    trace("dma_reader: accept slot=%u cmd_id=%u bytes=%u\n", unsigned(tail),
          unsigned(request.active.cmd_id), unsigned(request.total_bytes));
  }

  // Issue one beat from the oldest request that still needs memory requests.
  // Requests whose beats are all issued do not block younger requests.
  if (state.outstanding < kDefaultConfig.max_in_flight_mem_reqs && !mem_req.full()) {
    for (std::size_t n = 0; n < state.count; ++n) {
      const auto slot = (state.head + n) % kRequestSlots;
      auto& request = state.requests[slot];
      if (request.bytes_requested == request.total_bytes) continue;
      const auto beat_bytes = static_cast<std::uint16_t>(std::min<std::size_t>(kMemBeatBytes, request.total_bytes - request.bytes_requested));
      smem::MemReq req{};
      req.addr  = request.active.vaddr + request.bytes_requested;
      req.size  = u16(beat_bytes);
      req.write = false;
      req.id    = u16(slot * kBeatSlots + request.bytes_requested / kMemBeatBytes);
      mem_req.push(req);
      ++state.outstanding;
      request.bytes_requested += beat_bytes;
      state_changed = true;
      trace("dma_reader: read addr=0x%llx bytes=%u xact_id=%u cmd_id=%u outstanding=%u\n",
            static_cast<unsigned long long>(req.addr), static_cast<unsigned>(req.size),
            static_cast<unsigned>(req.id), unsigned(request.active.cmd_id), unsigned(state.outstanding));
      break;
    }
  }

  if (pending_changed) {
    pending.count = u8(pending_count);
    pending_D_    = pending;
  }
  if (state_changed) {
    state_D_ = state;
  }
}

void DmaReader::reset() {
  pending_D_.reset(PendingRows{});
  state_D_.reset(ReaderState{});
  resp_val.reset(0);
  resp_bits.reset(DmaReadResp{});
}

} // namespace smesh
