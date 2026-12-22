// **********************************************************************
// smesh/tests/unit/ex_ctrl/tb_ex_ctrl_mesh_operand_handshake.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Verify independent A/B/D acceptance while the mesh control head waits.

#include <cascade/Cascade.hpp>
#include <descore/Parameter.hpp>

#include "ExCtrlMeshInSelPad.hpp"
#include "ExCtrlMeshCntlDeqCtrl.hpp"

#include <cstdio>

namespace {

class Driver : public Component {
  DECLARE_COMPONENT(Driver);

 public:
  Driver(std::string name, COMPONENT_CTOR);
  Clock(clk);
  Output(bit, cntl_val);
  Output(smesh::ExCtrlMeshCntl, cntl_bits);
  Output(bit, a_val);
  Output(smesh::SpadReadResp, a_bits);
  Output(bit, b_val);
  Output(smesh::ExCtrlAccumReadResp, b_bits);
  Input(bit, a_rdy);
  Input(bit, b_rdy);
  Input(bit, a_fire);
  Input(bit, b_fire);
  Input(bit, d_fire);
  Input(smesh::ExCtrlMeshIn, mesh_a);
  Input(smesh::ExCtrlMeshIn, mesh_b);
  Input(smesh::ExCtrlMeshIn, mesh_d);
  Input(bit, deq_fire);

  void drive();
  void advance();
  void reset();
  bool passed() const;

 private:
  struct State {
    unsigned cycle = 0;
    unsigned a_rows = 0;
    unsigned b_rows = 0;
    unsigned packets = 0;
  };
  Output(State, state_Q_);
  Register(State, state_D_);
  bool passed_ = true;
};

Driver::Driver(std::string /*name*/, IMPL_CTOR) {
  state_Q_ <= state_D_;
  UPDATE(drive).reads(state_Q_).writes(cntl_val, cntl_bits, a_val, a_bits, b_val, b_bits);
  UPDATE(advance).reads(state_Q_, a_rdy, b_rdy, a_fire, b_fire, d_fire, deq_fire)
      .reads(mesh_a, mesh_b, mesh_d).writes(state_D_);
}

void Driver::drive() {
  const auto state = *state_Q_;
  smesh::ExCtrlMeshCntl cntl{};
  cntl.a_fire = cntl.b_fire = cntl.d_fire = 1;
  cntl.a_bank = 0;
  cntl.b_bank_acc = 0;
  cntl.b_read_from_acc = 1;
  cntl.a_unpadded_cols = cntl.b_unpadded_cols = smesh::kDim;
  cntl.d_garbage = 1;
  cntl.first = bit(state.packets == 0);
  cntl_val = bit(state.packets < 2);
  cntl_bits = cntl;

  smesh::SpadReadResp a{};
  a.from_dma = 0;
  a.data.fill(static_cast<smesh::Elem>(10 + state.a_rows));
  a_val = bit(state.a_rows < 2);
  a_bits = a;

  smesh::ExCtrlAccumReadResp b{};
  b.data.fill(static_cast<smesh::Elem>(20 + state.b_rows));
  // Make the first B available at cycle 3, and the second at cycle 6.
  b_val = bit(state.b_rows < 2 && state.cycle >= 3 * (state.b_rows + 1));
  b_bits = b;
}

void Driver::advance() {
  if (Sim::state == Sim::SimResetting) return;
  auto next = *state_Q_;
  const bool expect_a = next.cycle == 0 || next.cycle == 4;
  const bool expect_b = next.cycle == 3 || next.cycle == 6;
  const bool ok = (a_fire == 1) == expect_a && (a_rdy == 1) == expect_a &&
                  (b_fire == 1) == expect_b && (b_rdy == 1) == expect_b &&
                  (d_fire == 1) == expect_a && (deq_fire == 1) == expect_b;
  if (!ok) {
    std::printf("cycle=%u A{fire=%u ready=%u} B{fire=%u ready=%u} D{fire=%u} deq=%u\n",
        next.cycle, unsigned(a_fire), unsigned(a_rdy), unsigned(b_fire),
        unsigned(b_rdy), unsigned(d_fire), unsigned(deq_fire));
  }
  passed_ &= ok;
  smesh::MeshInputRow expected{};
  if (a_fire == 1) {
    expected.fill(static_cast<smesh::Elem>(10 + next.packets));
    passed_ &= mesh_a->data == expected;
  }
  if (b_fire == 1) {
    expected.fill(static_cast<smesh::Elem>(20 + next.packets));
    passed_ &= mesh_b->data == expected;
  }
  if (d_fire == 1) passed_ &= mesh_d->data == smesh::MeshInputRow{};
  if (a_rdy == 1) ++next.a_rows;
  if (b_rdy == 1) ++next.b_rows;
  if (deq_fire == 1) ++next.packets;
  ++next.cycle;
  state_D_ = next;
}

void Driver::reset() {
  state_D_.reset(State{});
  passed_ = true;
  cntl_val.reset(0);
  cntl_bits.reset(smesh::ExCtrlMeshCntl{});
  a_val.reset(0);
  a_bits.reset(smesh::SpadReadResp{});
  b_val.reset(0);
  b_bits.reset(smesh::ExCtrlAccumReadResp{});
}

bool Driver::passed() const {
  return passed_ && state_Q_->packets == 2 && state_Q_->a_rows == 2 && state_Q_->b_rows == 2;
}

} // namespace

int main(int argc, char* argv[]) {
  descore::parseTraces(argc, argv);
  Parameter::parseCommandLine(argc, argv);
  Sim::parseDumps(argc, argv);

  Driver driver("Driver");
  smesh::ExCtrlMeshInSelPad select("MeshInSelPad");
  smesh::ExCtrlMeshCntlDeqCtrl deq("DeqCtrl");
  select.cntl_val << driver.cntl_val;
  select.cntl_bits << driver.cntl_bits;
  select.mesh_cntl_deq_fire << deq.mesh_cntl_deq_fire;
  select.im2col_val.wireToConst(bit(0));
  select.im2col_data.wireToConst(u64(0));
  select.mesh_a_rdy.wireToConst(bit(1));
  select.mesh_b_rdy.wireToConst(bit(1));
  select.mesh_d_rdy.wireToConst(bit(1));
  select.spad_read_resp_val[0] << driver.a_val;
  select.spad_read_resp_data[0] << driver.a_bits;
  select.accum_read_resp_val[0] << driver.b_val;
  select.accum_read_resp_data[0] << driver.b_bits;
  for (std::size_t bank = 1; bank < smesh::kSpBanks; ++bank) {
    select.spad_read_resp_val[bank].wireToConst(bit(0));
    select.spad_read_resp_data[bank].wireToConst(smesh::SpadReadResp{});
  }
  for (std::size_t bank = 1; bank < smesh::kAccBanks; ++bank) {
    select.accum_read_resp_val[bank].wireToConst(bit(0));
    select.accum_read_resp_data[bank].wireToConst(smesh::ExCtrlAccumReadResp{});
  }
  deq.control_state.wireToConst(u8(0));
  deq.cntl_val << driver.cntl_val;
  deq.cntl_bits << driver.cntl_bits;
  deq.mesh_a_fire << select.mesh_a_fire;
  deq.mesh_b_fire << select.mesh_b_fire;
  deq.mesh_d_fire << select.mesh_d_fire;
  deq.operands_accepted << select.accepted_Q_;
  deq.mesh_a_rdy.wireToConst(bit(1));
  deq.mesh_b_rdy.wireToConst(bit(1));
  deq.mesh_d_rdy.wireToConst(bit(1));
  deq.mesh_req_rdy.wireToConst(bit(1));
  driver.a_rdy << select.spad_read_resp_rdy[0];
  driver.b_rdy << select.accum_read_resp_rdy[0];
  driver.a_fire << select.mesh_a_fire;
  driver.b_fire << select.mesh_b_fire;
  driver.d_fire << select.mesh_d_fire;
  driver.mesh_a << select.mesh_a;
  driver.mesh_b << select.mesh_b;
  driver.mesh_d << select.mesh_d;
  driver.deq_fire << deq.mesh_cntl_deq_fire;

  Clock clk;
  driver.clk << clk;
  select.clk << clk;
  deq.clk << clk;
  clk.generateClock();
  Cascade::params.MaxResetIterations = 1;
  Sim::init();
  Sim::reset();
  for (int cycle = 0; cycle < 10; ++cycle) Sim::run();
  const bool passed = driver.passed();
  descore::flushLog();
  std::printf("[EX_CTRL_MESH_OPERAND_HANDSHAKE] %s\n", passed ? "PASS" : "FAIL");
  return passed ? 0 : 1;
}
