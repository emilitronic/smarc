// **********************************************************************
// smesh/src/controllers/ex/ExCtrl.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jul 1 2026

#include "ExCtrl.hpp"

namespace smesh {

ExCtrl::ExCtrl(std::string /*name*/, bool transpose_preload_unroll, IMPL_CTOR) {
  if (transpose_preload_unroll)
    preload_unroller_ = new TransposePreloadUnroller("TransposePreloadUnroller");
  cmd_queue_       = new ExCtrlCmdQueue("ExCtrlCmdQueue");
  completion_      = new ExCtrlCompletion("ExCtrlCompletion");
  cmd_decoder_     = new ExCtrlDecoder("ExCtrlDecoder");
  cmd_state_       = new ExCtrlState2("ExCtrlState2");
  cmd_rowaddr_     = new ExCtrlRowAddr("ExCtrlRowAddr");
  cmd_rowpad_      = new ExCtrlRowPad("ExCtrlRowPad");
  op_pack_         = new ExCtrlOperandPack("ExCtrlOperandPack");
  row_feed_        = new ExCtrlRowFeedState("RowFeed");
  tag_select_      = new ExCtrlMeshTagSelect("ExCtrlMeshTagSelect");
  read_prio_       = new ExCtrlReadPriority("ExCtrlReadPriority");
  rd_req_          = new ExCtrlReadReqLogic("ExCtrlReadReqLogic");
  read_tag_        = new variant::ReadTagGen("ReadTag");
  feed_signals_    = new ExCtrlFeedSignals("ExCtrlFeedSignals");
  mesh_cntl_pack_  = new ExCtrlMeshCntlPack("ExCtrlMeshCntlPack");
  mesh_cntl_queue_ = new ExCtrlMeshCntlQueue("MQ");
  mesh_in_sel_pad_ = new ExCtrlMeshInSelPad("ExCtrlMeshInSelPad");
  mesh_cntl_deq_ctrl_ = new ExCtrlMeshCntlDeqCtrl("ExCtrlMeshCntlDeqCtrl");
  mesher_          = new Mesher("Mesher");
  writeback_       = new ExCtrlWriteback("ExCtrlWriteback");

  cntl_rdy_ << mesh_cntl_queue_->enq_rdy;

  cmd_queue_->clk          << clk;
  completion_->clk         << clk;
  cmd_decoder_->clk        << clk;
  cmd_state_->clk          << clk;
  cmd_rowaddr_->clk        << clk;
  cmd_rowpad_->clk         << clk;
  op_pack_->clk            << clk;
  row_feed_->clk           << clk;
  tag_select_->clk         << clk;
  read_prio_->clk          << clk;
  rd_req_->clk             << clk;
  read_tag_->clk           << clk;
  feed_signals_->clk       << clk;
  mesh_cntl_pack_->clk     << clk;
  mesh_cntl_queue_->clk    << clk;
  mesh_in_sel_pad_->clk    << clk;
  mesh_cntl_deq_ctrl_->clk << clk;
  mesher_->clk             << clk;
  writeback_->clk          << clk;
  
  // RS commands are expanded before entering ExCtrl's main command queue.
  if (preload_unroller_) {
    preload_unroller_->clk << clk;
    preload_unroller_->in_val << cmd_val;
    preload_unroller_->in_bits << cmd_bits;
    cmd_rdy << preload_unroller_->in_rdy;
    cmd_queue_->cmd_val << preload_unroller_->out_val;
    cmd_queue_->cmd_bits << preload_unroller_->out_bits;
    preload_unroller_->out_rdy << cmd_queue_->cmd_rdy;
  } else {
    cmd_queue_->cmd_val << cmd_val;
    cmd_queue_->cmd_bits << cmd_bits;
    cmd_rdy << cmd_queue_->cmd_rdy;
  }
  cmd_queue_->pop_count << cmd_state_->cmd_pop_count;

  // TEMPORARY TEST OBSERVABILITY: expose internal queue/FSM signals at ExCtrl.
  control_state         << cmd_state_->control_state;
  config_val            << cmd_state_->config_val;
  config_rs_tag_val     << cmd_state_->config_rs_tag_val;
  config_rs_tag         << cmd_state_->config_rs_tag;
  rowaddr_a_address     << cmd_rowaddr_->a_address;
  rowaddr_b_address     << cmd_rowaddr_->b_address;
  rowaddr_d_address     << cmd_rowaddr_->d_address;
  rowaddr_a_bank        << cmd_rowaddr_->dataAbank;
  rowaddr_b_bank        << cmd_rowaddr_->dataBbank;
  rowaddr_d_bank        << cmd_rowaddr_->dataDbank;
  rowaddr_a_garbage     << cmd_rowaddr_->a_garbage;
  rowaddr_b_garbage     << cmd_rowaddr_->b_garbage;
  rowaddr_d_garbage     << cmd_rowaddr_->d_garbage;
  rowpad_a_row_not_zero << cmd_rowpad_->a_row_is_not_all_zeros;
  rowpad_b_row_not_zero << cmd_rowpad_->b_row_is_not_all_zeros;
  rowpad_d_row_not_zero << cmd_rowpad_->d_row_is_not_all_zeros;
  rowpad_a_unpadded_cols << cmd_rowpad_->a_unpadded_cols;
  rowpad_b_unpadded_cols << cmd_rowpad_->b_unpadded_cols;
  rowpad_d_unpadded_cols << cmd_rowpad_->d_unpadded_cols;
  mesher_req_val         << mesh_cntl_deq_ctrl_->mesh_cntl_req_val;
  mesher_req_rdy         << mesher_->req_rdy;
  mesher_req_bits        << mesh_req_bits_;
  mesher_a_val           << mesh_in_sel_pad_->mesh_a_val;
  mesher_a_rdy           << mesher_->a_rdy;
  mesher_a_bits          << mesh_in_sel_pad_->mesh_a;
  mesher_b_val           << mesh_in_sel_pad_->mesh_b_val;
  mesher_b_rdy           << mesher_->b_rdy;
  mesher_b_bits          << mesh_in_sel_pad_->mesh_b;
  mesher_d_val           << mesh_in_sel_pad_->mesh_d_val;
  mesher_d_rdy           << mesher_->d_rdy;
  mesher_d_bits          << mesh_in_sel_pad_->mesh_d;
  mesher_resp_val        << mesher_->resp_val;
  mesher_resp_bits       << mesher_->resp_bits;
  
  // get cmd queue head data into decoder and FSM, and pass some decoder o/p to FSM
  for (std::size_t i = 0; i < kExCtrlCmdWindow; ++i) {
    cmd_queue_head_val[i]  << cmd_queue_->head_val[i];
    cmd_queue_head_bits[i] << cmd_queue_->head_bits[i];
    cmd_decoder_->head_val[i]  << cmd_queue_->head_val[i];
    cmd_decoder_->head_bits[i] << cmd_queue_->head_bits[i];
    cmd_state_->head_val[i]    << cmd_queue_->head_val[i];
    cmd_state_->head_bits[i]   << cmd_queue_->head_bits[i];
    cmd_state_->do_preloads[i] << cmd_decoder_->do_preloads[i];
    cmd_state_->do_computes[i] << cmd_decoder_->do_computes[i];
    tag_select_->head_val[i]   << cmd_queue_->head_val[i];
    tag_select_->head_bits[i]  << cmd_queue_->head_bits[i];
  }
  for (std::size_t i = 0; i < kMesherTagQueueEntries; ++i) {
    cmd_decoder_->tags_in_progress[i] << mesher_->tags_in_progress[i];
  }
  cmd_state_->do_config                       << cmd_decoder_->do_config;
  cmd_state_->raw_hazards_are_impossible      << cmd_decoder_->raw_hazards_are_impossible;
  cmd_state_->raw_hazard_pre                  << cmd_decoder_->raw_hazard_pre;
  cmd_state_->raw_hazard_mulpre               << cmd_decoder_->raw_hazard_mulpre;
  cmd_state_->third_instruction_needed        << cmd_decoder_->third_instruction_needed;
  cmd_state_->a_should_be_fed_into_transposer << cmd_decoder_->a_should_be_fed_into_transposer;
  cmd_state_->b_should_be_fed_into_transposer << cmd_decoder_->b_should_be_fed_into_transposer;
  cmd_state_->d_should_be_fed_into_transposer << cmd_decoder_->d_should_be_fed_into_transposer;
  cmd_state_->in_prop                         << cmd_decoder_->in_prop;
  cmd_state_->c_address_rs2                   << cmd_decoder_->c_address_rs2;
  // pass some HW build info to decoder
  cmd_decoder_->ex_read_from_acc << decoder_ex_read_from_acc_;    // const from SmeshConfig.hpp
  cmd_decoder_->ex_write_to_spad << decoder_ex_write_to_spad_;    // const from SmeshConfig.hpp
  // pass some config info processed by FSM to decoder
  cmd_decoder_->current_dataflow <= cmd_state_->current_dataflow; // dec gets FSM configs
  cmd_decoder_->a_transpose      <= cmd_state_->a_transpose;      // 
  cmd_decoder_->bd_transpose     <= cmd_state_->bd_transpose;     //
  // pass some other status signals to FSM
  cmd_state_->matmul_in_progress      << cmd_decoder_->matmul_in_progress;
  cmd_state_->pending_completed_val << completion_->pending_completed_val;
  // pass some status signals to completion block
  completion_->config_val          << cmd_state_->config_val;
  completion_->config_rs_tag_val   << cmd_state_->config_rs_tag_val;
  completion_->config_rs_tag       << cmd_state_->config_rs_tag;
  for (std::size_t i = 0; i < 2; ++i) {
    completion_->pending_completed_set_val[i]  << cmd_state_->pending_completed_set_val[i];
    completion_->pending_completed_set_bits[i] << cmd_state_->pending_completed_set_bits[i];
  }
  completion_->mesh_completed_rs_tag_fire << writeback_->mesh_completed_rs_tag_fire;
  completion_->mesh_completed_bits        << writeback_->completed_bits;
  // send out completed signals from ExCtrl
  completed_val  << completion_->completed_val;
  completed_bits << completion_->completed_bits;
  // current-row address logic input
  cmd_rowaddr_->a_address_rs1     << cmd_decoder_->a_address_rs1;
  cmd_rowaddr_->b_address_rs2     << cmd_decoder_->b_address_rs2;
  cmd_rowaddr_->d_address_rs1     << cmd_decoder_->d_address_rs1;
  cmd_rowaddr_->a_addr_offset     << row_feed_->a_addr_offset;
  cmd_rowaddr_->b_fire_counter    << row_feed_->b_fire_counter;
  cmd_rowaddr_->d_fire_counter    << row_feed_->d_fire_counter;
  cmd_rowaddr_->block_size        << row_addr_block_size_;
  cmd_rowaddr_->ex_read_from_acc  << decoder_ex_read_from_acc_;
  cmd_rowaddr_->ws_no_transpose   << cmd_decoder_->ws_no_transpose;
  cmd_rowaddr_->a_rows            << cmd_decoder_->a_rows;
  cmd_rowaddr_->b_rows            << cmd_decoder_->b_rows;
  cmd_rowaddr_->start_inputting_a << cmd_state_->start_inputting_a;
  cmd_rowaddr_->start_inputting_b << cmd_state_->start_inputting_b;
  cmd_rowaddr_->start_inputting_d << cmd_state_->start_inputting_d;

  // row-padding logic input
  cmd_rowpad_->a_fire_counter << row_feed_->a_fire_counter;
  cmd_rowpad_->b_fire_counter << row_feed_->b_fire_counter;
  cmd_rowpad_->d_fire_counter << row_feed_->d_fire_counter;
  cmd_rowpad_->a_rows         << cmd_decoder_->a_rows;
  cmd_rowpad_->b_rows         << cmd_decoder_->b_rows;
  cmd_rowpad_->d_rows         << cmd_decoder_->d_rows;
  cmd_rowpad_->a_cols         << cmd_decoder_->a_cols;
  cmd_rowpad_->b_cols         << cmd_decoder_->b_cols;
  cmd_rowpad_->d_cols         << cmd_decoder_->d_cols;
  cmd_rowpad_->block_size     << row_addr_block_size_;

  // mesh completion-tag selection for future mesh-control queue enqueue path
  tag_select_->preload_cmd_place     << cmd_decoder_->preload_cmd_place;
  tag_select_->performing_single_mul << cmd_state_->performing_single_mul;
  tag_select_->c_address_rs2         << cmd_decoder_->c_address_rs2;

  // operand packaging for A/B/D read-priority logic
  op_pack_->a_address          << cmd_rowaddr_->a_address;
  op_pack_->b_address          << cmd_rowaddr_->b_address;
  op_pack_->d_address          << cmd_rowaddr_->d_address;
  op_pack_->a_address_rs1      << cmd_decoder_->a_address_rs1;
  op_pack_->b_address_rs2      << cmd_decoder_->b_address_rs2;
  op_pack_->d_address_rs1      << cmd_decoder_->d_address_rs1;
  op_pack_->start_inputting_a  << cmd_state_->start_inputting_a;
  op_pack_->start_inputting_b  << cmd_state_->start_inputting_b;
  op_pack_->start_inputting_d  << cmd_state_->start_inputting_d;
  op_pack_->a_fire_counter     << row_feed_->a_fire_counter;
  op_pack_->b_fire_counter     << row_feed_->b_fire_counter;
  op_pack_->d_fire_counter     << row_feed_->d_fire_counter;
  op_pack_->a_fire_started     << row_feed_->a_fire_started;
  op_pack_->b_fire_started     << row_feed_->b_fire_started;
  op_pack_->d_fire_started     << row_feed_->d_fire_started;

  // A/B/D read-priority gating; im2col is explicitly idle in this model stage.
  read_prio_->a_operand    << op_pack_->a_operand;
  read_prio_->b_operand    << op_pack_->b_operand;
  read_prio_->d_operand    << op_pack_->d_operand;
  read_prio_->total_rows   << cmd_rowaddr_->total_rows;
  read_prio_->im2col_wire  << im2col_wire_;
  read_prio_->im2col_en    << im2col_en_;

  // A/B/D operand-read requests toward the banked local memories.
  rd_req_->start_inputting_a << cmd_state_->start_inputting_a;
  rd_req_->start_inputting_b << cmd_state_->start_inputting_b;
  rd_req_->start_inputting_d << cmd_state_->start_inputting_d;
  rd_req_->a_address         << cmd_rowaddr_->a_address;
  rd_req_->b_address         << cmd_rowaddr_->b_address;
  rd_req_->d_address         << cmd_rowaddr_->d_address;
  rd_req_->a_valid           << read_prio_->a_valid;
  rd_req_->b_valid           << read_prio_->b_valid;
  rd_req_->d_valid           << read_prio_->d_valid;
  rd_req_->a_row_is_not_all_zeros << cmd_rowpad_->a_row_is_not_all_zeros;
  rd_req_->b_row_is_not_all_zeros << cmd_rowpad_->b_row_is_not_all_zeros;
  rd_req_->d_row_is_not_all_zeros << cmd_rowpad_->d_row_is_not_all_zeros;
  rd_req_->multiply_garbage       << cmd_decoder_->multiply_garbage;
  rd_req_->accumulate_zeros       << cmd_decoder_->accumulate_zeros;
  rd_req_->preload_zeros          << cmd_decoder_->preload_zeros;
  rd_req_->a_read_from_acc        << cmd_rowaddr_->a_read_from_acc;
  rd_req_->b_read_from_acc        << cmd_rowaddr_->b_read_from_acc;
  rd_req_->d_read_from_acc        << cmd_rowaddr_->d_read_from_acc;
  rd_req_->dataAbank              << cmd_rowaddr_->dataAbank;
  rd_req_->dataBbank              << cmd_rowaddr_->dataBbank;
  rd_req_->dataDbank              << cmd_rowaddr_->dataDbank;
  rd_req_->dataABankAcc           << cmd_rowaddr_->dataABankAcc;
  rd_req_->dataBBankAcc           << cmd_rowaddr_->dataBBankAcc;
  rd_req_->dataDBankAcc           << cmd_rowaddr_->dataDBankAcc;
  rd_req_->cntl_rdy               << cntl_rdy_;
  rd_req_->acc_scale              << cmd_state_->acc_scale;
  rd_req_->activation             << cmd_state_->activation;
  rd_req_->im2col_wire            << im2col_wire_;
  rd_req_->im2col_en              << im2col_en_;
  read_tag_->head0_bits          << cmd_queue_->head_bits[0];
  read_tag_->head1_bits          << cmd_queue_->head_bits[1];
  read_tag_->performing_mul_pre  << cmd_state_->performing_mul_pre;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    rd_req_->spad_read_req_rdy[bank] << spad_read_req_rdy[bank];
    read_tag_->read_val[bank]        << rd_req_->spad_read_req_val[bank];
    read_tag_->read_operand[bank]    << rd_req_->spad_read_req_operand[bank];
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    rd_req_->accum_read_req_rdy[bank] << accum_read_req_rdy[bank];
  }

  // Derived row-feed handshake signals. These will drive row-feed state and MQ
  // packaging once those paths are connected.
  feed_signals_->start_inputting_a << cmd_state_->start_inputting_a;
  feed_signals_->start_inputting_b << cmd_state_->start_inputting_b;
  feed_signals_->start_inputting_d << cmd_state_->start_inputting_d;
  feed_signals_->a_valid           << read_prio_->a_valid;
  feed_signals_->b_valid           << read_prio_->b_valid;
  feed_signals_->d_valid           << read_prio_->d_valid;
  feed_signals_->a_ready           << rd_req_->a_ready;
  feed_signals_->b_ready           << rd_req_->b_ready;
  feed_signals_->d_ready           << rd_req_->d_ready;

  row_feed_->firing        << feed_signals_->firing;
  row_feed_->a_fire        << feed_signals_->a_fire;
  row_feed_->b_fire        << feed_signals_->b_fire;
  row_feed_->d_fire        << feed_signals_->d_fire;
  row_feed_->total_rows    << cmd_rowaddr_->total_rows;
  row_feed_->a_addr_stride << cmd_state_->a_addr_stride;
  row_feed_->cntl_rdy      << cntl_rdy_;
  cmd_state_->about_to_fire_all_rows << row_feed_->about_to_fire_all_rows;
  cmd_state_->mesh_req_rdy           << mesher_->req_rdy;

  // Mesh-control packet packaging. Its output will feed MQ once MQ is installed
  // inside ExCtrl.
  mesh_cntl_pack_->perform_mul_pre        << cmd_state_->performing_mul_pre;
  mesh_cntl_pack_->perform_single_mul     << cmd_state_->performing_single_mul;
  mesh_cntl_pack_->perform_single_preload << cmd_state_->performing_single_preload;
  mesh_cntl_pack_->a_bank                 << cmd_rowaddr_->dataAbank;
  mesh_cntl_pack_->b_bank                 << cmd_rowaddr_->dataBbank;
  mesh_cntl_pack_->d_bank                 << cmd_rowaddr_->dataDbank;
  mesh_cntl_pack_->a_bank_acc             << cmd_rowaddr_->dataABankAcc;
  mesh_cntl_pack_->b_bank_acc             << cmd_rowaddr_->dataBBankAcc;
  mesh_cntl_pack_->d_bank_acc             << cmd_rowaddr_->dataDBankAcc;
  mesh_cntl_pack_->a_read_from_acc        << cmd_rowaddr_->a_read_from_acc;
  mesh_cntl_pack_->b_read_from_acc        << cmd_rowaddr_->b_read_from_acc;
  mesh_cntl_pack_->d_read_from_acc        << cmd_rowaddr_->d_read_from_acc;
  mesh_cntl_pack_->a_garbage              << cmd_rowaddr_->a_garbage;
  mesh_cntl_pack_->b_garbage              << cmd_rowaddr_->b_garbage;
  mesh_cntl_pack_->d_garbage              << cmd_rowaddr_->d_garbage;
  mesh_cntl_pack_->accumulate_zeros       << cmd_decoder_->accumulate_zeros;
  mesh_cntl_pack_->preload_zeros          << cmd_decoder_->preload_zeros;
  mesh_cntl_pack_->a_fire                 << feed_signals_->a_fire;
  mesh_cntl_pack_->b_fire                 << feed_signals_->b_fire;
  mesh_cntl_pack_->d_fire                 << feed_signals_->d_fire;
  mesh_cntl_pack_->a_unpadded_cols        << cmd_rowpad_->a_unpadded_cols;
  mesh_cntl_pack_->b_unpadded_cols        << cmd_rowpad_->b_unpadded_cols;
  mesh_cntl_pack_->d_unpadded_cols        << cmd_rowpad_->d_unpadded_cols;
  mesh_cntl_pack_->c_addr                 << cmd_decoder_->c_address_rs2;
  mesh_cntl_pack_->c_rows                 << cmd_decoder_->c_rows;
  mesh_cntl_pack_->c_cols                 << cmd_decoder_->c_cols;
  mesh_cntl_pack_->a_transpose            << cmd_state_->a_transpose;
  mesh_cntl_pack_->bd_transpose           << cmd_state_->bd_transpose;
  mesh_cntl_pack_->total_rows             << cmd_rowaddr_->total_rows;
  mesh_cntl_pack_->rs_tag_valid           << tag_select_->mesh_rs_tag_valid;
  mesh_cntl_pack_->rs_tag                 << tag_select_->mesh_rs_tag;
  mesh_cntl_pack_->dataflow               << cmd_state_->current_dataflow;
  mesh_cntl_pack_->prop                   << cmd_state_->prop;
  mesh_cntl_pack_->shift                  << cmd_state_->shift;
  mesh_cntl_pack_->im2colling             << im2colling_;
  mesh_cntl_pack_->first                  << row_feed_->first;

  // MQ: one control packet per active row-feed cycle, released by the
  // mesh-control dequeue logic.
  mesh_cntl_queue_->enq_val            << cmd_state_->computing;
  mesh_cntl_queue_->enq_bits           << mesh_cntl_pack_->enq_bits;
  mesh_cntl_queue_->mesh_cntl_deq_rdy  << mesh_cntl_deq_ctrl_->mesh_cntl_deq_rdy;

  // MQ control packet view for mesh input selection. Memory response and
  // Mesher-side ports remain disconnected until those paths are installed.
  mesh_in_sel_pad_->cntl_val           << mesh_cntl_queue_->cntl_val;
  mesh_in_sel_pad_->cntl_bits          << mesh_cntl_queue_->cntl_bits;
  mesh_in_sel_pad_->mesh_cntl_deq_fire << mesh_cntl_deq_ctrl_->mesh_cntl_deq_fire;

  // MQ release logic. Mesher ready inputs and request-valid output remain
  // disconnected until Mesher is installed in ExCtrl.
  mesh_cntl_deq_ctrl_->control_state << cmd_state_->control_state;
  mesh_cntl_deq_ctrl_->cntl_val      << mesh_cntl_queue_->cntl_val;
  mesh_cntl_deq_ctrl_->cntl_bits     << mesh_cntl_queue_->cntl_bits;
  mesh_cntl_deq_ctrl_->mesh_a_fire   << mesh_in_sel_pad_->mesh_a_fire;
  mesh_cntl_deq_ctrl_->mesh_b_fire   << mesh_in_sel_pad_->mesh_b_fire;
  mesh_cntl_deq_ctrl_->mesh_d_fire   << mesh_in_sel_pad_->mesh_d_fire;
  mesh_cntl_deq_ctrl_->operands_accepted << mesh_in_sel_pad_->accepted_Q_;
  mesh_cntl_deq_ctrl_->mesh_a_rdy    << mesher_->a_rdy;
  mesh_cntl_deq_ctrl_->mesh_b_rdy    << mesher_->b_rdy;
  mesh_cntl_deq_ctrl_->mesh_d_rdy    << mesher_->d_rdy;

  // Mesh-control request path: MQ supplies the request payload and the
  // dequeue controller supplies its valid signal.
  mesher_->req_bits << mesh_req_bits_;
  mesher_->req_val  << mesh_cntl_deq_ctrl_->mesh_cntl_req_val;
  mesh_cntl_deq_ctrl_->mesh_req_rdy << mesher_->req_rdy;
  cmd_state_->mesh_req_fire << mesh_cntl_deq_ctrl_->mesh_flush_fire;

  // A/B/D mesh-input path and its backpressure.
  mesher_->a_bits << mesh_in_sel_pad_->mesh_a;
  mesher_->a_val  << mesh_in_sel_pad_->mesh_a_val;
  mesh_in_sel_pad_->mesh_a_rdy << mesher_->a_rdy;
  mesher_->b_bits << mesh_in_sel_pad_->mesh_b;
  mesher_->b_val  << mesh_in_sel_pad_->mesh_b_val;
  mesh_in_sel_pad_->mesh_b_rdy << mesher_->b_rdy;
  mesher_->d_bits << mesh_in_sel_pad_->mesh_d;
  mesher_->d_val  << mesh_in_sel_pad_->mesh_d_val;
  mesh_in_sel_pad_->mesh_d_rdy << mesher_->d_rdy;

  // Memory response views and their per-bank consumption signals.
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    mesh_in_sel_pad_->spad_read_resp_val[bank]  << spad_read_resp_val[bank];
    mesh_in_sel_pad_->spad_read_resp_data[bank] << spad_read_resp_bits[bank];
    spad_read_resp_rdy[bank] << mesh_in_sel_pad_->spad_read_resp_rdy[bank];
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    mesh_in_sel_pad_->accum_read_resp_val[bank]  << accum_read_resp_val[bank];
    mesh_in_sel_pad_->accum_read_resp_data[bank] << accum_read_resp_bits[bank];
    accum_read_resp_rdy[bank] << mesh_in_sel_pad_->accum_read_resp_rdy[bank];
  }

  // Mesh result writeback to the banked local-memory write ports.
  writeback_->mesh_resp_val      << mesher_->resp_val;
  writeback_->mesh_resp_bits     << mesher_->resp_bits;
  writeback_->current_dataflow   << cmd_state_->current_dataflow;
  writeback_->c_addr_stride      << cmd_state_->c_addr_stride;
  writeback_->activation         << cmd_state_->activation;
  writeback_->aligned_to         << writeback_aligned_to_;
  writeback_->ex_write_to_spad   << decoder_ex_write_to_spad_;
  writeback_->ex_write_to_acc    << writeback_ex_write_to_acc_;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    writeback_->spad_write_rdy[bank] << spad_write_rdy[bank];
    spad_write_val[bank]             << writeback_->spad_write_val[bank];
    spad_write_bits[bank]            << writeback_->spad_write_bits[bank];
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    writeback_->accum_write_rdy[bank] << accum_write_rdy[bank];
    accum_write_val[bank]             << writeback_->accum_write_val[bank];
    accum_write_bits[bank]            << writeback_->accum_write_bits[bank];
  }

  UPDATE(updateReadPorts)
      .reads(rd_req_->spad_read_req_val,
             rd_req_->spad_read_req_addr,
             rd_req_->spad_read_req_from_dma)
      .reads(read_tag_->tag)
      .reads(rd_req_->accum_read_req_val,
             rd_req_->accum_read_req_addr,
             rd_req_->accum_read_req_scale,
             rd_req_->accum_read_req_full,
             rd_req_->accum_read_req_act)
      .reads(rd_req_->accum_read_req_igelu_qb,
             rd_req_->accum_read_req_igelu_qc,
             rd_req_->accum_read_req_iexp_qln2,
             rd_req_->accum_read_req_iexp_qln2_inv,
             rd_req_->accum_read_req_from_dma)
      .writes(spad_read_req_val,
              spad_read_req_bits,
              accum_read_req_val,
              accum_read_req_bits);
  UPDATE(updateMeshRequest)
      .reads(mesh_cntl_queue_->cntl_val, mesh_cntl_queue_->mesh_req_bits,
             cmd_state_->control_state, cmd_state_->current_dataflow, cmd_state_->in_prop_flush)
      .writes(mesh_req_bits_);
  UPDATE(updateDecoderInputs).writes(decoder_ex_read_from_acc_,
                                     decoder_ex_write_to_spad_,
                                     writeback_ex_write_to_acc_,
                                     writeback_aligned_to_,
                                     im2col_wire_,
                                     im2col_en_)
                             .writes(im2colling_, row_addr_block_size_);
}

ExCtrl::~ExCtrl() {
  delete writeback_;
  delete mesher_;
  delete mesh_cntl_deq_ctrl_;
  delete mesh_in_sel_pad_;
  delete mesh_cntl_queue_;
  delete mesh_cntl_pack_;
  delete feed_signals_;
  delete read_tag_;
  delete rd_req_;
  delete read_prio_;
  delete tag_select_;
  delete op_pack_;
  delete cmd_rowpad_;
  delete cmd_rowaddr_;
  delete row_feed_;
  delete cmd_state_;
  delete cmd_decoder_;
  delete completion_;
  delete cmd_queue_;
  delete preload_unroller_;
}

void ExCtrl::updateReadPorts() {
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    SpadBankReadReq req{};
    req.addr                 = rd_req_->spad_read_req_addr[bank];
    req.from_dma             = rd_req_->spad_read_req_from_dma[bank];
    req.tag                  = *read_tag_->tag[bank];
    spad_read_req_val[bank]  = rd_req_->spad_read_req_val[bank];
    spad_read_req_bits[bank] = req;
  }

  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    AccumBankReadReq req{};
    req.addr                  = rd_req_->accum_read_req_addr[bank];
    req.scale                 = rd_req_->accum_read_req_scale[bank];
    req.full                  = rd_req_->accum_read_req_full[bank];
    req.act                   = rd_req_->accum_read_req_act[bank];
    req.igelu_qb              = rd_req_->accum_read_req_igelu_qb[bank];
    req.igelu_qc              = rd_req_->accum_read_req_igelu_qc[bank];
    req.iexp_qln2             = rd_req_->accum_read_req_iexp_qln2[bank];
    req.iexp_qln2_inv         = rd_req_->accum_read_req_iexp_qln2_inv[bank];
    req.from_dma              = rd_req_->accum_read_req_from_dma[bank];
    accum_read_req_val[bank]  = rd_req_->accum_read_req_val[bank];
    accum_read_req_bits[bank] = req;
  }
}

// Once queued row inputs have drained, advance the mesh for one block
// without creating a new result destination or requiring operand reads.
void ExCtrl::updateMeshRequest() {
  auto req = *mesh_cntl_queue_->mesh_req_bits;
  if (cmd_state_->control_state == static_cast<unsigned>(ExCtrlFsmState::Flush) &&
      mesh_cntl_queue_->cntl_val == 0) {
    req = ExCtrlMeshReq{};
    req.pe_control.dataflow = cmd_state_->current_dataflow;
    req.pe_control.propagate = cmd_state_->in_prop_flush;
    req.total_rows = kDim;
    req.tag.addr = makeLocalAddr(0xffffffffu);
    req.flush = 1;
  }
  mesh_req_bits_ = req;
}

void ExCtrl::updateDecoderInputs() {
  decoder_ex_read_from_acc_         = bit(kDefaultConfig.ex_read_from_acc);
  decoder_ex_write_to_spad_         = bit(kDefaultConfig.ex_write_to_spad);
  writeback_ex_write_to_acc_        = bit(kDefaultConfig.ex_write_to_acc);
  writeback_aligned_to_             = static_cast<u32>(kDefaultConfig.aligned_to);
  im2col_wire_                      = 0;
  im2col_en_                        = 0;
  im2colling_                       = 0;
  row_addr_block_size_      = static_cast<u32>(kDefaultConfig.dim);
}

void ExCtrl::reset() {
  decoder_ex_read_from_acc_.reset(bit(kDefaultConfig.ex_read_from_acc));
  decoder_ex_write_to_spad_.reset(bit(kDefaultConfig.ex_write_to_spad));
  writeback_ex_write_to_acc_.reset(bit(kDefaultConfig.ex_write_to_acc));
  writeback_aligned_to_.reset(static_cast<u32>(kDefaultConfig.aligned_to));
  im2col_wire_.reset(0);
  im2col_en_.reset(0);
  im2colling_.reset(0);
  row_addr_block_size_.reset(static_cast<u32>(kDefaultConfig.dim));

  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    spad_read_req_val[bank].reset(0);
    spad_read_req_bits[bank].reset(SpadBankReadReq{});
  }

  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    accum_read_req_val[bank].reset(0);
    accum_read_req_bits[bank].reset(AccumBankReadReq{});
  }

}

} // namespace smesh
