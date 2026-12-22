// **********************************************************************
// smesh/tests/unit/loop_matmul/tb_loop_matmul_st_blocked.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Check that a store-only loop cannot overtake an older compute loop.

#include <cascade/Cascade.hpp>
#include <descore/Parameter.hpp>

#include "LoopMatmul.hpp"
#include "SmeshCommand.hpp"

#include <array>
#include <cstdio>

namespace {

using smesh::SmeshFunct;
using smesh::SmeshQueuedCmd;

BoolParameter(to_spad, false, "Generate STORE_SPAD instead of MVOUT");
BoolParameter(skip_ex, true, "Skip execute in the second loop");

SmeshQueuedCmd command(SmeshFunct funct, std::uint64_t rs1, std::uint64_t rs2) {
  SmeshQueuedCmd value{};
  value.cmd.funct = static_cast<std::uint32_t>(funct);
  value.cmd.rs1 = rs1;
  value.cmd.rs2 = rs2;
  return value;
}

class Driver : public Component {
  DECLARE_COMPONENT(Driver);
 public:
  Driver(bool spad, bool skip, COMPONENT_CTOR);
  Clock(clk);
  Output(bit, in_val);
  Output(SmeshQueuedCmd, in_bits);
  Input(bit, in_rdy);
  Input(bit, out_val);
  Input(SmeshQueuedCmd, out_bits);
  Output(bit, out_rdy);
  Output(u8, ld_completed);
  Output(u8, ex_completed);
  Output(u8, st_completed);

  void drive();
  void advance();
  void returnCredit();
  void reset();

 private:
  std::array<SmeshQueuedCmd, 12> program_{};
  Output(u16, pos_Q_);
  Register(u16, pos_D_);
  Output(u16, cycle_Q_);
  Register(u16, cycle_D_);
  Output(u8, credit_Q_);
  Register(u8, credit_D_);
};

Driver::Driver(bool spad, bool skip, IMPL_CTOR) {
  // The first loop computes into Accum without storing. The second either
  // stores that result directly or performs another computation before storing.
  const auto bounds = (2ull << 32) | (1ull << 16) | 1ull;
  program_ = {{
      command(SmeshFunct::LoopWsBounds, 0, bounds),
      command(SmeshFunct::LoopWsAddrsAb, 0x1000, 0x2000),
      command(SmeshFunct::LoopWsAddrsDc, 0, 0),
      command(SmeshFunct::LoopWsStridesAb, 2 * smesh::kDim, smesh::kDim),
      command(SmeshFunct::LoopWsStridesDc, smesh::kDim, smesh::kDim),
      command(SmeshFunct::LoopWs, 0, 1ull << 7),
      command(SmeshFunct::LoopWsBounds, 0, bounds),
      command(SmeshFunct::LoopWsAddrsAb, skip ? 0 : 0x5000, skip ? 0 : 0x6000),
      command(SmeshFunct::LoopWsAddrsDc, 0, spad ? 0 : 0x8000),
      command(SmeshFunct::LoopWsStridesAb, 2 * smesh::kDim, smesh::kDim),
      command(SmeshFunct::LoopWsStridesDc, smesh::kDim, smesh::kDim),
      command(SmeshFunct::LoopWs, 0,
              (skip ? 0x78ull : 1ull << 5) |
              (spad ? (1ull << 9) | (16ull << 32) : 0)),
  }};

  pos_Q_ <= pos_D_;
  cycle_Q_ <= cycle_D_;
  credit_Q_ <= credit_D_;
  UPDATE(drive).reads(pos_Q_, cycle_Q_).writes(in_val, in_bits, out_rdy);
  UPDATE(advance).reads(pos_Q_, cycle_Q_, in_val, in_rdy, out_val, out_bits, out_rdy)
      .writes(pos_D_, cycle_D_, credit_D_);
  UPDATE(returnCredit).reads(credit_Q_).writes(ld_completed, ex_completed, st_completed);
}

void Driver::drive() {
  const auto pos = unsigned(*pos_Q_);
  in_val = bit(pos < program_.size());
  in_bits = pos < program_.size() ? program_[pos] : SmeshQueuedCmd{};
  out_rdy = bit(cycle_Q_ >= 20 && unsigned(*cycle_Q_) % 3 != 0);
}

void Driver::advance() {
  if (in_val == 1 && in_rdy == 1) pos_D_ = unsigned(*pos_Q_) + 1;
  cycle_D_ = unsigned(*cycle_Q_) + 1;
  unsigned credit = 0;
  if (out_val == 1 && out_rdy == 1) {
    const auto funct = static_cast<SmeshFunct>(unsigned(out_bits->cmd.funct));
    if (funct == SmeshFunct::Mvin || funct == SmeshFunct::Mvin2 || funct == SmeshFunct::Mvin3) credit = 1;
    else if (funct == SmeshFunct::Preload || funct == SmeshFunct::ComputeFlip || funct == SmeshFunct::ComputeStay) credit = 2;
    else if (funct == SmeshFunct::Mvout || funct == SmeshFunct::StoreSpad) credit = 3;
  }
  credit_D_ = credit;
}

void Driver::returnCredit() {
  ld_completed = bit(credit_Q_ == 1);
  ex_completed = bit(credit_Q_ == 2);
  st_completed = bit(credit_Q_ == 3);
}

void Driver::reset() {
  pos_D_.reset(0);
  cycle_D_.reset(0);
  credit_D_.reset(0);
  in_val.reset(0);
  in_bits.reset(SmeshQueuedCmd{});
  out_rdy.reset(0);
  ld_completed.reset(0);
  ex_completed.reset(0);
  st_completed.reset(0);
}

} // namespace

int main(int argc, char* argv[]) {
  descore::parseTraces(argc, argv);
  Parameter::parseCommandLine(argc, argv);
  Sim::parseDumps(argc, argv);
  const bool spad = to_spad;
  const bool skip = skip_ex;
  Driver driver(spad, skip);
  smesh::LoopMatmul loop("LoopMatmul");
  loop.in_val << driver.in_val;
  loop.in_bits << driver.in_bits;
  driver.in_rdy << loop.in_rdy;
  loop.out_rdy << driver.out_rdy;
  driver.out_val << loop.out_val;
  driver.out_bits << loop.out_bits;
  loop.ld_completed << driver.ld_completed;
  loop.ex_completed << driver.ex_completed;
  loop.st_completed << driver.st_completed;
  Clock clk;
  driver.clk << clk;
  loop.clk << clk;
  clk.generateClock();
  Cascade::params.MaxResetIterations = 1;
  Sim::init();
  Sim::reset();

  int old_done = -1, store_start = -1, new_done = -1, store_sent = -1;
  unsigned retired = 0, computes = 0, stores = 0;
  bool payload_ok = true;
  for (int cycle = 0; cycle < 200; ++cycle) {
    Sim::run();
    const auto old = *loop.loop0;
    const auto newer = *loop.loop1;
    if (old.ex_completed == 1 && old_done < 0) old_done = cycle;
    if (newer.st_started == 1 && store_start < 0) store_start = cycle;
    if (newer.ex_completed == 1 && new_done < 0) new_done = cycle;
    if (*loop.completed0 == 1 || *loop.completed1 == 1) ++retired;
    if (*loop.out_val == 1 && *driver.out_rdy == 1) {
      const auto cmd = loop.out_bits->cmd;
      const auto funct = static_cast<SmeshFunct>(unsigned(cmd.funct));
      if (funct == SmeshFunct::ComputeFlip || funct == SmeshFunct::ComputeStay) ++computes;
      if (funct == SmeshFunct::Mvout || funct == SmeshFunct::StoreSpad) {
        ++stores;
        store_sent = cycle;
        payload_ok &= funct == (spad ? SmeshFunct::StoreSpad : SmeshFunct::Mvout) &&
            cmd.rs1 == (spad ? smesh::packStoreSpadDestination(smesh::makeSpAddr(16), 1) : 0x8000ull);
      }
    }
  }
  const bool passed = retired == 2 && *loop.busy == 0 && payload_ok &&
      computes == (skip ? 2u : 4u) && stores == 1 &&
      old_done >= 0 && store_start >= 0 && new_done >= 0 &&
      store_start > old_done && store_sent >= old_done &&
      (skip || store_start < new_done);
  descore::flushLog();
  std::printf("[LOOP_MATMUL_ST_BLOCKED] %s: spad=%u skip=%u old ex done=%d store start=%d new ex done=%d store sent=%d computes=%u stores=%u retired=%u\n",
      passed ? "PASS" : "FAIL", unsigned(spad), unsigned(skip), old_done,
      store_start, new_done, store_sent, computes, stores, retired);
  return passed ? 0 : 1;
}
