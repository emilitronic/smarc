// **********************************************************************
// smesh/tests/unit/loop_matmul/tb_loop_matmul_ld_blocked.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Check that newer A/B load workers wait only for overlapping SPAD operands.

#include <cascade/Cascade.hpp>
#include <descore/Parameter.hpp>

#include "LoopMatmul.hpp"
#include "SmeshCommand.hpp"

#include <array>
#include <cstdio>
#include <string>

namespace {

using smesh::SmeshFunct;
using smesh::SmeshQueuedCmd;

StringParameter(test, "shared", "SPAD placement: shared, separate, cross_a, cross_b, reuse");

struct Placement {
  unsigned i = 1, j = 1, k = 1;
  unsigned a_id = 0, b_id = 0;
  bool load_a = true, load_b = true;
};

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
  Driver(const Placement& first, const Placement& second, COMPONENT_CTOR);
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

Driver::Driver(const Placement& first, const Placement& second, IMPL_CTOR) {
  const std::array<Placement, 2> placements{first, second};
  for (unsigned n = 0; n < placements.size(); ++n) {
    const auto& p = placements[n];
    const auto base = 0x1000ull + n * 0x4000ull;
    const auto idx = n * 6;
    program_[idx] = command(SmeshFunct::LoopWsBounds, 0,
        (std::uint64_t{p.k} << 32) | (std::uint64_t{p.j} << 16) | p.i);
    program_[idx + 1] = command(SmeshFunct::LoopWsAddrsAb,
        p.load_a ? base : 0, p.load_b ? base + 0x1000 : 0);
    program_[idx + 2] = command(SmeshFunct::LoopWsAddrsDc, 0, base + 0x3000);
    program_[idx + 3] = command(SmeshFunct::LoopWsStridesAb, p.k * smesh::kDim, p.j * smesh::kDim);
    program_[idx + 4] = command(SmeshFunct::LoopWsStridesDc, p.j * smesh::kDim, p.j * smesh::kDim);
    program_[idx + 5] = command(SmeshFunct::LoopWs,
        (std::uint64_t{p.a_id} << 18) | (std::uint64_t{p.b_id} << 16), 0);
  }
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
  // Hold the output until both jobs are configured, then apply periodic stalls.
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
    else if (funct == SmeshFunct::Mvout) credit = 3;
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
  const std::string name = test;
  Placement first{}, second{};
  bool block_a = false, block_b = false;
  if (name == "shared" || name == "reuse") {
    second.a_id = second.b_id = 1;
    block_a = block_b = name == "shared";
    second.load_a = second.load_b = name != "reuse";
  } else if (name == "cross_a") {
    first.k = first.j = first.b_id = 2; // old B fills rows 16-31
    second.b_id = 1;                    // new B is disjoint from both old operands
    block_a = true;
  } else if (name == "cross_b") {
    first.i = first.k = first.a_id = 2; // old A fills rows 16-31
    second.a_id = 1;                    // new A is disjoint from both old operands
    block_b = true;
  } else if (name != "separate") {
    std::printf("Unknown placement: %s\n", name.c_str());
    return 1;
  }

  Driver driver(first, second);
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

  int a_start = -1, b_start = -1, ex_done = -1;
  unsigned retired = 0;
  for (int cycle = 0; cycle < 200; ++cycle) {
    Sim::run();
    const auto old = *loop.loop0;
    const auto newer = *loop.loop1;
    if (old.ex_completed == 1 && ex_done < 0) ex_done = cycle;
    if (newer.lda_started == 1 && a_start < 0) a_start = cycle;
    if (newer.ldb_started == 1 && b_start < 0) b_start = cycle;
    if (*loop.completed0 == 1 || *loop.completed1 == 1) ++retired;
  }
  const bool passed = retired == 2 && *loop.busy == 0 &&
      a_start >= 0 && b_start >= 0 && ex_done >= 0 &&
      (block_a ? a_start > ex_done : a_start < ex_done) &&
      (block_b ? b_start > ex_done : b_start < ex_done);
  descore::flushLog();
  std::printf("[LOOP_MATMUL_LD_BLOCKED] %s %s: old ex completed=%d new A start=%d new B start=%d retired=%u\n",
      name.c_str(), passed ? "PASS" : "FAIL", ex_done, a_start, b_start, retired);
  return passed ? 0 : 1;
}
