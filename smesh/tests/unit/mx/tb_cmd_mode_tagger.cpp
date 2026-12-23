// **********************************************************************
// smesh/tests/unit/mx/tb_cmd_mode_tagger.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Verify command-order format tagging, including stalls and stride-only CONFIG_EX.

#include "SmeshCommand.hpp"
#include "SmeshCmdQueues.hpp"
#include "SmeshRS.hpp"

#include <cstdio>

namespace {
using namespace smesh;

class Driver : public Component {
  DECLARE_COMPONENT(Driver);
 public:
  Driver(std::string /*name*/, COMPONENT_CTOR) {
    UPDATE(update).writes(cmd_val, cmd_bits, cmd_rdy, cmd_out);
  }
  Clock(clk);
  Output(bit, cmd_val);
  Output(SmeshCmd, cmd_bits);
  Output(bit, cmd_rdy);
  FifoOutput(SmeshCmd, cmd_out);
  SmeshCmd command{};
  bool valid = false;
  bool ready = false;
  bool pending = false;

  void update() {
    cmd_val = bit(valid);
    cmd_bits = command;
    cmd_rdy = bit(ready);
    if (Sim::state != Sim::SimResetting && pending && !cmd_out.full()) {
      cmd_out.push(command);
      pending = false;
    }
  }
  void reset() {
    valid = ready = pending = false;
    command = {};
    cmd_val.reset(0);
    cmd_bits.reset(SmeshCmd{});
    cmd_rdy.reset(0);
  }
};

SmeshCmd config(unsigned act, unsigned wgt, bool alt, bool diff,
                bool uselut, bool strides_only = false) {
  SmeshCmd cmd{};
  cmd.funct = static_cast<unsigned>(SmeshFunct::Config);
  cmd.rs1 = packConfigExRs1(3, false, false, 0, strides_only) |
            (std::uint64_t(act) << 10) | (std::uint64_t(wgt) << 12) |
            (std::uint64_t(alt) << 6) | (std::uint64_t(diff) << 31) |
            (std::uint64_t(uselut) << 5);
  cmd.rs2 = packConfigExRs2(1);
  return cmd;
}

SmeshCmdMode mode(unsigned act, unsigned wgt, unsigned a_fp6 = 0, unsigned w_fp6 = 0) {
  SmeshCmdMode result{};
  result.act = act;
  result.wgt = wgt;
  result.act_fp6 = a_fp6;
  result.wgt_fp6 = w_fp6;
  return kDefaultConfig.use_mx ? result : SmeshCmdMode{};
}
} // namespace

int main() {
  using namespace smesh;
  Clock clk;
  Driver driver("Driver");
  variant::CmdModeTagger tagger("Tagger");
  SmeshLoopCmdAdapter adapter("Adapter");
  driver.clk << clk;
  tagger.clk << clk;
  adapter.clk << clk;
  tagger.cmd_val << driver.cmd_val;
  tagger.cmd_bits << driver.cmd_bits;
  tagger.cmd_rdy << driver.cmd_rdy;
  adapter.cmd_in << driver.cmd_out;
  adapter.cmd_rdy << driver.cmd_rdy;
  clk.generateClock();
  Sim::init();
  Sim::reset();

  bool ok = true;
  auto check = [&](bool condition, const char* message) {
    if (!condition) std::printf("FAIL: %s\n", message);
    ok &= condition;
  };
  SmeshCmd compute{};
  compute.funct = static_cast<unsigned>(SmeshFunct::ComputeFlip);
  const auto first = config(2, 0, true, true, true);
  const auto second = config(1, 1, false, true, false);
  const auto lut_fp6 = config(1, 1, true, true, true);
  const auto first_mode = mode(5, 0);
  const auto second_mode = mode(0, 0, 2, 3);
  const auto lut_mode = mode(3, 2); // uselut selects projected FP6, not a LUT-load flag.
  auto step = [&](SmeshCmd cmd, bool valid, bool ready, SmeshCmdMode expected) {
    driver.command = cmd;
    driver.valid = valid;
    driver.ready = ready;
    Sim::run();
    check(*tagger.mode == expected, "tagger mode");
  };
  step(compute, true, true, mode(0, 0));
  step(first, true, false, first_mode);
  step(first, true, false, first_mode);
  step(compute, false, true, mode(0, 0)); // stalled config did not update state
  step(first, false, true, mode(0, 0));   // invalid config does not update state
  step(first, true, true, first_mode);
  step(compute, true, true, first_mode);
  step(config(3, 3, false, false, false, true), true, true, first_mode);
  SmeshCmd load_config{};
  load_config.rs1 = packConfig(ConfigKind::Load) | (3ull << 10) | (3ull << 12);
  step(load_config, true, true, first_mode);
  step(second, true, true, second_mode);
  step(compute, true, true, second_mode);
  step(lut_fp6, true, true, lut_mode);
  step(compute, true, true, lut_mode);
  step(config(0, 0, true, false, false), true, true, mode(1, 1));
  step(config(0, 0, false, false, false), true, true, mode(0, 0));
  Sim::reset();
  step(compute, true, true, mode(0, 0));

  // Exercise the real FIFO adapter, not just the standalone mode generator.
  auto transfer = [&](const SmeshCmd& cmd, SmeshCmdMode expected) {
    driver.command = cmd;
    driver.pending = true;
    driver.ready = false;
    for (unsigned cycle = 0; cycle < 8; ++cycle) {
      Sim::run();
      if (adapter.cmd_val == 1) break;
    }
    auto checkPacket = [&] {
      const auto packet = *adapter.cmd_bits;
      check(adapter.cmd_val == 1 && packet.cmd.funct == cmd.funct &&
            packet.cmd.rs1 == cmd.rs1 && packet.cmd.rs2 == cmd.rs2 &&
            packet.mode == expected, "adapter payload and mode");
    };
    checkPacket();
    Sim::run();
    checkPacket();
    driver.ready = true;
    Sim::run();
    checkPacket();
    Sim::run();
    check(adapter.cmd_val == 0, "adapter consumed exactly one command");
  };
  transfer(compute, mode(0, 0));
  transfer(first, first_mode);
  transfer(compute, first_mode);
  transfer(second, second_mode);
  transfer(compute, second_mode);

  const unsigned stride = kDefaultConfig.use_mx ? 3 : 0x8003;
  check(unpackConfigExAStride(first.rs1) == stride, "CONFIG_EX stride decoding");
  check(unpackConfigExAStride(packConfigExRs1(0xffff)) == kConfigExecuteAStrideMask,
        "CONFIG_EX stride encoding");
  std::printf("[CMD_MODE_TAGGER] %s mx=%u\n", ok ? "PASS" : "FAIL", unsigned(kDefaultConfig.use_mx));
  return ok ? 0 : 1;
}
