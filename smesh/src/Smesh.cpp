// **********************************************************************
// smesh/src/Smesh.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Sep 20 2026
/* Top-level Smesh composition. */

#include "Smesh.hpp"

namespace smesh {

Smesh::Smesh(std::string /*name*/, int mvin_scale_latency, bool transpose_preload_unroll, IMPL_CTOR) {
  cmd_queue_            = new SmeshCmdQueue("CmdQueue");
  loop_cmd_adapter_     = new SmeshLoopCmdAdapter("LoopCmdAdapter");
  loop_conv_            = new LoopConv("LoopConv");
  loop_matmul_          = new LoopMatmul("LoopMatmul");
  unrolled_cmd_queue_   = new SmeshUnrolledCmdQueue("UnrolledCmdQueue");
  rs_                   = new SmeshRS("RS");
  completion_arb_       = new ArbExLdStComplete("ArbExLdStComplete");
  ld_ctrl_              = new LdCtrl("LdCtrl");
  read_issue_queue_     = new DmaReadIssueQueue("DmaReadIssueQueue");
  ex_ctrl_              = new ExCtrl("ExCtrl", transpose_preload_unroll);
  st_ctrl_              = new StCtrl("StCtrl");
  write_dispatch_queue_ = new DmaWriteDispatchQueue("DmaWriteDispatchQueue");
  st_read_ctrl_         = new StReadCtrl("StReadCtrl");
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    arb_read_spad_[bank] = new ArbReadSpad("ArbReadSpad");
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    arb_read_accum_[bank] = new ArbReadAccum("ArbReadAccum");
  }
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    arb_write_spad_[bank] = new ArbWriteSpad("ArbWriteSpad", bank);
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    arb_write_accum_[bank] = new ArbWriteAccum("ArbWriteAccum", bank);
  }
  write_ctrl_ = new WriteCtrl("WriteCtrl");
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    arb_resp_spad_[bank] = new ArbRespSpad("ArbRespSpad");
  }
  write_norm_queue_     = new DmaWriteNormQueue("DmaWriteNormQueue");
  st_norm_ctrl_         = new StNormCtrl("StNormCtrl");
  normalizer_           = new Normalizer("Normalizer");
  acc_scale_unit_       = new AccScaleFinite("AccScaleFinite", kDefaultConfig.acc_scale_latency,
                                           true, true, kDefaultConfig.acc_scale_lanes);
  accum_ex_resp_        = new AccumExResp("AccumExResp");
  st_scale_ctrl_        = new StScaleCtrl("StScaleCtrl");
  write_scale_queue_    = new DmaWriteScaleQueue("DmaWriteScaleQueue");
  write_issue_queue_    = new DmaWriteIssueQueue("DmaWriteIssueQueue");
  st_issue_ctrl_        = new StIssueCtrl("StIssueCtrl");
  st_issue_mux_         = new StIssueMux("StIssueMux");
  dma_writer_           = new DmaWriter("DmaWriter");
  spad_writer_          = new SpadWriter("SpadWriter");
  dma_reader_           = new DmaReader("DmaReader");
  dma_mem_mux_          = new DmaMemMux("DmaMemMux");
  mvin_scale_split_     = new MvinScaleSplit("MvinScaleSplit");
  mvin_scale_           = new MvinScale("MvinScale", mvin_scale_latency);
  mvin_scale_acc_       = new MvinScaleAcc("MvinScaleAcc");
  pixel_repeater_       = new MvinPixelRepeater("MvinPixelRepeater");
  zero_writer_          = new ZeroWriter("ZeroWriter");
  zero_writer_pixel_repeater_ = new MvinPixelRepeater("ZeroWriterPixelRepeater");
  local_router_         = new MvinLocalRouter("MvinLocalRouter");
  spad_                 = new Spad("Spad");
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    spad_dma_read_pipe_[bank] = new SpadDmaReadPipe("SpadDmaReadPipe");
    spad_ex_read_pipe_[bank]  = new SpadExReadPipe("SpadExReadPipe");
    spad_read_route_[bank]    = new SpadReadRoute("SpadReadRoute");
  }
  accum_                = new Accum("Accum");
  completion_mux_       = new DmaReadCompletionMux("DmaReadCompletionMux");

  cmd_queue_->clk            << clk;
  loop_cmd_adapter_->clk     << clk;
  loop_conv_->clk            << clk;
  loop_matmul_->clk          << clk;
  unrolled_cmd_queue_->clk   << clk;
  rs_->clk                   << clk;
  completion_arb_->clk       << clk;
  ld_ctrl_->clk              << clk;
  read_issue_queue_->clk     << clk;
  ex_ctrl_->clk              << clk;
  st_ctrl_->clk              << clk;
  write_dispatch_queue_->clk << clk;
  st_read_ctrl_->clk         << clk;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    arb_read_spad_[bank]->clk << clk;
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    arb_read_accum_[bank]->clk << clk;
  }
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    arb_write_spad_[bank]->clk << clk;
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    arb_write_accum_[bank]->clk << clk;
  }
  write_ctrl_->clk           << clk;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    arb_resp_spad_[bank]->clk << clk;
  }
  write_norm_queue_->clk           << clk;
  st_norm_ctrl_->clk               << clk;
  normalizer_->clk                 << clk;
  acc_scale_unit_->clk             << clk;
  accum_ex_resp_->clk              << clk;
  st_scale_ctrl_->clk              << clk;
  write_scale_queue_->clk          << clk;
  write_issue_queue_->clk          << clk;
  st_issue_ctrl_->clk              << clk;
  st_issue_mux_->clk               << clk;
  dma_writer_->clk                 << clk;
  spad_writer_->clk                << clk;
  dma_reader_->clk                 << clk;
  dma_mem_mux_->clk                << clk;
  mvin_scale_split_->clk           << clk;
  mvin_scale_->clk                 << clk;
  mvin_scale_acc_->clk             << clk;
  pixel_repeater_->clk             << clk;
  zero_writer_->clk                << clk;
  zero_writer_pixel_repeater_->clk << clk;
  local_router_->clk               << clk;
  spad_->clk                       << clk;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    spad_dma_read_pipe_[bank]->clk << clk;
    spad_ex_read_pipe_[bank]->clk  << clk;
    spad_read_route_[bank]->clk    << clk;
  }
  accum_->clk                << clk;
  completion_mux_->clk       << clk;

  cmd_queue_->cmd_valid << cmd_valid;
  cmd_queue_->cmd_bits  << cmd_bits;
  cmd_ready             << cmd_queue_->cmd_ready;

  loop_cmd_adapter_->cmd_in     << cmd_queue_->cmd_out;
  // Original's front end expands convolution before the matmul unroller.
  loop_conv_->in_val            << loop_cmd_adapter_->cmd_val;
  loop_conv_->in_bits           << loop_cmd_adapter_->cmd_bits;
  loop_cmd_adapter_->cmd_rdy    << loop_conv_->in_rdy;
  loop_matmul_->in_val          << loop_conv_->out_val;
  loop_matmul_->in_bits         << loop_conv_->out_bits;
  loop_conv_->out_rdy           << loop_matmul_->in_rdy;
  loop_conv_->ld_completed      << conv_ld_completed_total_;
  loop_conv_->ex_completed      << rs_->conv_ex_completed;
  loop_conv_->st_completed      << conv_st_completed_total_;
  unrolled_cmd_queue_->cmd_val  << loop_matmul_->out_val;
  unrolled_cmd_queue_->cmd_bits << loop_matmul_->out_bits;
  loop_matmul_->out_rdy         << unrolled_cmd_queue_->cmd_rdy;
  loop_matmul_->ld_completed    << rs_->loop_ld_completed;
  loop_matmul_->ex_completed    << rs_->loop_ex_completed;
  loop_matmul_->st_completed    << loop_st_completed_total_;
  rs_->alloc_in    << unrolled_cmd_queue_->cmd_out;
  ld_ctrl_->cmd_val << rs_->issue_ld_val;
  ld_ctrl_->cmd_bits << rs_->issue_ld_bits;
  rs_->issue_ld_rdy << ld_ctrl_->cmd_rdy;
  completion_arb_->ld_completed_val  << ld_ctrl_->completed_val;
  completion_arb_->ld_completed_bits << ld_ctrl_->completed_bits;
  ld_ctrl_->completed_rdy << completion_arb_->ld_completed_rdy;
  completion_arb_->ex_completed_val << ex_ctrl_->completed_val;
  completion_arb_->ex_completed_bits << ex_ctrl_->completed_bits;
  completion_arb_->st_completed_val << st_ctrl_->completed_val;
  completion_arb_->st_completed_bits << st_ctrl_->completed_bits;
  st_ctrl_->completed_rdy << completion_arb_->st_completed_rdy;
  rs_->completed   << completion_arb_->rs_completed;
  // Zero-fill bypasses the read-issue queue, DmaReader, and both scale branches.
  read_issue_queue_->req_val           << read_issue_val_;
  read_issue_queue_->req_bits          << ld_ctrl_->dma_req_bits;
  ld_ctrl_->dma_req_rdy                << load_req_rdy_;
  zero_writer_->req_val                << zero_req_val_;
  zero_writer_->req_bits               << ld_ctrl_->dma_req_bits;
  zero_writer_pixel_repeater_->in_val  << zero_writer_->resp_val;
  zero_writer_pixel_repeater_->in_bits << zero_writer_->resp_bits;
  zero_writer_->resp_rdy               << zero_writer_pixel_repeater_->in_rdy;
  zero_writer_pixel_repeater_->out_rdy << zero_resp_rdy_;
  dma_reader_->req_in               << read_issue_queue_->req_out;
  ex_ctrl_->cmd_val                 << rs_->issue_ex_val;
  ex_ctrl_->cmd_bits                << rs_->issue_ex_bits;
  rs_->issue_ex_rdy                 << ex_ctrl_->cmd_rdy;
  st_ctrl_->cmd_val                 << rs_->issue_st_val;
  st_ctrl_->cmd_bits                << rs_->issue_st_bits;
  rs_->issue_st_rdy                 << st_ctrl_->cmd_rdy;
  write_dispatch_queue_->req_val    << st_ctrl_->dma_req_val;
  write_dispatch_queue_->req_bits   << st_ctrl_->dma_req_bits;
  st_ctrl_->dma_req_rdy             << write_dispatch_queue_->req_rdy;
  st_read_ctrl_->dispatch_val       << write_dispatch_queue_->deq_val;
  st_read_ctrl_->dispatch_bits      << write_dispatch_queue_->deq_bits;
  st_read_ctrl_->norm_rdy           << write_norm_queue_->enq_rdy;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    st_read_ctrl_->spad_read_req_rdy[bank] << arb_read_spad_[bank]->dmawrite_rdy;
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    st_read_ctrl_->accum_read_req_rdy[bank] << arb_read_accum_[bank]->dmawrite_rdy;
  }
  write_dispatch_queue_->deq_rdy << st_read_ctrl_->read_req_fire;
  write_norm_queue_->enq_val   << st_read_ctrl_->read_req_fire;
  write_norm_queue_->enq_bits  << write_dispatch_queue_->deq_bits;
  st_ctrl_->dma_resp_val << st_read_ctrl_->dma_resp_val;
  st_ctrl_->dma_resp_bits << st_read_ctrl_->dma_resp_bits;
  st_read_ctrl_->dma_resp_rdy << st_ctrl_->dma_resp_rdy;
  st_norm_ctrl_->norm_deq_val  << write_norm_queue_->deq_val;
  st_norm_ctrl_->norm_deq_bits << write_norm_queue_->deq_bits;
  st_norm_ctrl_->normalizer_cmd_rdy << normalizer_->req_rdy;
  normalizer_->req_val  << st_norm_ctrl_->normalizer_cmd_val;
  normalizer_->req_bits << st_norm_ctrl_->normalizer_req_bits;
  st_scale_ctrl_->normalizer_resp_val  << normalizer_->resp_val;
  st_scale_ctrl_->normalizer_resp_bits << normalizer_->resp_bits;
  normalizer_->resp_rdy                << st_scale_ctrl_->normalizer_resp_rdy;
  st_norm_ctrl_->scale_enq_rdy << write_scale_queue_->enq_rdy;
  write_scale_queue_->enq_val  << st_norm_ctrl_->scale_enq_val;
  write_scale_queue_->enq_bits << write_norm_queue_->deq_bits;
  write_norm_queue_->deq_rdy   << st_norm_ctrl_->norm_deq_rdy;
  st_scale_ctrl_->scale_deq_val << write_scale_queue_->deq_val;
  st_scale_ctrl_->scale_deq_bits << write_scale_queue_->deq_bits;
  write_scale_queue_->deq_rdy   << st_scale_ctrl_->scale_deq_rdy;
  st_scale_ctrl_->acc_scale_req_rdy << acc_scale_unit_->req_rdy;
  acc_scale_unit_->req_val  << st_scale_ctrl_->acc_scale_req_val;
  acc_scale_unit_->req_bits << st_scale_ctrl_->acc_scale_req_bits;
  st_scale_ctrl_->issue_enq_rdy << write_issue_queue_->enq_rdy;
  write_issue_queue_->enq_val  << st_scale_ctrl_->issue_enq_val;
  write_issue_queue_->enq_bits << write_scale_queue_->deq_bits;
  st_issue_ctrl_->issue_deq_val  << write_issue_queue_->deq_val;
  st_issue_ctrl_->issue_deq_bits << write_issue_queue_->deq_bits;
  st_issue_ctrl_->dma_writer_req_rdy  << dma_writer_->req_rdy;
  st_issue_ctrl_->spad_writer_req_rdy << spad_writer_->req_rdy;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    st_issue_ctrl_->spad_data_val[bank] << spad_dma_read_pipe_[bank]->out_val;
  }
  st_issue_ctrl_->acc_data_val        << acc_scale_unit_->out_val;
  st_issue_ctrl_->acc_data_bits       << acc_scale_unit_->out_bits;
  st_issue_mux_->issue_bits       << write_issue_queue_->deq_bits;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    st_issue_mux_->spad_data_bits[bank] << spad_dma_read_pipe_[bank]->out_bits;
  }
  st_issue_mux_->acc_data_bits    << acc_scale_unit_->out_bits;
  st_issue_mux_->data_source_sel  << st_issue_ctrl_->data_source_sel;
  st_issue_mux_->final_data_sel   << st_issue_ctrl_->final_data_sel;
  st_issue_mux_->write_data_is_all_zeros  << st_issue_ctrl_->write_data_is_all_zeros;
  st_issue_mux_->write_data_is_full_width << st_issue_ctrl_->write_data_is_full_width;
  dma_writer_->req_val  << st_issue_ctrl_->dma_writer_req_val;
  dma_writer_->req_bits << st_issue_mux_->writer_req_bits;
  spad_writer_->req_val  << st_issue_ctrl_->spad_writer_req_val;
  spad_writer_->req_bits << st_issue_mux_->writer_req_bits;
  dma_mem_mux_->read_req << dma_reader_->mem_req;
  dma_mem_mux_->write_req << dma_writer_->mem_req;
  dma_reader_->mem_resp << dma_mem_mux_->read_resp;
  spad_writer_->spad_write_out.sendToBitBucket();      // later: connect to store-spad destination path
  write_issue_queue_->deq_rdy << st_issue_ctrl_->issue_deq_rdy;
  mvin_scale_split_->in_val  << dma_reader_->resp_val;
  mvin_scale_split_->in_bits << dma_reader_->resp_bits;
  dma_reader_->resp_rdy      << mvin_scale_split_->in_rdy;
  mvin_scale_->in_val        << mvin_scale_split_->normal_val;
  mvin_scale_->in_bits       << mvin_scale_split_->normal_bits;
  mvin_scale_split_->normal_rdy << mvin_scale_->in_rdy;
  mvin_scale_acc_->in_val    << mvin_scale_split_->acc_val;
  mvin_scale_acc_->in_bits   << mvin_scale_split_->acc_bits;
  mvin_scale_split_->acc_rdy << mvin_scale_acc_->in_rdy;
  mvin_scale_acc_->out_rdy   << write_ctrl_->dmaread_accum_full_rdy;
  pixel_repeater_->in_val   << mvin_scale_->out_val;
  pixel_repeater_->in_bits  << mvin_scale_->out_bits;
  mvin_scale_->out_rdy       << pixel_repeater_->in_rdy;
  local_router_->in_val      << pixel_repeater_->out_val;
  local_router_->in_bits     << pixel_repeater_->out_bits;
  pixel_repeater_->out_rdy  << local_router_->in_rdy;
  local_router_->dmaread_spad_rdy << write_ctrl_->dmaread_spad_rdy;
  local_router_->dmaread_accum_rdy << write_ctrl_->dmaread_accum_rdy;
  write_ctrl_->dmaread_spad_val        << local_router_->dmaread_spad_val;
  write_ctrl_->dmaread_spad_bits       << local_router_->dmaread_spad_bits;
  write_ctrl_->dmaread_accum_val       << local_router_->dmaread_accum_val;
  write_ctrl_->dmaread_accum_bits      << local_router_->dmaread_accum_bits;
  write_ctrl_->dmaread_accum_full_val  << mvin_scale_acc_->out_val;
  write_ctrl_->dmaread_accum_full_bits << mvin_scale_acc_->out_bits;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    // Route ExCtrl writeback through this bank's normal write arbiter.
    arb_write_spad_[bank]->exwrite_val      << ex_ctrl_->spad_write_val[bank];
    arb_write_spad_[bank]->exwrite_bits     << ex_ctrl_->spad_write_bits[bank];
    ex_ctrl_->spad_write_rdy[bank]          << arb_write_spad_[bank]->exwrite_rdy;
    arb_write_spad_[bank]->dmaread_val      << write_ctrl_->arb_spad_dmaread_val[bank];
    arb_write_spad_[bank]->dmaread_bits     << write_ctrl_->arb_spad_dmaread_bits[bank];
    write_ctrl_->arb_spad_dmaread_rdy[bank] << arb_write_spad_[bank]->dmaread_rdy;
    arb_write_spad_[bank]->zerowrite_val    << zero_spad_val_[bank];
    arb_write_spad_[bank]->zerowrite_bits   << zero_writer_pixel_repeater_->out_bits;
    zero_spad_rdy_[bank]                    << arb_write_spad_[bank]->zerowrite_rdy;
    arb_write_spad_[bank]->write_rdy        << spad_->write_rdy_bnk[bank];
    spad_->write_val_bnk[bank]              << arb_write_spad_[bank]->write_val;
    spad_->write_bits_bnk[bank]             << arb_write_spad_[bank]->write_bits;
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    // Route ExCtrl accumulator writeback through this bank's write arbiter.
    arb_write_accum_[bank]->exwrite_val           << ex_ctrl_->accum_write_val[bank];
    arb_write_accum_[bank]->exwrite_bits          << ex_ctrl_->accum_write_bits[bank];
    ex_ctrl_->accum_write_rdy[bank]               << arb_write_accum_[bank]->exwrite_rdy;
    arb_write_accum_[bank]->dmaread_val           << write_ctrl_->arb_accum_dmaread_val[bank];
    arb_write_accum_[bank]->dmaread_bits          << write_ctrl_->arb_accum_dmaread_bits[bank];
    write_ctrl_->arb_accum_dmaread_rdy[bank]      << arb_write_accum_[bank]->dmaread_rdy;
    arb_write_accum_[bank]->dmaread_full_val      << write_ctrl_->arb_accum_dmaread_full_val[bank];
    arb_write_accum_[bank]->dmaread_full_bits     << write_ctrl_->arb_accum_dmaread_full_bits[bank];
    write_ctrl_->arb_accum_dmaread_full_rdy[bank] << arb_write_accum_[bank]->dmaread_full_rdy;
    arb_write_accum_[bank]->zerowrite_val         << zero_accum_val_[bank];
    arb_write_accum_[bank]->zerowrite_bits        << zero_writer_pixel_repeater_->out_bits;
    zero_accum_rdy_[bank]                         << arb_write_accum_[bank]->zerowrite_rdy;
    arb_write_accum_[bank]->write_rdy             << accum_->write_rdy_bnk[bank];
    accum_->write_val_bnk[bank]                   << arb_write_accum_[bank]->write_val;
    accum_->write_bits_bnk[bank]                  << arb_write_accum_[bank]->write_bits;
  }
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    arb_read_spad_[bank]->exread_val    << ex_ctrl_->spad_read_req_val[bank];
    arb_read_spad_[bank]->exread_bits   << ex_ctrl_->spad_read_req_bits[bank];
    ex_ctrl_->spad_read_req_rdy[bank]   << arb_read_spad_[bank]->exread_rdy;
    arb_read_spad_[bank]->dmawrite_val  << st_read_ctrl_->dmawrite_spad[bank];
    arb_read_spad_[bank]->dmawrite_bits << st_read_ctrl_->spad_req_bits[bank];
    arb_read_spad_[bank]->read_req_rdy  << spad_->read_req_rdy_bnk[bank];
    spad_->read_req_val_bnk[bank]       << arb_read_spad_[bank]->read_req_val;
    spad_->read_req_bits_bnk[bank]      << arb_read_spad_[bank]->read_req_bits;
  }
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    spad_dma_read_pipe_[bank]->resp_val  << spad_->read_resp_val_bnk[bank];
    spad_dma_read_pipe_[bank]->resp_bits << spad_->read_resp_bits_bnk[bank];
    spad_ex_read_pipe_[bank]->resp_val   << spad_->read_resp_val_bnk[bank];
    spad_ex_read_pipe_[bank]->resp_bits  << spad_->read_resp_bits_bnk[bank];
    spad_read_route_[bank]->in_val       << spad_ex_read_pipe_[bank]->out_val;
    spad_read_route_[bank]->in_bits      << spad_ex_read_pipe_[bank]->out_bits;
    spad_ex_read_pipe_[bank]->out_rdy    << spad_read_route_[bank]->in_rdy;
    ex_ctrl_->spad_read_resp_val[bank]   << spad_read_route_[bank]->out_val;
    ex_ctrl_->spad_read_resp_bits[bank]  << spad_read_route_[bank]->out_bits;
    spad_read_route_[bank]->out_rdy      << ex_ctrl_->spad_read_resp_rdy[bank];
    arb_resp_spad_[bank]->read_resp_val  << spad_->read_resp_val_bnk[bank];
    arb_resp_spad_[bank]->read_resp_bits << spad_->read_resp_bits_bnk[bank];
    arb_resp_spad_[bank]->dma_resp_rdy   << spad_dma_read_pipe_[bank]->resp_rdy;
    arb_resp_spad_[bank]->ex_resp_rdy    << spad_ex_read_pipe_[bank]->resp_rdy;
    spad_->read_resp_rdy_bnk[bank]       << arb_resp_spad_[bank]->read_resp_rdy;
  }
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    spad_dma_read_pipe_[bank]->out_rdy << st_issue_ctrl_->spad_data_rdy[bank];
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    arb_read_accum_[bank]->exread_val    << ex_ctrl_->accum_read_req_val[bank];
    arb_read_accum_[bank]->exread_bits   << ex_ctrl_->accum_read_req_bits[bank];
    ex_ctrl_->accum_read_req_rdy[bank]   << arb_read_accum_[bank]->exread_rdy;
    arb_read_accum_[bank]->dmawrite_val  << st_read_ctrl_->dmawrite_accum[bank];
    arb_read_accum_[bank]->dmawrite_bits << st_read_ctrl_->accum_req_bits[bank];
    arb_read_accum_[bank]->read_req_rdy  << accum_->read_req_rdy_bnk[bank];
    accum_->read_req_val_bnk[bank]    << arb_read_accum_[bank]->read_req_val;
    accum_->read_req_bits_bnk[bank]   << arb_read_accum_[bank]->read_req_bits;
  }
  acc_scale_unit_->out_rdy_issue  << st_issue_ctrl_->acc_data_rdy;
  acc_scale_unit_->out_rdy_exresp << accum_ex_resp_->acc_rdy_exresp;
  accum_ex_resp_->acc_val         << acc_scale_unit_->out_val;
  accum_ex_resp_->acc_bits        << acc_scale_unit_->out_bits;
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    ex_ctrl_->accum_read_resp_val[bank]  << accum_ex_resp_->ex_resp_val[bank];
    ex_ctrl_->accum_read_resp_bits[bank] << accum_ex_resp_->ex_resp_bits[bank];
    accum_ex_resp_->ex_resp_rdy[bank]    << ex_ctrl_->accum_read_resp_rdy[bank];
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    st_norm_ctrl_->accum_read_resp_val[bank]  << accum_->read_resp_val_bnk[bank];
    st_norm_ctrl_->accum_read_resp_bits[bank] << accum_->read_resp_bits_bnk[bank];
    accum_->read_resp_rdy_bnk[bank]           << st_norm_ctrl_->accum_read_resp_rdy[bank];
  }
  completion_mux_->spad_in  << spad_->dma_resp;
  completion_mux_->accum_in << accum_->dma_resp;
  ld_ctrl_->dma_resp_val << completion_mux_->dma_resp_val;
  ld_ctrl_->dma_resp_bits << completion_mux_->dma_resp_bits;
  rs_->setLoadIssuePortEnabled(true);
  rs_->setStoreIssuePortEnabled(true);
  // Enable Execute commands from the reservation station.
  rs_->setExecuteIssuePortEnabled(true);

  UPDATE(update);
  UPDATE(updateLoadRequest).reads(ld_ctrl_->dma_req_val, ld_ctrl_->dma_req_bits)
      .writes(read_issue_val_, zero_req_val_);
  UPDATE(updateLoadReady).reads(ld_ctrl_->dma_req_bits, read_issue_queue_->req_rdy,
                                zero_writer_->req_rdy).writes(load_req_rdy_);
  UPDATE(updateZeroWrites)
      .reads(zero_writer_pixel_repeater_->out_val, zero_writer_pixel_repeater_->out_bits,
             local_router_->dmaread_spad_val, local_router_->dmaread_spad_bits,
             local_router_->dmaread_accum_val, local_router_->dmaread_accum_bits,
             mvin_scale_acc_->out_val, mvin_scale_acc_->out_bits)
      .writes(zero_spad_val_, zero_accum_val_);
  UPDATE(updateZeroReady).reads(zero_spad_val_, zero_accum_val_,
                                zero_spad_rdy_, zero_accum_rdy_).writes(zero_resp_rdy_);
  UPDATE(updateLoopCompletions)
      .reads(rs_->loop_st_completed, rs_->loop_st_config_issued)
      .reads(rs_->conv_ld_completed, rs_->conv_ld_config_issued, rs_->conv_st_completed, rs_->conv_st_config_issued)
      .writes(loop_st_completed_total_, conv_ld_completed_total_, conv_st_completed_total_);
}

Smesh::~Smesh() {
  delete completion_mux_;
  delete accum_;
  for (auto* route : spad_read_route_) {
    delete route;
  }
  for (auto* pipe : spad_dma_read_pipe_) {
    delete pipe;
  }
  for (auto* pipe : spad_ex_read_pipe_) {
    delete pipe;
  }
  delete spad_;
  delete local_router_;
  delete pixel_repeater_;
  delete zero_writer_pixel_repeater_;
  delete zero_writer_;
  delete mvin_scale_acc_;
  delete mvin_scale_;
  delete mvin_scale_split_;
  delete dma_reader_;
  delete dma_mem_mux_;
  delete spad_writer_;
  delete dma_writer_;
  delete st_issue_mux_;
  delete write_issue_queue_;
  delete st_issue_ctrl_;
  delete write_scale_queue_;
  delete st_scale_ctrl_;
  delete accum_ex_resp_;
  delete acc_scale_unit_;
  delete normalizer_;
  delete st_norm_ctrl_;
  delete write_norm_queue_;
  for (auto* arb : arb_resp_spad_) {
    delete arb;
  }
  delete write_ctrl_;
  for (auto* arb : arb_write_accum_) {
    delete arb;
  }
  for (auto* arb : arb_write_spad_) {
    delete arb;
  }
  for (auto* arb : arb_read_accum_) {
    delete arb;
  }
  for (auto* arb : arb_read_spad_) {
    delete arb;
  }
  delete st_read_ctrl_;
  delete write_dispatch_queue_;
  delete st_ctrl_;
  delete ex_ctrl_;
  delete read_issue_queue_;
  delete ld_ctrl_;
  delete completion_arb_;
  delete rs_;
  delete unrolled_cmd_queue_;
  delete loop_matmul_;
  delete loop_conv_;
  delete loop_cmd_adapter_;
  delete cmd_queue_;
}

void Smesh::updateLoopCompletions() {
  // CONFIG retires on RS issue; ordinary commands return credits on completion.
  conv_ld_completed_total_ = unsigned(*rs_->conv_ld_completed) + unsigned(*rs_->conv_ld_config_issued);
  conv_st_completed_total_ = unsigned(*rs_->conv_st_completed) + unsigned(*rs_->conv_st_config_issued);
  loop_st_completed_total_ = static_cast<std::uint8_t>(
      static_cast<std::uint8_t>(*rs_->loop_st_completed) +
      static_cast<std::uint8_t>(*rs_->loop_st_config_issued));
}

void Smesh::update() {
  rs_->setLoadIssuePortEnabled(true);
  rs_->setStoreIssuePortEnabled(true);
  rs_->setExecuteIssuePortEnabled(true);
}

// Select Original's separate zero-fill branch before requests enter read_issue_queue_.
// TODO: define protection for overlapping writes from the two load branches.
// RS releases same-load-queue dependencies on issue, so a zero fill can overtake
// an older memory load to the same address; bank arbitration alone cannot order them.
void Smesh::updateLoadRequest() {
  const bool zeros = ld_ctrl_->dma_req_bits->all_zeros == 1;
  read_issue_val_  = bit(ld_ctrl_->dma_req_val == 1 && !zeros);
  zero_req_val_    = bit(ld_ctrl_->dma_req_val == 1 && zeros);
}

void Smesh::updateLoadReady() {
  load_req_rdy_ = ld_ctrl_->dma_req_bits->all_zeros == 1 ? *zero_writer_->req_rdy : *read_issue_queue_->req_rdy;
}

// Route zero rows to one bank only. Normal load completions take precedence,
// even across banks, so a memory never accepts two final DMA writes together.
void Smesh::updateZeroWrites() {
  const auto row = *zero_writer_pixel_repeater_->out_bits;
  const bool normal_final =
      (local_router_->dmaread_spad_val == 1 && local_router_->dmaread_spad_bits->last == 1) ||
      (local_router_->dmaread_accum_val == 1 && local_router_->dmaread_accum_bits->last == 1) ||
      (mvin_scale_acc_->out_val == 1 && mvin_scale_acc_->out_bits->last == 1);
  const bool valid = zero_writer_pixel_repeater_->out_val == 1 && !normal_final;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank)
    zero_spad_val_[bank] = bit(valid && !row.laddr.is_acc_addr() && row.laddr.sp_bank() == bank);
  for (std::size_t bank = 0; bank < kAccBanks; ++bank)
    zero_accum_val_[bank] = bit(valid && row.laddr.is_acc_addr() && row.laddr.acc_bank() == bank);
}

void Smesh::updateZeroReady() {
  bool ready = false;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank)
    ready |= zero_spad_val_[bank] == 1 && zero_spad_rdy_[bank] == 1;
  for (std::size_t bank = 0; bank < kAccBanks; ++bank)
    ready |= zero_accum_val_[bank] == 1 && zero_accum_rdy_[bank] == 1;
  zero_resp_rdy_ = bit(ready);
}

void Smesh::reset() {
  rs_->setLoadIssuePortEnabled(true);
  rs_->setStoreIssuePortEnabled(true);
  rs_->setExecuteIssuePortEnabled(true);
  read_issue_val_.reset(0);
  zero_req_val_.reset(0);
  load_req_rdy_.reset(0);
  zero_resp_rdy_.reset(0);
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) zero_spad_val_[bank].reset(0);
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) zero_accum_val_[bank].reset(0);
  loop_st_completed_total_.reset(0);
  conv_ld_completed_total_.reset(0);
  conv_st_completed_total_.reset(0);
  trace("smesh: reset");
}

} // namespace smesh
