// **********************************************************************
// smesh/include/controllers/ex/ExCtrl.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jul 1 2026
/*
Structural shell for the smesh execute controller.
*/
#pragma once

#include <cascade/Cascade.hpp>

#include "ExCtrlCompletion.hpp"
#include "ExCtrlDecoder.hpp"
#include "ExCtrlFeedSignals.hpp"
#include "ExCtrlMeshCntlDeqCtrl.hpp"
#include "ExCtrlMeshCntlPack.hpp"
#include "ExCtrlMeshInSelPad.hpp"
#include "ExCtrlMeshTagSelect.hpp"
#include "ExCtrlOperandPack.hpp"
#include "ExCtrlQueues.hpp"
#include "ExCtrlReadPriority.hpp"
#include "ExCtrlReadReqLogic.hpp"
#include "ExCtrlRowAddr.hpp"
#include "ExCtrlRowFeedState.hpp"
#include "ExCtrlRowPad.hpp"
#include "ExCtrlState2.hpp"
#include "ExCtrlWriteback.hpp"
#include "Mesher.hpp"
#include "SmeshPorts.hpp"
#include "SmeshTypes.hpp"
#include "SmeshVariant.hpp"
#include "TransposePreloadUnroller.hpp"

namespace smesh {

class ExCtrl : public Component {
  DECLARE_COMPONENT(ExCtrl, ExC);

 public:
  // Disable expansion only for tests that supply the already-expanded stream.
  ExCtrl(std::string name, bool transpose_preload_unroll = true, COMPONENT_CTOR);
  ~ExCtrl() override;

  // Read-only inspection of command expansion/backpressure; null in bypass tests.
  const TransposePreloadUnroller* preloadUnroller() const { return preload_unroller_; }

  Clock(clk);

  Input(bit, cmd_val);
  Output(bit, cmd_rdy);
  Input(SmeshIssue, cmd_bits);
  Output(bit, completed_val);
  Output(SmeshRsTag, completed_bits);
  // TEMPORARY TEST OBSERVABILITY: these are not functional ExCtrl ports.
  Output(u8, control_state);
  Output(bit, config_val);
  Output(bit, config_rs_tag_val);
  Output(SmeshRsTag, config_rs_tag);
  OutputArray(bit, cmd_queue_head_val, kExCtrlCmdWindow);
  OutputArray(SmeshIssue, cmd_queue_head_bits, kExCtrlCmdWindow);
  Output(SmeshLocalAddr, rowaddr_a_address);
  Output(SmeshLocalAddr, rowaddr_b_address);
  Output(SmeshLocalAddr, rowaddr_d_address);
  Output(u32, rowaddr_a_bank);
  Output(u32, rowaddr_b_bank);
  Output(u32, rowaddr_d_bank);
  Output(bit, rowaddr_a_garbage);
  Output(bit, rowaddr_b_garbage);
  Output(bit, rowaddr_d_garbage);
  Output(bit, rowpad_a_row_not_zero);
  Output(bit, rowpad_b_row_not_zero);
  Output(bit, rowpad_d_row_not_zero);
  Output(u32, rowpad_a_unpadded_cols);
  Output(u32, rowpad_b_unpadded_cols);
  Output(u32, rowpad_d_unpadded_cols);
  Output(bit, mesher_req_val);
  Output(bit, mesher_req_rdy);
  Output(ExCtrlMeshReq, mesher_req_bits);
  Output(bit, mesher_a_val);
  Output(bit, mesher_a_rdy);
  Output(ExCtrlMeshIn, mesher_a_bits);
  Output(bit, mesher_b_val);
  Output(bit, mesher_b_rdy);
  Output(ExCtrlMeshIn, mesher_b_bits);
  Output(bit, mesher_d_val);
  Output(bit, mesher_d_rdy);
  Output(ExCtrlMeshIn, mesher_d_bits);
  Output(bit, mesher_resp_val);
  Output(MesherResp, mesher_resp_bits);

  OutputArray(bit, spad_read_req_val, kSpBanks);
  InputArray(bit, spad_read_req_rdy, kSpBanks);
  OutputArray(SpadBankReadReq, spad_read_req_bits, kSpBanks);
  InputArray(bit, spad_read_resp_val, kSpBanks);
  InputArray(SpadReadResp, spad_read_resp_bits, kSpBanks);
  OutputArray(bit, spad_read_resp_rdy, kSpBanks);

  OutputArray(bit, accum_read_req_val, kAccBanks);
  InputArray(bit, accum_read_req_rdy, kAccBanks);
  OutputArray(AccumBankReadReq, accum_read_req_bits, kAccBanks);
  InputArray(bit, accum_read_resp_val, kAccBanks);
  InputArray(ExCtrlAccumReadResp, accum_read_resp_bits, kAccBanks);
  OutputArray(bit, accum_read_resp_rdy, kAccBanks);

  OutputArray(bit, spad_write_val, kSpBanks);
  InputArray(bit, spad_write_rdy, kSpBanks);
  OutputArray(SpadBankWriteReq, spad_write_bits, kSpBanks);

  OutputArray(bit, accum_write_val, kAccBanks);
  InputArray(bit, accum_write_rdy, kAccBanks);
  OutputArray(AccumBankWriteReq, accum_write_bits, kAccBanks);

  void updateReadPorts();
  void updateMeshRequest();
  void updateDecoderInputs();
  void reset();

 private:
  TransposePreloadUnroller* preload_unroller_ = nullptr;
  ExCtrlCmdQueue* cmd_queue_    = nullptr;
  ExCtrlCompletion* completion_ = nullptr;
  ExCtrlDecoder* cmd_decoder_   = nullptr;
  ExCtrlState2* cmd_state_      = nullptr;
  ExCtrlRowAddr* cmd_rowaddr_   = nullptr;
  ExCtrlRowPad* cmd_rowpad_     = nullptr;
  ExCtrlOperandPack* op_pack_   = nullptr;
  ExCtrlRowFeedState* row_feed_ = nullptr;
  ExCtrlMeshTagSelect* tag_select_ = nullptr;
  ExCtrlReadPriority* read_prio_ = nullptr;
  ExCtrlReadReqLogic* rd_req_ = nullptr;
  variant::ReadTagGen* read_tag_ = nullptr;
  ExCtrlFeedSignals* feed_signals_ = nullptr;
  ExCtrlMeshCntlPack* mesh_cntl_pack_ = nullptr;
  ExCtrlMeshCntlQueue* mesh_cntl_queue_ = nullptr;
  ExCtrlMeshInSelPad* mesh_in_sel_pad_ = nullptr;
  ExCtrlMeshCntlDeqCtrl* mesh_cntl_deq_ctrl_ = nullptr;
  Mesher* mesher_ = nullptr;
  ExCtrlWriteback* writeback_ = nullptr;
  Output(bit, decoder_ex_read_from_acc_);
  Output(bit, decoder_ex_write_to_spad_);
  Output(bit, writeback_ex_write_to_acc_);
  Output(u32, writeback_aligned_to_);
  Output(bit, im2col_wire_);
  Output(bit, im2col_en_);
  Output(bit, im2colling_);
  Output(bit, cntl_rdy_);
  Output(ExCtrlMeshReq, mesh_req_bits_);
  Output(u32, row_addr_block_size_);
};

} // namespace smesh
