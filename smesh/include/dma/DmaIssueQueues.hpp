// **********************************************************************
// smesh/include/dma/DmaIssueQueues.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jul 10 2026
/*
DMA issue queue components.
*/

#pragma once

#include <cascade/Cascade.hpp>

#include "SmeshPorts.hpp"

namespace smesh {

// Original sizes store metadata queues to cover local-memory read latency.
constexpr std::size_t kDmaWriteNormDepth = kSpadReadDelay + 2;
constexpr std::size_t kDmaWriteScaleDepth = kSpadReadDelay + 2;
constexpr std::size_t kDmaWriteIssueDepth = kSpadReadDelay + 1;

template<std::size_t Depth>
struct DmaWriteQueueState {
  std::array<DmaWriteReq, Depth> entries{};
  std::size_t head = 0;
  std::size_t count = 0;
};

class DmaReadIssueQueue : public Component {
  DECLARE_COMPONENT(DmaReadIssueQueue);

 public:
  DmaReadIssueQueue(std::string name, COMPONENT_CTOR);

  Clock(clk);

  Input(bit, req_val);
  Output(bit, req_rdy);
  Input(DmaReadReq, req_bits);
  FifoOutput(DmaReadReq, req_out);

  void updateReady();
  void update();
  void reset();
};

class DmaWriteDispatchQueue : public Component {
  DECLARE_COMPONENT(DmaWriteDispatchQueue);

 public:
  DmaWriteDispatchQueue(std::string name, COMPONENT_CTOR);

  Clock(clk);

  Input(bit, req_val);
  Output(bit, req_rdy);
  Input(DmaWriteReq, req_bits);
  Output(bit, deq_val);          // explicit dequeue-side view of the head entry
  Output(DmaWriteReq, deq_bits); // explicit dequeue-side view of the head entry
  Input(bit, deq_rdy);           // external control says the head entry may advance
  void updateDeqView();
  void updateEnqReady();
  void updateStorage();
  void reset();

 private:
  struct Entry {
    bit valid = 0;
    DmaWriteReq bits{};
  };

  Output(Entry, entry_Q_);
  Register(Entry, entry_D_);
};

class DmaWriteNormQueue : public Component {
  DECLARE_COMPONENT(DmaWriteNormQueue);

 public:
  DmaWriteNormQueue(std::string name, COMPONENT_CTOR);

  Clock(clk);

  Input(bit, enq_val);           // wires tapped off tail of queue for external control
  Input(DmaWriteReq, enq_bits);  // wires tapped off tail of queue for external control
  Output(bit, enq_rdy);          // wires tapped off tail of queue for external control
  Output(bit, deq_val);
  Output(DmaWriteReq, deq_bits);
  Input(bit, deq_rdy);

  void updateEnqReady();
  void updateDeqView();
  void updateStorage();
  void reset();

 private:
  using State = DmaWriteQueueState<kDmaWriteNormDepth>;
  Output(State, state_Q_);
  Register(State, state_D_);
};

class DmaWriteScaleQueue : public Component {
  DECLARE_COMPONENT(DmaWriteScaleQueue);

 public:
  DmaWriteScaleQueue(std::string name, COMPONENT_CTOR);

  Clock(clk);

  Input(bit, enq_val);
  Input(DmaWriteReq, enq_bits);
  Output(bit, enq_rdy);
  Output(bit, deq_val);
  Output(DmaWriteReq, deq_bits);
  Input(bit, deq_rdy);

  void updateEnqReady();
  void updateDeqView();
  void updateStorage();
  void reset();

 private:
  using State = DmaWriteQueueState<kDmaWriteScaleDepth>;
  Output(State, state_Q_);
  Register(State, state_D_);
};

class DmaWriteIssueQueue : public Component {
  DECLARE_COMPONENT(DmaWriteIssueQueue);

 public:
  DmaWriteIssueQueue(std::string name, COMPONENT_CTOR);

  Clock(clk);

  Input(bit, enq_val);
  Input(DmaWriteReq, enq_bits);
  Output(bit, enq_rdy);
  Output(bit, deq_val);
  Output(DmaWriteReq, deq_bits);
  Input(bit, deq_rdy);

  void updateEnqReady();
  void updateDeqView();
  void updateStorage();
  void reset();

 private:
  using State = DmaWriteQueueState<kDmaWriteIssueDepth>;
  Output(State, state_Q_);
  Register(State, state_D_);
};

} // namespace smesh
