// **********************************************************************
// smesh/include/common/SmeshPorts.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski May 10 2026
/*
A collection of ports between smesh components.
*/
#pragma once

#include <cascade/Cascade.hpp>

#include "SmeshLocalAddr.hpp"
#include "SmeshTypes.hpp"

#include <array>
#include <cstdint>

namespace smesh {

// ********** DRIVER / SHELL INTERFACE **********
// **********************************************
// interface between SmeshCommandDriver and SmeshShell
struct SmeshCmd {
  u32 funct = 0;
  u64 rs1   = 0;
  u64 rs2   = 0;
};

struct SmeshResp {
  u8 status = 0;
  u64 value = 0;
};

// ********** COMMAND QUEUE INTERFACE **********
// *********************************************
// command wrapper after command ingress, before RS allocation
using SmeshRsTag = std::uint16_t;

// Per-command MX operand formats and codebook selection; zero in baseline commands.
struct SmeshCmdMode {
  u4 act = 0;      // {lut, fmt[1:0], alt}
  u4 wgt = 0;      // {lut, fmt[1:0], alt}
  bit shared = 0;  // shared accumulator layout
  u4 slot = 0;     // weight codebook slot
  u2 act_fp6 = 0;  // {direct, alt}
  u2 wgt_fp6 = 0;  // {direct, alt}

  bool operator==(const SmeshCmdMode& other) const {
    return act == other.act && wgt == other.wgt && shared == other.shared &&
           slot == other.slot && act_fp6 == other.act_fp6 && wgt_fp6 == other.wgt_fp6;
  }
};

struct SmeshQueuedCmd {
  SmeshCmd cmd{};
  SmeshRsTag rs_tag   = 0;
  bit rs_tag_valid    = false;
  bit from_mmul_loop  = false;
  bit from_conv_loop  = false;
  SmeshCmdMode mode{};
};

// ********** RS / CONTROLLER INTERFACE **********
// ***********************************************
// interface between RS and Ld/St/Ex controllers
struct SmeshIssue {
  SmeshCmd cmd{};
  bit rs_tag_valid = true; // for completed commands, some helper commands like TransposePreloadUnroller set this false
  SmeshRsTag rs_tag = 0;
  SmeshCmdMode mode{};
};

// ********** LOAD CONTROLLER / DMA INTERFACE **********
// *****************************************************
// interface between LdCtrl and memory controller
struct DmaReadReq {
  u64            vaddr            = 0;
  SmeshLocalAddr laddr{};
  u16            cols             = 0;
  u16            repeats          = 0;
  u32            scale            = 0;
  bit            has_acc_bitwidth = false;
  bit            all_zeros        = false;
  u16            block_stride     = 0;
  u8             pixel_repeats    = 1;
  u16            cmd_id           = 0;
};
// interface between memory controller and LdCtrl (via other components)
using DmaReadData = std::array<std::uint8_t, kDim * sizeof(Acc)>; // DMA reader's data is set to max possible widht (dim*accum_width)
// temp glue helper converts uint64_t to reader's byte-array payload
inline DmaReadData packDmaReadData(std::uint64_t value) {
  DmaReadData data{};
  for (std::size_t i = 0; i < data.size() && i < sizeof(value); ++i) {
    data[i] = static_cast<std::uint8_t>((value >> (8 * i)) & 0xffu);
  }
  return data;
}
// temp glue helper takes low bytes out of reader's byte-array payload
inline std::uint64_t low64DmaReadData(const DmaReadData& data) {
  std::uint64_t value = 0;
  for (std::size_t i = 0; i < data.size() && i < sizeof(value); ++i) {
    value |= static_cast<std::uint64_t>(data[i]) << (8 * i);
  }
  return value;
}

struct DmaReadResp {
  DmaReadData    data{};
  SmeshLocalAddr laddr{};
  u32            mask             = 0; // one bit per local-memory element lane
  bit            has_acc_bitwidth = false;
  u32            scale            = 0;
  u16            repeats          = 0; // number of times this row should be repeated in local mem
  u16            len              = 0;
  u16            bytes_read       = 0;
  u8             pixel_repeats    = 1;
  u16            cmd_id           = 0;
  bit            last             = false;
};
// let LdCtrl know the last write into local mem is done
struct DmaReadCompletion {
  u16 bytes_read = 0;
  u16 cmd_id     = 0;
};

// ********** STORE CONTROLLER / DMA INTERFACE **********
// ******************************************************
// interface between StCtrl and the store-side write dispatch path
struct DmaWriteReq {
  u64 vaddr = 0;
  SmeshLocalAddr laddr{};
  u16 dest = 0;
  u8 acc_act = 0;
  u32 acc_scale = 0;
  u32 acc_igelu_qb = 0;
  u32 acc_igelu_qc = 0;
  u32 acc_iexp_qln2 = 0;
  u32 acc_iexp_qln2_inv = 0;
  u16 acc_norm_stats_id = 0;
  u16 len = 0; // number of row elements StCtrl is writing to mem (not bytes)
  u16 block = 0;
  u16 cmd_id = 0;
  u32 status = 0;
  bit pool_en = false;
  bit store_en = true;
};
// store-side response back to StCtrl when one DmaWriteReq is accepted by the store path
struct DmaWriteResp {
  u16 cmd_id = 0;
};
// Opaque routing metadata carried unchanged with a scratchpad read.
struct SpadReadTag {
  u16 bits = 0;
};

// Bank-local scratchpad read request used at a physical bank interface. The
// containing array port identifies the bank, so addr is only the row in it.
struct SpadBankReadReq {
  u32 addr = 0;
  u16 len = 0; // number of row elements being read from spad (not bytes)
  u16 cmd_id = 0;
  bit from_dma = false;
  SpadReadTag tag{};
};
// ifc from scratchpad memory to read pipes
struct SpadReadResp {
  MeshInputRow data{};
  SmeshLocalAddr laddr{};
  u32 mask = 0;
  u16 len = 0; // number of row elements being read from spad (not bytes)
  u16 cmd_id = 0;
  bit from_dma = true;
  SpadReadTag tag{};
};
// Bank-local accumulator read request used at a physical bank interface.
struct AccumBankReadReq {
  u32 addr = 0;
  u16 len = 0; // number of row elements being read from accum (not bytes)
  u8 act = 0;
  u32 scale = 0;
  u32 igelu_qb = 0;
  u32 igelu_qc = 0;
  u32 iexp_qln2 = 0;
  u32 iexp_qln2_inv = 0;
  bit full = false;
  u16 cmd_id = 0;
  bit from_dma = false;
};
// ifc from accumulator memory to read pipes to normalizer
struct AccumReadResp {
  MeshAccumRow data{};
  SmeshLocalAddr laddr{};
  u32  mask = 0;
  u16 len = 0; // number of row elements being read from accum (not bytes)
  u8  act = 0;
  u32 scale = 0;
  u32 igelu_qb = 0;
  u32 igelu_qc = 0;
  u32 iexp_qln2 = 0;
  u32 iexp_qln2_inv = 0;
  bit full = false;
  u16 cmd_id = 0;
  bit from_dma = true;
};
// command metadata entering accumulator normalization
struct AccNormCmd {
  u16 len = 0; // number of row elements being read from accum (not bytes)
  u16 stats_id = 0;
  u8 cmd = 0;
};
// joined accumulator data + normalization metadata
struct AccNormReq {
  AccumReadResp acc_read_resp{};
  AccNormCmd cmd{};
  Acc mean = 0; // Normalizer supplies the selected slot's mean on output
  Acc max = 0; // Normalizer supplies the selected slot's saved maximum on output
  u32 inv_stddev = 0; // binary32 result from the selected stats slot
  u32 inv_sum_exp = 0; // binary32 scaled inverse sum of exponentials
};
// accumulator data entering the accumulator scale stage
struct AccScaleReq {
  AccNormReq norm{};
};
// accumulator data after the accumulator scale stage
struct AccScaleResp {
  MeshAccumRow full_data{};
  MeshInputRow data{};
  u16 acc_bank_id = 0;
  bit from_dma = true;
};

// accumulator read response visible to ExCtrl after accumulator scaling
struct ExCtrlAccumReadResp {
  MeshInputRow data{};
  u16 acc_bank_id = 0;
  bit from_dma = false;
};
// maximum-width store data payload; len_bytes says how many bytes are meaningful
using StWriterData = std::array<std::uint8_t, kDim * sizeof(Acc)>;
// final store request after StIssueCtrl has paired metadata and data
struct StWriterReq {
  DmaWriteReq issue{};
  StWriterData data{};
  u16 len_bytes = 0; // number of bytes being written to mem (not row elements)
  bit data_is_all_zeros = false;
  bit data_is_full_width = false;
};

// ********** EXECUTE CONTROLLER / MESH INTERFACE **********
// *********************************************************
// components of a mesh request: control internal PE settings
struct ExCtrlMeshPeControl {
  u8  dataflow  = 0;
  bit propagate = 0;
  u8  shift     = 0;
};
// components of a mesh request: RS tag and address for the matmul
struct ExCtrlMeshTag {
  bit            rs_tag_valid = 0; // whether the rs_tag is valid
  SmeshRsTag     rs_tag       = 0; // RS tag for the matmul
  SmeshLocalAddr addr{};           // local address for matmul result destination (incl. memory selection and metadata)
  std::uint32_t  rows         = 0; // number of valid o/p rows in result matrix
  std::uint32_t  cols         = 0; // number of valid o/p cols in ea. o/p row
};
// mesh request: low-level action command from ExCtrl to the mesh; one per matmul
struct ExCtrlMeshReq {
  ExCtrlMeshPeControl pe_control{};     // internal PE control settings
  bit                 a_transpose  = 0;
  bit                 bd_transpose = 0;
  std::uint32_t       total_rows   = 0; // number of row-beats of execution per command
  ExCtrlMeshTag       tag{};            // RS tag and address for the matmul
  u8                  flush        = 0; // flush row count/control value, up to DIM
};
// mesh input row payload from ExCtrl into Mesher
struct ExCtrlMeshIn {
  MeshInputRow data{};
};

struct MesherResp {
  MeshAccumRow  data{};
  std::uint32_t total_rows = 0;
  ExCtrlMeshTag tag{};
  bit           last       = 0;
};

// Bank-local scratchpad write produced by ExecuteController writeback. The
// containing array port identifies the bank, so addr is only the row in it.
struct SpadBankWriteReq {
  u32          addr = 0;
  MeshInputRow data{};
  u32          mask = 0; // one bit per output alignment unit
};

// Bank-local accumulator write produced by ExecuteController writeback.
struct AccumBankWriteReq {
  u32          addr = 0;
  MeshAccumRow data{};
  bit          acc  = 0;
  u32          mask = 0; // one bit per output alignment unit, not per Acc lane
};

// TODO: migrate the local-memory write arbiters and Spad/Accum bank write
// ports to these bank-local payloads. Adapt load-return and future zero-write
// sources at or before the arbiters, and keep DmaReadResp confined to the DMA
// reader/load-return pipeline. The store path uses the banked read interface.

using MesherTag = ExCtrlMeshTag;

} // namespace smesh
