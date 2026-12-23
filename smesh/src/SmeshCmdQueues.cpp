// **********************************************************************
// smesh/src/SmeshCmdQueues.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jul 10 2026
/*
Command-path queue implementations.
*/

#include "SmeshCmdQueues.hpp"

namespace smesh {

SmeshCmdQueue::SmeshCmdQueue(std::string /*name*/, IMPL_CTOR) {
  UPDATE(updateReady).writes(cmd_ready);
  UPDATE(updateAccept).reads(cmd_valid, cmd_bits).writes(cmd_out);
}

void SmeshCmdQueue::updateReady() {
  cmd_ready = bit(!cmd_out.full());
}

void SmeshCmdQueue::updateAccept() {
  if (cmd_out.full() || cmd_valid == 0) {
    return;
  }

  const auto cmd = *cmd_bits;
  cmd_out.push(cmd);

  trace("cmd_queue: accepted funct=%u", static_cast<unsigned>(cmd.funct));
}

SmeshLoopCmdAdapter::SmeshLoopCmdAdapter(std::string /*name*/, IMPL_CTOR) {
  mode_tagger_ = new variant::CmdModeTagger("CmdModeTagger");
  mode_tagger_->clk      << clk;
  mode_tagger_->cmd_val  << cmd_val;
  mode_tagger_->cmd_bits << head_bits_;
  mode_tagger_->cmd_rdy  << cmd_rdy;

  UPDATE(updateHead).reads(cmd_in, cmd_rdy).writes(cmd_val, head_bits_);
  UPDATE(updateTaggedCommand).reads(cmd_val, head_bits_, mode_tagger_->mode).writes(cmd_bits);
}

SmeshLoopCmdAdapter::~SmeshLoopCmdAdapter() {
  delete mode_tagger_;
}

void SmeshLoopCmdAdapter::updateHead() {
  cmd_val = bit(!cmd_in.empty());
  head_bits_ = SmeshCmd{};
  if (cmd_in.empty()) return;

  head_bits_ = cmd_in.peek();
  if (cmd_rdy == 1) cmd_in.pop();
}

// Attach the mode to the FIFO head before forwarding it to the loop unrollers.
void SmeshLoopCmdAdapter::updateTaggedCommand() {
  SmeshQueuedCmd packet{};
  if (cmd_val == 1) {
    packet.cmd = *head_bits_;
    packet.mode = *mode_tagger_->mode;
  }
  cmd_bits = packet;
}

void SmeshLoopCmdAdapter::reset() {
  cmd_val.reset(0);
  head_bits_.reset(SmeshCmd{});
  cmd_bits.reset(SmeshQueuedCmd{});
}

SmeshUnrolledCmdQueue::SmeshUnrolledCmdQueue(std::string /*name*/, IMPL_CTOR) {
  UPDATE(updateReady).writes(cmd_rdy);
  UPDATE(updateAccept).reads(cmd_val, cmd_bits).writes(cmd_out);
}

void SmeshUnrolledCmdQueue::updateReady() {
  cmd_rdy = bit(!cmd_out.full());
}

void SmeshUnrolledCmdQueue::updateAccept() {
  if (cmd_val == 0 || cmd_out.full()) return;

  const auto cmd = *cmd_bits;
  cmd_out.push(cmd);

  trace("unrolled_cmd_queue: accepted funct=%u", static_cast<unsigned>(cmd.cmd.funct));
}

void SmeshUnrolledCmdQueue::reset() {
  cmd_rdy.reset(0);
}

} // namespace smesh
