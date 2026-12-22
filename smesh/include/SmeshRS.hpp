// **********************************************************************
// smesh/include/SmeshRS.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jun 24 2026
/*
Reservation-station vocabulary for smesh.

This header defines the lightweight entry and classification types. The Cascade
reservation-station component will be introduced separately.
*/
#pragma once

#include "SmeshCommand.hpp"
#include "SmeshPorts.hpp"

#include <array>
#include <cstdint>

namespace smesh {

enum class SmeshQueueClass : std::uint8_t {
  Load,
  Execute,
  Store,
  System,
  Invalid,
};

// Runtime state programmed by CONFIG commands and used to calculate RS
// local-memory ranges. These strides are measured in local rows.
struct SmeshRSConfigState {
  std::array<std::uint32_t, kLoadStates> ld_block_stride{};
  // Additional pixel copies written before each load's original SPAD row.
  std::array<std::uint32_t, kLoadStates> ld_pixel_repeats{};
  std::uint32_t a_stride = 0;
  std::uint32_t c_stride = 0;
  bool a_transpose = false;
};

// RS's op* section's bit fields
struct SmeshRSOpBits {
  SmeshLocalAddr start{};    // 32b
  SmeshLocalAddr end{};      // 32b
  bool wraps_around = false; //  1b

  constexpr bool overlaps(const SmeshRSOpBits& other) const {
    // reject ranges that can't overlap
    // garbage can't overlap, spad range can't overlap acc range
    if (start.is_garbage() || other.start.is_garbage() ||
        start.is_acc_addr() != other.start.is_acc_addr()) {
      return false;
    }
    // convert to flattened addresses for comparison, ignoring metadata
    const auto this_start  = start.is_acc_addr() ? start.full_acc_addr() : start.full_sp_addr();
    const auto this_end    = end.is_acc_addr() ? end.full_acc_addr() : end.full_sp_addr();
    const auto other_start = other.start.is_acc_addr() ? other.start.full_acc_addr() : other.start.full_sp_addr();
    const auto other_end   = other.end.is_acc_addr() ? other.end.full_acc_addr() : other.end.full_sp_addr();
    
    if (!wraps_around && this_start == this_end) { // non-wrapping half-open range, e.g., [4,4) has no rows
      return false;
    } 
    if (!other.wraps_around && other_start == other_end) { // non-wrapping half-open range
      return false;
    }
    if (wraps_around && other.wraps_around) { // two non-empty wrapping ranges must overlap (they *both* cross mem boundary)
      return true;
    }
    if (wraps_around) {
      return other_start < this_end || this_start < other_end; // if this wraps, does other overlap either piece
    }
    if (other.wraps_around) {
      return this_start < other_end || other_start < this_end; // if other wraps, does this overlap either piece
    }
    return this_start < other_end && other_start < this_end; // neither wraps, [a,b) overlaps [c,d) iff a < d && c < b]
  }
};
// RS's op* sub-section
struct SmeshRSOp {
  bool valid = false;   // are op* contents valid?
  SmeshRSOpBits bits{};
};

// *** RS row contents ***
// ***********************
struct SmeshRsEntry {
  bool valid = false;      // smesh keeps the outer entry-valid bit here
  SmeshQueueClass q = SmeshQueueClass::System;
  bool is_config = false;  // is it a CONFIG cmd?

  SmeshRSOp opa{};
  bool opa_is_dst = false; //
  SmeshRSOp opb{};

  bool issued = false;
  bool complete_on_issue = false; // Load/Store CONFIG retires on issue

  SmeshCmd cmd{};
  SmeshRsTag rs_tag = 0; // smesh v0 command-completion tag
  bit from_mmul_loop = false;
  bit from_conv_loop = false;
  SmeshCmdMode mode{};

  std::uint32_t deps_ld = 0; // bit 0 represents the current load entry
  std::uint32_t deps_ex = 0; // bit 0 represents the current execute entry
  std::uint32_t deps_st = 0; // bit 0 represents the current store entry
  std::uint32_t allocated_at = 0; // allocation sequence number for debugging
  // convenience fn: all dependencies cleared for this entry?
  bool ready() const {
    return deps_ld == 0 && deps_ex == 0 && deps_st == 0;
  }
};
// decide which RS row should receive a command
inline SmeshQueueClass classifyCommand(const SmeshCmd& cmd) {
  const auto funct = static_cast<SmeshFunct>(static_cast<std::uint32_t>(cmd.funct));

  switch (funct) {
    case SmeshFunct::Mvin:
    case SmeshFunct::Mvin2:
    case SmeshFunct::Mvin3:
      return SmeshQueueClass::Load;

    case SmeshFunct::Preload:
    case SmeshFunct::ComputeFlip:
    case SmeshFunct::ComputeStay:
      return SmeshQueueClass::Execute;

    case SmeshFunct::Mvout:
    case SmeshFunct::StoreSpad:
      return SmeshQueueClass::Store;

    case SmeshFunct::Config: {
      const auto kind = static_cast<ConfigKind>(static_cast<std::uint64_t>(cmd.rs1) & 0x3u);
      switch (kind) {
        case ConfigKind::Load:
          return SmeshQueueClass::Load;
        case ConfigKind::Execute:
          return SmeshQueueClass::Execute;
        case ConfigKind::Store:
          return SmeshQueueClass::Store;
      }
      return SmeshQueueClass::Invalid;
    } // config cmd has sub-types, so classify by kind

    case SmeshFunct::Flush:
      return SmeshQueueClass::System; // system cmd bypasses RS
  }

  return SmeshQueueClass::Invalid; // cmd can't be classified
}

// RS row owner and manager
class SmeshRS : public Component {
  DECLARE_COMPONENT(SmeshRS);

public:
  SmeshRS(std::string name, COMPONENT_CTOR);

  Clock(clk);
  FifoInput(SmeshQueuedCmd, alloc_in); // RS allocation input from command front end
  Output(bit,        issue_ld_val);
  Input(bit,         issue_ld_rdy);
  Output(SmeshIssue, issue_ld_bits);
  Output(bit,        issue_ex_val);
  Input(bit,         issue_ex_rdy);
  Output(SmeshIssue, issue_ex_bits);
  Output(bit,        issue_st_val);  // store issue handshake into StCtrl's command queue
  Input(bit,         issue_st_rdy);
  Output(SmeshIssue, issue_st_bits);
  FifoInput(SmeshRsTag, completed);  // RS completion input from load/execute/store controllers
  // Counts only completions of commands generated by LoopMatmul.
  Output(u8, loop_ld_completed);
  Output(u8, loop_ex_completed);
  Output(u8, loop_st_completed);
  Output(u8, loop_st_config_issued);
  // LoopConv receives its own credits, including CONFIG retirement on issue.
  Output(u8, conv_ld_completed);
  Output(u8, conv_ex_completed);
  Output(u8, conv_st_completed);
  Output(u8, conv_ld_config_issued);
  Output(u8, conv_st_config_issued);

  // ********** RS STATUS **********

  const SmeshRSConfigState& configState() const;
  bool empty() const;
  bool busy() const;

  // ********** ALLOCATION **********

  bool canAccept(const SmeshCmd& cmd) const;
  bool allocate(const SmeshCmd& cmd); // accept new cmd into RS slot
  bool allocate(const SmeshCmd& cmd, SmeshRsTag* rs_tag_out, bit from_mmul_loop = false,
                bit from_conv_loop = false, const SmeshCmdMode& mode = {});
  void updateAlloc();

  // ********** ENTRY ACCESS **********

  const SmeshRsEntry& entry() const; // test-only convenience; not part of the modeled hardware interface.
  const SmeshRsEntry& loadEntry(std::size_t row = 0) const;
  const SmeshRsEntry& executeEntry(std::size_t row = 0) const;
  const SmeshRsEntry& storeEntry(std::size_t row = 0) const;

  // ********** ISSUE **********

  const SmeshRsEntry* issueLoad() const;
  const SmeshRsEntry* issueExecute() const;
  const SmeshRsEntry* issueStore() const;
  void updateIssueLoad();
  void updateIssueExecute();
  void updateIssueStore();
  bool markIssued(SmeshRsTag rs_tag);

  void setLoadIssuePortEnabled(bool enabled) { load_issue_port_enabled_ = enabled; }
  void setExecuteIssuePortEnabled(bool enabled) { execute_issue_port_enabled_ = enabled; }
  void setStoreIssuePortEnabled(bool enabled) { store_issue_port_enabled_ = enabled; }

  // ********** COMPLETION **********

  bool complete(SmeshRsTag rs_tag, SmeshQueueClass* completed_q_out = nullptr,
                bit* from_mmul_loop_out = nullptr, bit* from_conv_loop_out = nullptr);
  void updateComplete();
  void reset();

private:
  SmeshRSConfigState config_state_{};
  std::array<SmeshRsEntry, kDefaultConfig.rs_load_entries> entries_ld_{};
  std::array<SmeshRsEntry, kDefaultConfig.rs_execute_entries> entries_ex_{};
  std::array<SmeshRsEntry, kDefaultConfig.rs_store_entries> entries_st_{};
  SmeshRsTag next_rs_tag_ = 0;
  std::uint32_t instructions_allocated_ = 0;
  bool load_issue_port_enabled_ = false;
  bool execute_issue_port_enabled_ = false;
  bool store_issue_port_enabled_ = false;
};

} // namespace smesh
