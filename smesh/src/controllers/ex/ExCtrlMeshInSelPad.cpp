// **********************************************************************
// smesh/src/controllers/ex/ExCtrlMeshInSelPad.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jul 29 2026

#include "ExCtrlMeshInSelPad.hpp"

#include <cassert>

namespace smesh {

TraceKey(ex_ctrl_mesh_in_sel_pad_view);

namespace {
// check that a bank index is in range, and convert to std::size_t
std::size_t checkedBankIndex(std::uint32_t index, std::size_t size) {
  assert(size > 0);
  assert(static_cast<std::size_t>(index) < size);
  return static_cast<std::size_t>(index);
}
// TODO: keeping this for now because im2col used u64, but I haven't even implemented im2col
MeshInputRow padInputRow(u64 unpadded, std::uint32_t unpadded_cols) {
  MeshInputRow padded{};
  const std::size_t cols = unpadded_cols < kDim ? unpadded_cols : kDim;
  for (std::size_t lane = 0; lane < cols; ++lane) {
    padded[lane] = static_cast<Elem>((unpadded >> (lane * 8)) & u64{0xff});
  }
  return padded;
}

MeshInputRow padInputRow(const MeshInputRow& unpadded, std::uint32_t unpadded_cols) {
  MeshInputRow padded{};
  const std::size_t cols = unpadded_cols < kDim ? unpadded_cols : kDim;
  for (std::size_t lane = 0; lane < cols; ++lane) {
    padded[lane] = unpadded[lane];
  }
  return padded;
}

} // namespace

ExCtrlMeshInSelPad::ExCtrlMeshInSelPad(std::string /*name*/, IMPL_CTOR) {
  accepted_Q_ <= accepted_D_;
  UPDATE(updateReadRespReady)
      .reads(cntl_bits, mesh_cntl_deq_fire,
             mesh_a_fire, mesh_b_fire, mesh_d_fire,
             spad_read_resp_data, accum_read_resp_data)
      .reads(cntl_val, spad_read_resp_val, accum_read_resp_val)
      .writes(spad_read_resp_rdy, accum_read_resp_rdy);

  UPDATE(update)
      .reads(cntl_val,
             cntl_bits,
             im2col_data,
             im2col_val,
             mesh_a_rdy, mesh_b_rdy, mesh_d_rdy)
      .reads(spad_read_resp_val)
      .reads(accum_read_resp_val, spad_read_resp_data)
      .reads(accum_read_resp_data)
      .reads(accepted_Q_)
      .writes(mesh_a, mesh_b, mesh_d, mesh_a_val, mesh_b_val, mesh_d_val)
      .writes(mesh_a_fire, mesh_b_fire, mesh_d_fire);
  UPDATE(updateAccepted).reads(accepted_Q_, mesh_cntl_deq_fire,
      mesh_a_fire, mesh_b_fire, mesh_d_fire)
      .writes(accepted_D_);
}

void ExCtrlMeshInSelPad::updateReadRespReady() {
  const auto cntl = *cntl_bits;
  const auto a_spad_index = checkedBankIndex(cntl.a_bank, kSpBanks);
  const auto b_spad_index = checkedBankIndex(cntl.b_bank, kSpBanks);
  const auto d_spad_index = checkedBankIndex(cntl.d_bank, kSpBanks);
  const auto a_acc_index  = checkedBankIndex(cntl.a_bank_acc, kAccBanks);
  const auto b_acc_index  = checkedBankIndex(cntl.b_bank_acc, kAccBanks);
  const auto d_acc_index  = checkedBankIndex(cntl.d_bank_acc, kAccBanks);

  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    spad_read_resp_rdy[bank] = 0;
  }
  for (std::size_t bank = 0; bank < kAccBanks; ++bank) {
    accum_read_resp_rdy[bank] = 0;
  }

  // Consume each memory response on its own mesh-input handshake, even
  // if another operand is still holding the control queue head in place.
  if (cntl_val == 1) {
    if (cntl.a_fire != 0 && mesh_a_fire != 0 && cntl.a_garbage == 0 &&
        cntl.a_unpadded_cols > 0 && cntl.im2colling == 0) {
      if (cntl.a_read_from_acc != 0) {
        accum_read_resp_rdy[a_acc_index] = bit(
            accum_read_resp_data[a_acc_index]->from_dma == 0);
      } else {
        spad_read_resp_rdy[a_spad_index] = bit(
            spad_read_resp_data[a_spad_index]->from_dma == 0);
      }
    }

    if (cntl.b_fire != 0 && mesh_b_fire != 0 && cntl.b_garbage == 0 &&
        cntl.accumulate_zeros == 0 && cntl.b_unpadded_cols > 0) {
      if (cntl.b_read_from_acc != 0) {
        accum_read_resp_rdy[b_acc_index] = bit(
            accum_read_resp_data[b_acc_index]->from_dma == 0);
      } else {
        spad_read_resp_rdy[b_spad_index] = bit(
            spad_read_resp_data[b_spad_index]->from_dma == 0);
      }
    }

    if (cntl.d_fire != 0 && mesh_d_fire != 0 && cntl.d_garbage == 0 &&
        cntl.preload_zeros == 0 && cntl.d_unpadded_cols > 0) {
      if (cntl.d_read_from_acc != 0) {
        accum_read_resp_rdy[d_acc_index] = bit(
            accum_read_resp_data[d_acc_index]->from_dma == 0);
      } else {
        spad_read_resp_rdy[d_spad_index] = bit(
            spad_read_resp_data[d_spad_index]->from_dma == 0);
      }
    }
  }

  const bool d_resp_val = cntl.d_read_from_acc != 0
      ? accum_read_resp_val[d_acc_index] != 0
      : spad_read_resp_val[d_spad_index] != 0;
  const bool d_resp_rdy = cntl.d_read_from_acc != 0
      ? accum_read_resp_rdy[d_acc_index] != 0
      : spad_read_resp_rdy[d_spad_index] != 0;
  if (cntl_val != 0 || d_resp_val) {
    trace(ex_ctrl_mesh_in_sel_pad_view,
          "ready cntl=%u deq=%u d_fire=%u d_garbage=%u d_cols=%u src_val=%u mesh_d_fire=%u src_rdy=%u\n",
          static_cast<unsigned>(cntl_val != 0),
          static_cast<unsigned>(mesh_cntl_deq_fire != 0),
          static_cast<unsigned>(cntl.d_fire != 0),
          static_cast<unsigned>(cntl.d_garbage != 0),
          static_cast<unsigned>(cntl.d_unpadded_cols),
          static_cast<unsigned>(d_resp_val),
          static_cast<unsigned>(mesh_d_fire != 0),
          static_cast<unsigned>(d_resp_rdy));
  }
}

void ExCtrlMeshInSelPad::update() {
  const auto cntl = *cntl_bits; // deq'd from mesh cntl queue

  // which bank bus (or which mem) to look at
  const auto a_spad_index = checkedBankIndex(cntl.a_bank, kSpBanks);
  const auto b_spad_index = checkedBankIndex(cntl.b_bank, kSpBanks);
  const auto d_spad_index = checkedBankIndex(cntl.d_bank, kSpBanks);
  const auto a_acc_index  = checkedBankIndex(cntl.a_bank_acc, kAccBanks);
  const auto b_acc_index  = checkedBankIndex(cntl.b_bank_acc, kAccBanks);
  const auto d_acc_index  = checkedBankIndex(cntl.d_bank_acc, kAccBanks);
  // data on that bus
  const auto a_spad = spad_read_resp_data[a_spad_index]->data;
  const auto b_spad = spad_read_resp_data[b_spad_index]->data;
  const auto d_spad = spad_read_resp_data[d_spad_index]->data;
  const auto a_acc  = accum_read_resp_data[a_acc_index]->data;
  const auto b_acc  = accum_read_resp_data[b_acc_index]->data;
  const auto d_acc  = accum_read_resp_data[d_acc_index]->data;
  // selected, padded row payloads (*_unpadded_cols are the number of valid elements in the row, before padding)
  const auto next_mesh_a = ExCtrlMeshIn{cntl.a_garbage != 0
      ? MeshInputRow{}
      : cntl.im2colling != 0
          ? padInputRow(*im2col_data, cntl.a_unpadded_cols)
          : cntl.a_read_from_acc != 0
              ? padInputRow(a_acc,  cntl.a_unpadded_cols)
              : padInputRow(a_spad, cntl.a_unpadded_cols)};
  const auto next_mesh_b = ExCtrlMeshIn{(cntl.b_garbage != 0 || cntl.accumulate_zeros != 0)
      ? MeshInputRow{}
      : cntl.b_read_from_acc != 0
          ? padInputRow(b_acc,  cntl.b_unpadded_cols)
          : padInputRow(b_spad, cntl.b_unpadded_cols)};
  const auto next_mesh_d = ExCtrlMeshIn{(cntl.d_garbage != 0 || cntl.preload_zeros != 0)
      ? MeshInputRow{}
      : cntl.d_read_from_acc != 0
          ? padInputRow(d_acc,  cntl.d_unpadded_cols)
          : padInputRow(d_spad, cntl.d_unpadded_cols)};

  // validity of data on the bus (or in memory) for this row-beat
  const bool dataA_valid = cntl.a_garbage != 0 || cntl.a_unpadded_cols == 0 || (cntl.im2colling       != 0 ? im2col_val != 0 : cntl.a_read_from_acc != 0 ? accum_read_resp_val[a_acc_index] != 0 : spad_read_resp_val[a_spad_index] != 0);
  const bool dataB_valid = cntl.b_garbage != 0 || cntl.b_unpadded_cols == 0 || (cntl.accumulate_zeros != 0 ? false           : cntl.b_read_from_acc != 0 ? accum_read_resp_val[b_acc_index] != 0 : spad_read_resp_val[b_spad_index] != 0);
  const bool dataD_valid = cntl.d_garbage != 0 || cntl.d_unpadded_cols == 0 || (cntl.preload_zeros    != 0 ? false           : cntl.d_read_from_acc != 0 ? accum_read_resp_val[d_acc_index] != 0 : spad_read_resp_val[d_spad_index] != 0);

  // Do not send the same operand again while the control packet waits.
  const auto accepted = static_cast<unsigned>(*accepted_Q_);
  const auto next_mesh_a_val = bit(cntl_val != 0 && cntl.a_fire != 0 && dataA_valid && (accepted & 1u) == 0);
  const auto next_mesh_b_val = bit(cntl_val != 0 && cntl.b_fire != 0 && dataB_valid && (accepted & 2u) == 0);
  const auto next_mesh_d_val = bit(cntl_val != 0 && cntl.d_fire != 0 && dataD_valid && (accepted & 4u) == 0);

  mesh_a = next_mesh_a;
  mesh_b = next_mesh_b;
  mesh_d = next_mesh_d;
  mesh_a_val = next_mesh_a_val;
  mesh_b_val = next_mesh_b_val;
  mesh_d_val = next_mesh_d_val;
  mesh_a_fire = bit(next_mesh_a_val == 1 && mesh_a_rdy == 1);
  mesh_b_fire = bit(next_mesh_b_val == 1 && mesh_b_rdy == 1);
  mesh_d_fire = bit(next_mesh_d_val == 1 && mesh_d_rdy == 1);

  const bool d_resp_valid = cntl.d_read_from_acc != 0
      ? accum_read_resp_val[d_acc_index] != 0
      : spad_read_resp_val[d_spad_index] != 0;
  if (cntl_val != 0 || d_resp_valid) {
    trace(ex_ctrl_mesh_in_sel_pad_view,
          "input cntl=%u d_fire=%u d_garbage=%u d_cols=%u src_val=%u data_valid=%u mesh_d{v=%u r=%u f=%u}\n",
          static_cast<unsigned>(cntl_val != 0),
          static_cast<unsigned>(cntl.d_fire != 0),
          static_cast<unsigned>(cntl.d_garbage != 0),
          static_cast<unsigned>(cntl.d_unpadded_cols),
          static_cast<unsigned>(d_resp_valid),
          static_cast<unsigned>(dataD_valid),
          static_cast<unsigned>(mesh_d_val != 0),
          static_cast<unsigned>(mesh_d_rdy != 0),
          static_cast<unsigned>(mesh_d_fire != 0));
  }

}

void ExCtrlMeshInSelPad::updateAccepted() {
  unsigned accepted = static_cast<unsigned>(*accepted_Q_);
  if (mesh_cntl_deq_fire == 1) accepted = 0;
  else {
    if (mesh_a_fire == 1) accepted |= 1u;
    if (mesh_b_fire == 1) accepted |= 2u;
    if (mesh_d_fire == 1) accepted |= 4u;
  }
  if (accepted != *accepted_Q_) accepted_D_ = u3(accepted);
}

void ExCtrlMeshInSelPad::reset() {
  accepted_D_.reset(0);
}

} // namespace smesh
