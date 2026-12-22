// **********************************************************************
// smesh/tests/unit/rs/tb_rs_cmd_mode.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Verify command-mode propagation from RS allocation to each issue port.

#include "SmeshRS.hpp"

#include <cstdio>

namespace {
using namespace smesh;

class Driver : public Component {
  DECLARE_COMPONENT(Driver);
 public:
  Driver(std::string /*name*/, COMPONENT_CTOR) {
    UPDATE(update).writes(alloc_out, ready);
  }
  Clock(clk);
  FifoOutput(SmeshQueuedCmd, alloc_out);
  Output(bit, ready);

  SmeshQueuedCmd packet{};
  bool pending = false;
  bool accept = false;

  void update() {
    ready = bit(accept);
    if (Sim::state != Sim::SimResetting && pending && !alloc_out.full()) {
      alloc_out.push(packet);
      pending = false;
    }
  }
  void reset() {
    pending = false;
    accept = false;
    ready.reset(0);
  }
};
} // namespace

int main() {
  using namespace smesh;
  Clock clk;
  Driver driver("Driver");
  SmeshRS rs("RS");
  driver.clk << clk;
  rs.clk << clk;
  rs.alloc_in << driver.alloc_out;
  rs.completed.wireToZero();
  rs.issue_ld_rdy << driver.ready;
  rs.issue_ex_rdy << driver.ready;
  rs.issue_st_rdy << driver.ready;
  clk.generateClock();
  Sim::init();
  Sim::reset();
  rs.setLoadIssuePortEnabled(true);
  rs.setExecuteIssuePortEnabled(true);
  rs.setStoreIssuePortEnabled(true);

  bool ok = true;
  auto check = [&](bool condition, const char* message) {
    if (!condition) std::printf("FAIL: %s\n", message);
    ok &= condition;
  };
  // Different modes on each queue, followed by zero modes in the reused slots.
  for (unsigned round = 0; round < 2; ++round) {
    for (unsigned queue = 0; queue < 3; ++queue) {
      SmeshQueuedCmd packet{};
      packet.cmd.funct = static_cast<unsigned>(SmeshFunct::Config);
      const auto kind = queue == 0 ? ConfigKind::Load :
                        queue == 1 ? ConfigKind::Execute : ConfigKind::Store;
      packet.cmd.rs1 = packConfig(kind);
      if (round == 0) {
        packet.mode.act = 9 + queue;
        packet.mode.wgt = 6 - queue;
        packet.mode.shared = 1;
        packet.mode.slot = 13 - queue;
        packet.mode.act_fp6 = 2;
        packet.mode.wgt_fp6 = 3;
      }
      driver.packet = packet;
      driver.pending = true;
      driver.accept = false;
      for (unsigned cycle = 0; cycle < 8 && rs.empty(); ++cycle) Sim::run();
      if (rs.empty()) {
        std::printf("FAIL: command was not allocated\n");
        return 1;
      }
      const auto tag = rs.entry().rs_tag;
      check(rs.entry().mode == packet.mode, "stored RS mode");

      auto checkIssue = [&] {
        const bool val = queue == 0 ? rs.issue_ld_val == 1 :
                         queue == 1 ? rs.issue_ex_val == 1 : rs.issue_st_val == 1;
        const auto issue = queue == 0 ? *rs.issue_ld_bits :
                           queue == 1 ? *rs.issue_ex_bits : *rs.issue_st_bits;
        check(val && issue.rs_tag == tag && issue.mode == packet.mode, "issued mode and tag");
      };
      for (unsigned cycle = 0; cycle < 3; ++cycle) {
        Sim::run();
        checkIssue();
        check(!rs.entry().issued, "RS entry remains unissued under backpressure");
      }
      driver.accept = true;
      Sim::run();
      checkIssue();
      if (queue == 1) {
        check(rs.executeEntry().issued, "execute CONFIG accepted");
        check(rs.complete(tag), "execute CONFIG completion");
      }
      check(rs.empty(), "RS entry retired");
    }
  }
  std::printf("[RS_CMD_MODE] %s\n", ok ? "PASS" : "FAIL");
  return ok ? 0 : 1;
}
