// **********************************************************************
// smesh/include/common/SmeshConfig.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jun 24 2026
/*
Central hardware configuration constants for the current smesh model.

This intentionally starts with the settings the simulator uses today, plus the
small reservation-station capacities planned for M4v0. Keep larger settings out 
until there is code which consumes them.
*/
#pragma once

#include <cstddef>

namespace smesh {

#ifndef SMESH_DIM
#define SMESH_DIM 4
#endif

#ifndef SMESH_MEM_BEAT_BYTES
#define SMESH_MEM_BEAT_BYTES 8 // memory beat bytes (bytes to transfer / mem req); this is configurable
#endif

#ifndef SMESH_FIRST_LAYER_OPTIMIZATIONS
#define SMESH_FIRST_LAYER_OPTIMIZATIONS 0
#endif

#ifndef SMESH_MX
#define SMESH_MX 0
#endif

struct SmeshConfig {
  std::size_t dim = SMESH_DIM;

  std::size_t sp_banks        =  4;
  std::size_t sp_bank_rows    =  8;   // four banks provide 32 SPAD rows in total
  std::size_t spad_read_delay =  4;   // cycles from an accepted SPAD read to its response
  bool sp_singleported        = true; // same-bank writes take priority over reads

  std::size_t acc_banks       =  2;
  std::size_t acc_bank_rows   =  8;
  bool acc_singleported       = true; // same-bank writes take priority over reads
  std::size_t acc_scale_lanes =  8;   // first four normalize; remaining lanes scale ordinary rows
  int acc_scale_latency       =  4;   // clocked pipe stages after each lane's arbOut register

  std::size_t load_states   =  3;
  bool has_first_layer_optimizations = SMESH_FIRST_LAYER_OPTIMIZATIONS != 0;
  std::size_t max_in_flight_mem_reqs = 16; // default up to 16 in-flight mem reqs for load

  std::size_t elem_bits      =  8;
  std::size_t acc_bits       = 32;
  std::size_t mem_beat_bytes = SMESH_MEM_BEAT_BYTES; // meaningful bytes in each DMA memory beat
  std::size_t dma_max_bytes  = 64; // max size that DMA can request of mem, not memory beat width (which is mem_beat_bytes)

  bool has_max_pool = true; // StoreController includes max-pooling geometry
  bool has_training_convs = true; // LoopConv rotation, dilation, and transpose options
  bool has_dw_convs = true; // LoopConv depthwise-convolution option
  std::size_t store_cmd_tracker_entries = 2; // concurrent StoreController commands

  std::size_t rs_load_entries    = 8;  // Original default
  std::size_t rs_execute_entries = 16; // Original default
  std::size_t rs_store_entries   = 4;  // Original default
  std::size_t ex_queue_length    = 8; // ExCtrl cmd q len
  std::size_t max_simultaneous_matmuls = 5; // set counter size in Mesher logic

  bool ex_read_from_acc = true; // true: ExCtrl reads from accum when local addr says accum
  bool ex_write_to_spad = true;
  bool ex_write_to_acc  = true; // true: ExCtrl can write mesh o/p to accum
  std::size_t aligned_to = 1; // ExCtrl uses this to  size/expand write masks in writeback logic. 1=byte, 2=halfword, 4=word, 8=doubleword

  // MX routing capabilities, matching Original's mxDefault when enabled.
  // The corresponding arithmetic and storage are not implemented yet.
  bool use_mx = SMESH_MX != 0;
  bool e4m3_quad_throughput = false;
  bool has_quant_lut = SMESH_MX != 0;
  bool mx_fp6_direct = SMESH_MX != 0;
};

constexpr SmeshConfig kDefaultConfig{};

} // namespace smesh
