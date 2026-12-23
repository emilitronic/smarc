// **********************************************************************
// smesh/tests/integration/rs_to_mem/tb_ex_reconfig_tags.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Check ExCtrl reconfiguration and SPAD read tags through the full system.

#include "tb_rs_to_mem_harness.hpp"
#include "tb_rs_to_mem_monitor.hpp"
#include "tb_rs_to_mem_perf.hpp"

#include <array>
#include <cstdio>
#include <deque>
#include <vector>

namespace {
using namespace smesh;
using namespace smesh::tb;

struct FormatCase {
  const char* name;
  std::uint64_t config_bits;
  unsigned act_tag;
  unsigned wgt_tag;
};

// The mul_pre program reads A from bank 0, the addend (physical B)
// from bank 1, and the weights (physical D) from banks 2 and 3.
struct ReadTagMonitor {
  std::array<std::vector<unsigned>, kSpBanks> expected_tags;
  std::array<std::deque<SpadBankReadReq>, kSpBanks> pending;
  std::array<unsigned, kSpBanks> requests{};
  std::array<unsigned, kSpBanks> responses{};
  bool ok = true;

  ReadTagMonitor(const FormatCase& first, const FormatCase& second) {
    for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
      // Bank 3 supplies the first PRELOAD; bank 2 supplies the second.
      if (bank != 2)
        expected_tags[bank].insert(expected_tags[bank].end(), kDim,
                                   bank == 0 ? first.act_tag : first.wgt_tag);
      if (bank != 3)
        expected_tags[bank].insert(expected_tags[bank].end(), kDim,
                                   bank == 0 ? second.act_tag : second.wgt_tag);
    }
  }

  void sample(const ExCtrl& ex, const RsMemTestCase& test) {
    for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
      if (ex.spad_read_req_val[bank] == 1 && ex.spad_read_req_rdy[bank] == 1) {
        const auto req = *ex.spad_read_req_bits[bank];
        const unsigned expected_tag = requests[bank] < expected_tags[bank].size()
            ? expected_tags[bank][requests[bank]] : 0xffffu;
        ++requests[bank];
        if (req.tag.bits != expected_tag || req.from_dma != 0) {
          std::printf("FAIL: request bank=%zu tag=0x%03x expected=0x%03x\n",
                      bank, unsigned(req.tag.bits), expected_tag);
          ok = false;
        }
        pending[bank].push_back(req);
      }

      // These ExCtrl inputs are wired directly to SpadReadRoute's outputs.
      if (ex.spad_read_resp_val[bank] == 1 && ex.spad_read_resp_rdy[bank] == 1) {
        const auto resp = *ex.spad_read_resp_bits[bank];
        const unsigned expected_tag = responses[bank] < expected_tags[bank].size()
            ? expected_tags[bank][responses[bank]] : 0xffffu;
        ++responses[bank];
        if (pending[bank].empty()) {
          std::printf("FAIL: response without a request on bank %zu\n", bank);
          ok = false;
          continue;
        }
        const auto req = pending[bank].front();
        pending[bank].pop_front();
        const auto addr = makeSpAddr(bank * kSpBankRows + unsigned(req.addr));
        bool data_matches = false;
        for (const auto& row : test.spad_rows) {
          if (row.laddr.raw == addr.raw) data_matches = resp.data == row.data;
        }
        if (resp.tag.bits != expected_tag || resp.tag.bits != req.tag.bits ||
            resp.laddr.raw != addr.raw || resp.from_dma != 0 || !data_matches) {
          std::printf("FAIL: response bank=%zu addr=%u tag=0x%03x expected=0x%03x\n",
                      bank, unsigned(resp.laddr.raw), unsigned(resp.tag.bits), expected_tag);
          ok = false;
        }
      }
    }
  }

  bool complete() const {
    if (!ok) return false;
    for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
      const auto expected = expected_tags[bank].size();
      if (requests[bank] != expected || responses[bank] != expected || !pending[bank].empty())
        return false;
    }
    return true;
  }
};
} // namespace

int main() {
  using namespace smesh;
  using namespace smesh::tb;
  // Literal expected tags are independent of the implementation's packing logic.
  const FormatCase cases[] = {
      {"mode_zero", 0, 0x008, 0x008},
      {"projected", (1ull << 6) | (1ull << 5) | (1ull << 12) | (1ull << 31), 0x00c, 0x01c},
      {"direct_fp6", (1ull << 6) | (1ull << 10) | (1ull << 31), 0xc08, 0x008},
  };
  const FormatCase baseline{"baseline_reconfig", 0, 0, 0};
  auto test = makeMulPreCase();
  const auto original_program = test.program;
  const auto config_rs1 = static_cast<std::uint64_t>(test.program[0].rs1);
  Clock clk;
  RsMemHarnessInstance harness(test, "MxTag_", clk);
  RsMemMonitor monitor(harness.smesh());
  clk.generateClock();
  Cascade::params.MaxResetIterations = 1;
  Sim::init();

  bool ok = true;
  std::uint64_t reference_cycles = 0;
  for (unsigned trial = kDefaultConfig.use_mx ? 0 : 4; trial < 5; ++trial) {
    const bool changing = trial >= 3;
    const auto& first = !kDefaultConfig.use_mx ? baseline : cases[trial == 3 ? 1 : trial == 4 ? 0 : trial];
    const auto& second = !kDefaultConfig.use_mx ? baseline : cases[trial == 3 ? 2 : trial == 4 ? 0 : trial];
    test.program = original_program;
    test.expected_completion_tags = {0, 1, 2, 3, 4};
    test.program[0].rs1 = config_rs1 | first.config_bits;
    if (changing) {
      // CONFIG_EX, PRELOAD, COMPUTE, CONFIG_EX, PRELOAD, COMPUTE.
      auto config = original_program[0];
      config.rs1 = config_rs1 | second.config_bits;
      test.program.insert(test.program.begin() + 3, config);
      test.expected_completion_tags = {0, 1, 2, 3, 4, 5};
    }
    Sim::reset();
    monitor.reset();
    harness.initializeMemoryImages();
    RsMemPerfStats performance;
    performance.reset();
    ReadTagMonitor tags(first, second);
    int second_config_cycle = -1;
    int first_compute_last_read = -1;
    unsigned flushes = 0;
    int drain = 0;
    for (int cycle = 0; cycle < test.max_cycles; ++cycle) {
      Sim::run();
      monitor.sample();
      const auto before = tags.requests[0];
      tags.sample(harness.smesh().exCtrl(), test);
      const auto& ex = harness.smesh().exCtrl();
      if (ex.mesher_req_val == 1 && ex.mesher_req_rdy == 1 && ex.mesher_req_bits->flush != 0) {
        ++flushes;
        tags.ok &= ex.mesher_req_bits->flush == 1 && ex.mesher_req_bits->total_rows == kDim &&
                   ex.mesher_req_bits->tag.rs_tag_valid == 0;
      }
      if (before < kDim && tags.requests[0] == kDim) first_compute_last_read = cycle;
      if (changing && second_config_cycle < 0) {
        // RS allocation proves that the second CONFIG_EX has already passed
        // the front-end tagger, regardless of when ExCtrl executes it.
        for (std::size_t slot = 0; slot < kRsExecuteEntries; ++slot) {
          const auto& entry = harness.smesh().rs().executeEntry(slot);
          if (entry.valid && entry.rs_tag == 3 && entry.is_config) {
            second_config_cycle = cycle;
            break;
          }
        }
      }
      const bool complete = harness.activityComplete();
      performance.sample(harness.inputCommandAccepted(), complete);
      drain = complete ? drain + 1 : 0;
      if (drain >= test.drain_cycles) break;
    }
    const auto cycles = performance.counters().value(SmeshPerfEvent::ExecutionCycles);
    if (reference_cycles == 0) reference_cycles = cycles;
    const bool mode_change_exercised = second_config_cycle >= 0 &&
                                       second_config_cycle < first_compute_last_read;
    const bool passed = tags.complete() && harness.activityComplete() &&
                        harness.passed(monitor) && cycles != 0 &&
                        (changing ? mode_change_exercised && flushes > 0 :
                                    cycles == reference_cycles && flushes == 0);
    std::printf("[EX_RECONFIG_TAGS] %s %s act=0x%03x->0x%03x wgt=0x%03x->0x%03x cycles=%llu responses=[%u,%u,%u,%u]\n",
                passed ? "PASS" : "FAIL", !kDefaultConfig.use_mx ? baseline.name :
                    trial == 4 ? "zero_mode_reconfig" : changing ? "mode_change" : first.name,
                first.act_tag, second.act_tag, first.wgt_tag, second.wgt_tag,
                static_cast<unsigned long long>(cycles), tags.responses[0], tags.responses[1],
                tags.responses[2], tags.responses[3]);
    if (changing)
      std::printf("  second_config_alloc_cycle=%d first_compute_last_read_cycle=%d flushes=%u\n",
                  second_config_cycle, first_compute_last_read, flushes);
    if (!passed) harness.report(monitor);
    ok &= passed;
  }

  if (kDefaultConfig.use_mx) return ok ? 0 : 1;

  // OS arithmetic is not implemented. Exercise only the accepted flush
  // control packet after an OS preload with a real C destination.
  test.program = {original_program[0], original_program[1], original_program[2], original_program[0]};
  test.program[0].rs1 = packConfigExRs1(1, true, false, kExDataflowOS);
  Sim::reset();
  harness.initializeMemoryImages();
  bool saw_flush = false;
  for (int cycle = 0; cycle < test.max_cycles; ++cycle) {
    Sim::run();
    const auto& ex = harness.smesh().exCtrl();
    if (ex.mesher_req_val == 1 && ex.mesher_req_rdy == 1 && ex.mesher_req_bits->flush == 1) {
      const auto req = *ex.mesher_req_bits;
      saw_flush = req.pe_control.dataflow == kExDataflowOS && req.pe_control.propagate == 1 &&
                  req.total_rows == kDim && req.tag.addr.is_garbage() && req.tag.rs_tag_valid == 0;
      std::printf("[EX_FLUSH_PROPAGATE] %s cycle=%d propagate=%u rows=%u\n",
                  saw_flush ? "PASS" : "FAIL", cycle, unsigned(req.pe_control.propagate), req.total_rows);
      break;
    }
  }
  if (!saw_flush) std::printf("FAIL: expected OS flush control packet\n");
  ok &= saw_flush;
  return ok ? 0 : 1;
}
