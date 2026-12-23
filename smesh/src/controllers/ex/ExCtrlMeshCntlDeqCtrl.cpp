// **********************************************************************
// smesh/src/controllers/ex/ExCtrlMeshCntlDeqCtrl.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jul 30 2026

#include "ExCtrlMeshCntlDeqCtrl.hpp"
#include "ExCtrlState.hpp"

namespace smesh {

ExCtrlMeshCntlDeqCtrl::ExCtrlMeshCntlDeqCtrl(std::string /*name*/, IMPL_CTOR) {
  UPDATE(update)
      .reads(control_state,
             cntl_val, cntl_bits,
             mesh_a_fire, mesh_b_fire, mesh_d_fire,
             mesh_a_rdy, mesh_b_rdy)
      .reads(mesh_d_rdy, operands_accepted,
             mesh_req_rdy)
      .writes(mesh_cntl_deq_rdy, mesh_cntl_deq_fire,
              mesh_cntl_req_val, mesh_req_fire, mesh_flush_fire);
}

void ExCtrlMeshCntlDeqCtrl::update() {
  const auto cntl = *cntl_bits;
  const auto accepted = static_cast<unsigned>(*operands_accepted);
  // a valid mesh-control queue entry may be released if:
  // 1) every required A/B/D input has been accepted now or on an earlier cycle
  // or is not blocking (!cntl.a/b/d_fire or ! mesh_a/b/d_rdy)
  // 2) if this is the first entry of a request and Mesher is ready to accept it
  // (if it's not the first entry, presumably Mesher has already accepted it so,
  // we don't care about mesh_req_rdy).
  const auto next_mesh_cntl_deq_rdy = bit(
      (cntl.a_fire == 0 || (accepted & 1u) != 0 || mesh_a_fire != 0 || mesh_a_rdy == 0) &&
      (cntl.b_fire == 0 || (accepted & 2u) != 0 || mesh_b_fire != 0 || mesh_b_rdy == 0) &&
      (cntl.d_fire == 0 || (accepted & 4u) != 0 || mesh_d_fire != 0 || mesh_d_rdy == 0) &&
      (cntl.first == 0 || mesh_req_rdy != 0));
  mesh_cntl_deq_rdy  = next_mesh_cntl_deq_rdy;

  // mesh-control queue pops when this is true
  mesh_cntl_deq_fire = bit(cntl_val != 0 && next_mesh_cntl_deq_rdy != 0);


  // valid signal to Mesher's request port
  bit next_mesh_cntl_req_val =
      bit(control_state == static_cast<std::uint8_t>(ExCtrlFsmState::Flush));
  
  // Mesher req valid asserted only when:
  //   1. the mesh-control queue pops, and
  //   2. this cntl packet represents a real row-beat
  //      because at least one A/B/D stream was committed when it was formed.
  // For real operands, *_fire usually means a read request was accepted.
  // For zero/garbage/padded operands, *_fire can mean the stream advanced
  // without a real memory read.
  if (cntl_val != 0) {
    next_mesh_cntl_req_val =
        bit(mesh_cntl_deq_fire != 0 &&
            (cntl.a_fire != 0 || cntl.b_fire != 0 || cntl.d_fire != 0));
  }

  mesh_cntl_req_val = next_mesh_cntl_req_val;
  mesh_req_fire = bit(next_mesh_cntl_req_val == 1 && mesh_req_rdy == 1);
  mesh_flush_fire = bit(next_mesh_cntl_req_val == 1 && mesh_req_rdy == 1 &&
                        cntl_val == 0 && control_state == static_cast<unsigned>(ExCtrlFsmState::Flush));
}

} // namespace smesh
