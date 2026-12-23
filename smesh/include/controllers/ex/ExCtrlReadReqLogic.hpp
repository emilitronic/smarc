// **********************************************************************
// smesh/include/controllers/ex/ExCtrlReadReqLogic.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jul 28 2026
/*
Combinational ExecuteController operand-read request generation.

Turns A/B/D decisions into actual per-bank read requests to scratchpad or accumulator.
There are two main output types:
1) Per-bank read requests to scratchpad or accumulator, which are sent to the memory interface.
2) Per-operand ready signals, which indicate whether the operand can be accepted this row-beat.
*/

#pragma once

#include <cascade/Cascade.hpp>

#include "SmeshPorts.hpp"
#include "SmeshTypes.hpp"

namespace smesh {

enum class ExReadOperand : std::uint8_t { None, A, B, D };

class ExCtrlReadReqLogic : public Component {
  DECLARE_COMPONENT(ExCtrlReadReqLogic);

 public:
  ExCtrlReadReqLogic(std::string name, COMPONENT_CTOR);

  Clock(clk);

  Input(bit, start_inputting_a); // begin feeding A operand rows (from FSM)
  Input(bit, start_inputting_b);
  Input(bit, start_inputting_d);
  Input(SmeshLocalAddr, a_address);
  Input(SmeshLocalAddr, b_address);
  Input(SmeshLocalAddr, d_address);
  Input(bit, a_valid); // arbitration allows A to proceed (to make mem req or move as garbage/padding)
  Input(bit, b_valid);
  Input(bit, d_valid);
  Input(bit, a_row_is_not_all_zeros); // from row-padding logic
  Input(bit, b_row_is_not_all_zeros);
  Input(bit, d_row_is_not_all_zeros);
  Input(bit, multiply_garbage); // A is garbage, don't read it
  Input(bit, accumulate_zeros); // math D/addend is garbage, use zeros instead of reading it
  Input(bit, preload_zeros);    // math B/weight is garbage, use zeros instead of reading it (in WS, use 0's on preload stream)
  Input(bit, a_read_from_acc);
  Input(bit, b_read_from_acc);
  Input(bit, d_read_from_acc);
  Input(u32, dataAbank); // which SP bank to read A operand from
  Input(u32, dataBbank);
  Input(u32, dataDbank);
  Input(u32, dataABankAcc);
  Input(u32, dataBBankAcc);
  Input(u32, dataDBankAcc);
  InputArray(bit, spad_read_req_rdy, kSpBanks);
  InputArray(bit, accum_read_req_rdy, kAccBanks);
  Input(bit, cntl_rdy);
  Input(u32, acc_scale);   // CONFIG_EX accumulator read scaling setting
  Input(u8,  activation);  // CONFIG_EX accumulator read activation setting
  Input(bit, im2col_wire); // im2col path can accept A instead of local-memory read
  Input(bit, im2col_en);   // im2col is enabled by execute configuration

  Output(bit, a_ready); // A opnd not blocked from being accepted this row-beat (i.e., if A is real opnd, local-mem req can proceed; if A is garbage or padding, don't block it) 
  Output(bit, b_ready);
  Output(bit, d_ready);
  OutputArray(bit, spad_read_req_val,  kSpBanks);
  OutputArray(u32, spad_read_req_addr, kSpBanks); // row within selected scratchpad bank
  OutputArray(bit, spad_read_req_from_dma, kSpBanks);
  OutputArray(u2, spad_read_req_operand, kSpBanks); // selected A/B/D operand
  OutputArray(bit, accum_read_req_val, kAccBanks);
  OutputArray(u32, accum_read_req_addr, kAccBanks); // row within selected accumulator bank
  OutputArray(u32, accum_read_req_scale, kAccBanks);
  OutputArray(bit, accum_read_req_full, kAccBanks);
  OutputArray(u8,  accum_read_req_act, kAccBanks);
  OutputArray(u32, accum_read_req_igelu_qb, kAccBanks);
  OutputArray(u32, accum_read_req_igelu_qc, kAccBanks);
  OutputArray(u32, accum_read_req_iexp_qln2, kAccBanks);
  OutputArray(u32, accum_read_req_iexp_qln2_inv, kAccBanks);
  OutputArray(bit, accum_read_req_from_dma, kAccBanks);

  void updateRequests();
  void updateOperandReady();
};

} // namespace smesh
