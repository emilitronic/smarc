// **********************************************************************
// smesh/tests/unit/memory/tb_spad_read_route.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Verify same-cycle response and ready propagation through SpadReadRoute.

#include <cascade/Cascade.hpp>
#include <descore/Parameter.hpp>
#include "SpadReadRoute.hpp"

#include <cstdio>

namespace {

class Driver : public Component {
  DECLARE_COMPONENT(Driver);
 public:
  Driver(std::string name, COMPONENT_CTOR);
  Clock(clk);
  Output(bit, in_val);
  Output(smesh::SpadReadResp, in_bits);
  Output(bit, out_rdy);
  Input(bit, out_val);
  Input(smesh::SpadReadResp, out_bits);
  Input(bit, in_rdy);
  void drive();
  void check();
  void reset();
  bool passed() const { return good_ && checked_ == 8; }

 private:
  Output(u8, cycle_Q_);
  Register(u8, cycle_D_);
  bool good_ = true;
  unsigned checked_ = 0;
};

Driver::Driver(std::string /*name*/, IMPL_CTOR) {
  cycle_Q_ <= cycle_D_;
  UPDATE(drive).reads(cycle_Q_).writes(in_val, in_bits, out_rdy);
  UPDATE(check).reads(cycle_Q_, in_val, in_bits, out_rdy, out_val, out_bits, in_rdy)
      .writes(cycle_D_);
}

void Driver::drive() {
  const auto cycle = unsigned(*cycle_Q_);
  in_val = bit((cycle & 2u) != 0);
  out_rdy = bit((cycle & 1u) != 0);
  smesh::SpadReadResp resp{};
  resp.laddr = smesh::makeSpAddr(cycle);
  resp.len = smesh::kDim;
  resp.mask = (1ull << smesh::kDim) - 1;
  resp.cmd_id = 20 + cycle;
  resp.from_dma = 0;
  resp.tag.bits = 0xa100u + cycle;
  for (std::size_t lane = 0; lane < smesh::kDim; ++lane) {
    resp.data[lane] = static_cast<smesh::Elem>(cycle * 4 + lane);
  }
  in_bits = resp;
}

void Driver::check() {
  if (Sim::state == Sim::SimResetting) return;
  const auto in = *in_bits;
  const auto out = *out_bits;
  const bool match = in_val == out_val && in_rdy == out_rdy &&
      in.data == out.data && in.laddr.raw == out.laddr.raw &&
      in.mask == out.mask && in.len == out.len && in.cmd_id == out.cmd_id &&
      in.from_dma == out.from_dma && in.tag.bits == out.tag.bits;
  if (!match) std::printf("Route mismatch in cycle %u\n", unsigned(*cycle_Q_));
  good_ &= match;
  ++checked_;
  cycle_D_ = unsigned(*cycle_Q_) + 1;
}

void Driver::reset() {
  cycle_D_.reset(0);
  in_val.reset(0);
  in_bits.reset(smesh::SpadReadResp{});
  out_rdy.reset(0);
  good_ = true;
  checked_ = 0;
}

} // namespace

int main(int argc, char* argv[]) {
  descore::parseTraces(argc, argv);
  Parameter::parseCommandLine(argc, argv);
  Sim::parseDumps(argc, argv);
  Driver driver("Driver");
  smesh::SpadReadRoute route("Route");
  route.in_val << driver.in_val;
  route.in_bits << driver.in_bits;
  route.out_rdy << driver.out_rdy;
  driver.out_val << route.out_val;
  driver.out_bits << route.out_bits;
  driver.in_rdy << route.in_rdy;
  Clock clk;
  route.clk << clk;
  driver.clk << clk;
  clk.generateClock();
  Cascade::params.MaxResetIterations = 1;
  Sim::init();
  Sim::reset();
  for (unsigned cycle = 0; cycle < 8; ++cycle) Sim::run();
  const bool passed = driver.passed();
  std::printf("[SPAD_READ_ROUTE] %s\n", passed ? "PASS" : "FAIL");
  return passed ? 0 : 1;
}
