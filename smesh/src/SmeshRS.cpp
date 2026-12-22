// **********************************************************************
// smesh/src/SmeshRS.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Jun 24 2026
/*
Reservation station for smesh.
input port: alloc_in: SmeshCmd, RS allocation input

updateAlloc() receives input and (with help) allocates it into RS.
*/

#include "SmeshRS.hpp"

#include <limits>
#include <stdexcept>

namespace smesh {
namespace {

// ********** OPERAND RANGE HELPERS **********

std::uint32_t localAddrRaw(std::uint64_t packed) {
  return static_cast<std::uint32_t>(packed & kLocalAddrMask);
}
// set op* fields based on local_addr and rows_touched for any command
SmeshRSOp makeRSOp(std::uint64_t packed, std::uint32_t rows_touched) {
  const auto start = makeLocalAddr(localAddrRaw(packed));  // extract local_addr from packed rs1/rs2

  SmeshRSOp op{};
  op.valid = true;
  op.bits.start = start;
  const auto end = add_with_overflow(start, rows_touched);
  op.bits.end = end.addr;
  op.bits.wraps_around = end.overflow;
  return op;
}

// compute bounding-range of rows touched by LOAD
std::uint32_t loadRowsTouched(MatrixShape shape, std::uint32_t block_stride) {
  if (shape.rows == 0 || shape.cols == 0) {
    return 0;
  }

  const std::uint64_t chunks = ((shape.cols - 1) / kDim) + 1; // ceil(num_cols / DIM)
  const std::uint64_t extent = (chunks - 1) * block_stride + static_cast<std::uint64_t>(shape.rows); // (chunks - 1) * block_stride + num_rows
  if (extent > std::numeric_limits<std::uint32_t>::max()) {
    throw std::overflow_error("LOAD local-memory range is too large");
  }
  return static_cast<std::uint32_t>(extent);
}
// compute bounding-range of rows touched by STORE and STORE_SPAD
std::uint32_t storeRowsTouched(MatrixShape shape) {
  if (shape.rows == 0 || shape.cols == 0) {
    return 0;
  }

  const std::uint64_t chunks = ((shape.cols - 1) / kDim) + 1; // ceil(num_cols / DIM)
  const std::uint64_t extent = (chunks - 1) * kDim + static_cast<std::uint64_t>(shape.rows); // (chunks - 1) * DIM + num_rows
  if (extent > std::numeric_limits<std::uint32_t>::max()) {
    throw std::overflow_error("STORE local-memory range is too large");
  }
  return static_cast<std::uint32_t>(extent);
}
// Current generated STORE_SPAD commands use one tile column and a
// destination stride of one, so their destination extent is num_rows
std::uint32_t storeSpadDstRowsTouched(MatrixShape shape) {
  return static_cast<std::uint32_t>(shape.rows);
}
// PRELOAD's B/D src occupies consecutive local rows
std::uint32_t preloadSrcRowsTouched(MatrixShape shape) {
  return static_cast<std::uint32_t>(shape.rows);
}
// PRELOAD's C dst uses configured execute C stride (set c_stride = 1 for consec row packing in C)
std::uint32_t preloadDstRowsTouched(MatrixShape shape, std::uint32_t c_stride) {
  const std::uint64_t extent = static_cast<std::uint64_t>(shape.rows) * c_stride;
  if (extent > std::numeric_limits<std::uint32_t>::max()) {
    throw std::overflow_error("PRELOAD destination range is too large");
  }
  return static_cast<std::uint32_t>(extent);
}
// COMPUTE's A src uses rows, or columns when A is transposed, and a_stride
std::uint32_t computeASrcRowsTouched(MatrixShape shape, std::uint32_t a_stride, bool a_transpose) {
  const auto stepped_rows = a_transpose ? shape.cols : shape.rows;
  const std::uint64_t extent = static_cast<std::uint64_t>(stepped_rows) * a_stride;
  if (extent > std::numeric_limits<std::uint32_t>::max()) {
    throw std::overflow_error("COMPUTE A source range is too large");
  }
  return static_cast<std::uint32_t>(extent);
}
// COMPUTE's B/D src occupies consecutive local rows
std::uint32_t computeBDSrcRowsTouched(MatrixShape shape) {
  return static_cast<std::uint32_t>(shape.rows);
}

// ********** CONFIGURATION HELPERS **********

// find which LOAD it is, 1, 2, or 3
std::size_t loadStateId(SmeshFunct funct) {
  if (funct == SmeshFunct::Mvin2) {
    return 1;
  }
  if (funct == SmeshFunct::Mvin3) {
    return 2;
  }
  return 0;
}
// watches for CONFIG commands and updates the RS's config_state_ accordingly
void updateConfigState(const SmeshCmd& cmd, SmeshRSConfigState& state) {
  const auto funct = static_cast<SmeshFunct>(static_cast<std::uint32_t>(cmd.funct));
  if (funct != SmeshFunct::Config) {
    return;
  }

  const auto rs1 = static_cast<std::uint64_t>(cmd.rs1);
  const auto kind = static_cast<ConfigKind>(rs1 & 0x3u);
  if (kind == ConfigKind::Execute) {
    state.a_stride = unpackConfigExAStride(rs1);
    state.c_stride =
        unpackConfigExCStride(static_cast<std::uint64_t>(cmd.rs2));
    state.a_transpose = unpackConfigExATranspose(rs1);
    return;
  }
  if (kind != ConfigKind::Load) {
    return;
  }

  const auto state_id = unpackConfigStateId(rs1);
  if (state_id < state.ld_block_stride.size()) {
    state.ld_block_stride.at(state_id) = unpackConfigLoadBlockStride(rs1);
    const auto copies = static_cast<std::uint32_t>((rs1 >> 8) & 0xffu);
    state.ld_pixel_repeats.at(state_id) = copies > 0 ? copies - 1 : 0;
  }
}

// ********** OPERAND POPULATION **********

// fill RS entry's op* sections on allocate (a dispatcher)
// *******************************************************
void fillOperands(SmeshRsEntry& entry, const SmeshRSConfigState& config_state) {
  const auto funct = static_cast<SmeshFunct>(static_cast<std::uint32_t>(entry.cmd.funct));

  entry.opa = {};
  entry.opb = {};
  entry.opa_is_dst = false;
  // map command arguments to appropriate RS op* sections
  switch (funct) {
    case SmeshFunct::Mvin:
    case SmeshFunct::Mvin2:
    case SmeshFunct::Mvin3: {
      const auto packed = static_cast<std::uint64_t>(entry.cmd.rs2); // read shape & local_addr from rs2
      const auto state_id = loadStateId(funct);  // is it LOAD,LOAD2, or LOAD3?
      auto rows_touched = loadRowsTouched(unpackLocal(packed).shape, config_state.ld_block_stride.at(state_id)); // strip extent
      auto destination = makeLocalAddr(static_cast<std::uint32_t>(packed));
      if (kDefaultConfig.has_first_layer_optimizations &&
          !destination.is_acc_addr() && rows_touched > 0) {
        const auto address = destination.full_sp_addr();
        const auto floor = address < kSpRows / 2 ? 0u : static_cast<std::uint32_t>(kSpRows / 2);
        const auto extension = std::min(config_state.ld_pixel_repeats.at(state_id), address - floor);
        destination.raw = (destination.raw & ~kLocalAddrDataMask) | (address - extension);
        // Protect both the preceding copies and the original final row.
        // Moving the start alone would lose rows at the end of this range.
        rows_touched += extension;
      }
      entry.opa = makeRSOp(destination.raw, rows_touched);
      entry.opa_is_dst = true;
      break;
    }

    case SmeshFunct::Preload: {
      const auto source = static_cast<std::uint64_t>(entry.cmd.rs1);
      const auto destination = static_cast<std::uint64_t>(entry.cmd.rs2);
      entry.opa = makeRSOp(destination,preloadDstRowsTouched(unpackLocal(destination).shape, config_state.c_stride));
      entry.opb = makeRSOp(source, preloadSrcRowsTouched(unpackLocal(source).shape));
      entry.opa_is_dst = true;
      break;
    }

    case SmeshFunct::ComputeFlip:
    case SmeshFunct::ComputeStay: {
      const auto a_source = static_cast<std::uint64_t>(entry.cmd.rs1);
      const auto bd_source = static_cast<std::uint64_t>(entry.cmd.rs2);
      entry.opa = makeRSOp(
          a_source,
          computeASrcRowsTouched(unpackLocal(a_source).shape,
                                 config_state.a_stride,
                                 config_state.a_transpose));
      entry.opb = makeRSOp(
          bd_source,
          computeBDSrcRowsTouched(unpackLocal(bd_source).shape));
      entry.opa_is_dst = false;
      break;
    }

    case SmeshFunct::Mvout: {
      const auto packed = static_cast<std::uint64_t>(entry.cmd.rs2);
      const auto rows_touched = storeRowsTouched(unpackLocal(packed).shape);
      entry.opa = makeRSOp(packed, rows_touched);
      entry.opa_is_dst = false;
      break;
    }
    // for now keep STORE_SPAD dst stride of 1, so its destination extent is num_rows
    case SmeshFunct::StoreSpad: {
      const auto destination = static_cast<std::uint64_t>(entry.cmd.rs1); // packed dst addr (spad) and dst stride
      const auto source = static_cast<std::uint64_t>(entry.cmd.rs2);      // packed srd addr (spad or accum) and src shape
      const auto shape = unpackLocal(source).shape;                       // unpack src rows and cols from rs2
      entry.opa = makeRSOp(destination, storeSpadDstRowsTouched(shape)); // make opa
      entry.opb = makeRSOp(source, storeRowsTouched(shape));                     // make opb
      entry.opa_is_dst = true;
      break;
    }

    case SmeshFunct::Config:
    case SmeshFunct::Flush:
      break;
  }
}

// ********** DEPENDENCY HELPERS **********

// wrapper around overlaps() that checks for valid ops first
bool opOverlaps(const SmeshRSOp& lhs, const SmeshRSOp& rhs) {
  return lhs.valid && rhs.valid && lhs.bits.overlaps(rhs.bits);
}

// Return true when the new entry has a RAW, WAR, or WAW hazard with an older
// entry. opa is the destination when opa_is_dst is set; opb is always a source.
bool dependsOn(const SmeshRsEntry& new_entry, const SmeshRsEntry& older_entry) {
  if (!older_entry.valid) {
    return false;
  }

  // Same-queue commands remain ordered without checking operand ranges.
  if (new_entry.q == older_entry.q) {
    return new_entry.q == SmeshQueueClass::Store || !older_entry.issued;
  }
  if (new_entry.is_config) {
    return false;
  }

  // New write after an older read or write: WAR or WAW.
  if (new_entry.opa_is_dst) {
    if (opOverlaps(new_entry.opa, older_entry.opa) || opOverlaps(new_entry.opa, older_entry.opb)) {
      return true;
    }
  // New opa read after an older write: RAW.
  } else if (older_entry.opa_is_dst && opOverlaps(new_entry.opa, older_entry.opa)) {
    return true;
  }
  // New opb read after an older write: RAW.
  return older_entry.opa_is_dst && opOverlaps(new_entry.opb, older_entry.opa);
}
// Compute the dependency masks for a new entry based on all older entries in the RS
void fillDependencies(SmeshRsEntry& entry, const std::array<SmeshRsEntry, kDefaultConfig.rs_load_entries>& older_ld, const std::array<SmeshRsEntry, kDefaultConfig.rs_execute_entries>& older_ex, const std::array<SmeshRsEntry, kDefaultConfig.rs_store_entries>& older_st) {
  // clear all dependency masks
  entry.deps_ld = 0;
  entry.deps_ex = 0;
  entry.deps_st = 0;
  // check each older entry for a dependency and set the appropriate bit in the mask
  // dependency bit i corresponds to RS rows i
  for (std::size_t i = 0; i < older_ld.size(); ++i) {
    if (dependsOn(entry, older_ld[i])) { entry.deps_ld |= std::uint32_t{1} << i; }
  }
  for (std::size_t i = 0; i < older_ex.size(); ++i) {
    if (dependsOn(entry, older_ex[i])) { entry.deps_ex |= std::uint32_t{1} << i; }
  }
  for (std::size_t i = 0; i < older_st.size(); ++i) {
    if (dependsOn(entry, older_st[i])) { entry.deps_st |= std::uint32_t{1} << i; }
  }
}

} // namespace

SmeshRS::SmeshRS(std::string /*name*/, IMPL_CTOR) {
  UPDATE(updateAlloc).reads(alloc_in);
  UPDATE(updateIssueLoad).reads(issue_ld_rdy).writes(issue_ld_val, issue_ld_bits, conv_ld_config_issued);
  UPDATE(updateIssueExecute).reads(issue_ex_rdy).writes(issue_ex_val, issue_ex_bits);
  UPDATE(updateIssueStore).reads(issue_st_rdy)
      .writes(issue_st_val, issue_st_bits, loop_st_config_issued, conv_st_config_issued);
  UPDATE(updateComplete).reads(completed)
      .writes(loop_ld_completed, loop_ex_completed, loop_st_completed)
      .writes(conv_ld_completed, conv_ex_completed, conv_st_completed);
}

// ********** RS STATUS **********

const SmeshRSConfigState& SmeshRS::configState() const {
  return config_state_;
}
// check if every row in all RS entries is empty (invalid)
bool SmeshRS::empty() const {
  for (const auto& entry : entries_ld_) {
    if (entry.valid) {
      return false;
    }
  }
  for (const auto& entry : entries_ex_) {
    if (entry.valid) {
      return false;
    }
  }
  for (const auto& entry : entries_st_) {
    if (entry.valid) {
      return false;
    }
  }
  return true;
}

bool SmeshRS::busy() const {
  return !empty();
}

// ********** ALLOCATION **********

// TODO: Share free-row selection with allocate() instead of searching twice.
// How does HW do it?
bool SmeshRS::canAccept(const SmeshCmd& cmd) const { // does a free row exist?
  switch (classifyCommand(cmd)) {
    case SmeshQueueClass::Load:
      for (const auto& entry : entries_ld_) {
        if (!entry.valid) {
          return true;
        }
      }
      return false;
    case SmeshQueueClass::Execute:
      for (const auto& entry : entries_ex_) {
        if (!entry.valid) {
          return true;
        }
      }
      return false;
    case SmeshQueueClass::Store:
      for (const auto& entry : entries_st_) {
        if (!entry.valid) {
          return true;
        }
      }
      return false;
    case SmeshQueueClass::System:
    case SmeshQueueClass::Invalid:
      return false;
  }
  return false;
}

bool SmeshRS::allocate(const SmeshCmd& cmd) { // convenience wrapper for allocate() that ignores rs_tag_out
  return allocate(cmd, nullptr);
}
// places new command into appropriate RS entry and fills its operands and dependencies
bool SmeshRS::allocate(const SmeshCmd& cmd, SmeshRsTag* rs_tag_out, bit from_mmul_loop,
                       bit from_conv_loop, const SmeshCmdMode& mode) {
  if (!canAccept(cmd)) {
    return false;
  }

  SmeshRsEntry* slot = nullptr; // pointer to RS entry where new command will be placed
  const auto queue = classifyCommand(cmd);
  switch (queue) {
    case SmeshQueueClass::Load:
      for (auto& entry : entries_ld_) {
        if (!entry.valid) {
          slot = &entry;
          break;
        }
      }
      break;
    case SmeshQueueClass::Execute:
      for (auto& entry : entries_ex_) {
        if (!entry.valid) {
          slot = &entry;
          break;
        }
      }
      break;
    case SmeshQueueClass::Store:
      for (auto& entry : entries_st_) {
        if (!entry.valid) {
          slot = &entry;
          break;
        }
      }
      break;
    case SmeshQueueClass::System:
    case SmeshQueueClass::Invalid:
      return false;
  }
  if (slot == nullptr) {
    return false;
  }

  SmeshRsEntry new_entry{};
  new_entry.valid             = true;
  new_entry.q                 = queue;
  new_entry.is_config         = static_cast<SmeshFunct>(static_cast<std::uint32_t>(cmd.funct)) == SmeshFunct::Config;
  new_entry.issued            = false;
  new_entry.complete_on_issue = new_entry.is_config && queue != SmeshQueueClass::Execute; // true if config ld or st
  new_entry.cmd               = cmd;
  new_entry.rs_tag            = next_rs_tag_++;
  new_entry.from_mmul_loop    = from_mmul_loop;
  new_entry.from_conv_loop    = from_conv_loop;
  new_entry.mode              = mode;
  new_entry.allocated_at      = instructions_allocated_++;

  fillOperands(new_entry, config_state_);
  fillDependencies(new_entry, entries_ld_, entries_ex_, entries_st_);

  *slot = new_entry;
  updateConfigState(cmd, config_state_);

  if (rs_tag_out != nullptr) {
    *rs_tag_out = new_entry.rs_tag;
  }
  return true;
}
// consumes commands and allocates rows when capacity permits
void SmeshRS::updateAlloc() {
  if (alloc_in.empty()) {
    return;
  }

  const auto queued = alloc_in.peek();
  if (!canAccept(queued.cmd)) {
    return;
  }

  alloc_in.pop();
  allocate(queued.cmd, nullptr, queued.from_mmul_loop, queued.from_conv_loop, queued.mode);
}

// ********** ENTRY ACCESS **********

// Test-only convenience; not part of the modeled hardware interface.
// which entry is currently occupied
const SmeshRsEntry& SmeshRS::entry() const {
  const SmeshRsEntry* oldest = nullptr;
  for (const auto& entry : entries_ld_) {
    if (entry.valid && (oldest == nullptr || entry.allocated_at < oldest->allocated_at)) {
      oldest = &entry;
    }
  }
  for (const auto& entry : entries_ex_) {
    if (entry.valid && (oldest == nullptr || entry.allocated_at < oldest->allocated_at)) {
      oldest = &entry;
    }
  }
  for (const auto& entry : entries_st_) {
    if (entry.valid && (oldest == nullptr || entry.allocated_at < oldest->allocated_at)) {
      oldest = &entry;
    }
  }
  if (oldest == nullptr) {
    throw std::logic_error("SmeshRS::entry() called while RS is empty");
  }
  return *oldest;
}

// read LOAD RS row
const SmeshRsEntry& SmeshRS::loadEntry(std::size_t row) const {
  return entries_ld_.at(row);
}
// read EXECUTE RS row
const SmeshRsEntry& SmeshRS::executeEntry(std::size_t row) const {
  return entries_ex_.at(row);
}
// read STORE RS row
const SmeshRsEntry& SmeshRS::storeEntry(std::size_t row) const {
  return entries_st_.at(row);
}

// ********** ISSUE **********
// issueLoad/Execute/Store selects ready command and returns pointer to it
// issue LOAD entry to LOAD issue port (search for oldest valid entry)
const SmeshRsEntry* SmeshRS::issueLoad() const {
  const SmeshRsEntry* oldest = nullptr;
  for (const auto& entry : entries_ld_) {
    // if row is valid, not issued, and ready (no dependencies), and is older than the current oldest, update oldest
    if (entry.valid && !entry.issued && entry.ready() &&
        (oldest == nullptr || entry.allocated_at < oldest->allocated_at)) {
      oldest = &entry;
    }
  }
  return oldest;
}
// issue EXECUTE entry to EXECUTE issue port (search for oldest valid entry)
const SmeshRsEntry* SmeshRS::issueExecute() const {
  const SmeshRsEntry* oldest = nullptr;
  for (const auto& entry : entries_ex_) {
    if (entry.valid && !entry.issued && entry.ready() &&
        (oldest == nullptr || entry.allocated_at < oldest->allocated_at)) {
      oldest = &entry;
    }
  }
  return oldest;
}
// issue STORE entry to STORE issue port (search for oldest valid entry)
const SmeshRsEntry* SmeshRS::issueStore() const {
  const SmeshRsEntry* oldest = nullptr;
  for (const auto& entry : entries_st_) {
    if (entry.valid && !entry.issued && entry.ready() &&
        (oldest == nullptr || entry.allocated_at < oldest->allocated_at)) {
      oldest = &entry;
    }
  }
  return oldest;
}

// runs each cycle ("update"): send oldest ready load command to LdCtrl and mark its RS entry issued
void SmeshRS::updateIssueLoad() {
  conv_ld_config_issued = 0;
  const auto* entry = load_issue_port_enabled_ ? issueLoad() : nullptr;
  issue_ld_val = bit(entry != nullptr);
  issue_ld_bits = SmeshIssue{};
  if (entry == nullptr) {
    return;
  }

  SmeshIssue issue{};
  issue.cmd = entry->cmd;       // pack in cmd
  issue.rs_tag_valid = true;
  issue.rs_tag = entry->rs_tag; // pack in rs_tag
  issue.mode = entry->mode;
  issue_ld_bits = issue;
  if (issue_ld_rdy == 1) {
    if (entry->complete_on_issue) {
      conv_ld_config_issued = entry->from_conv_loop;
      if (entry->from_conv_loop == 1)
        trace("rs: convolution load CONFIG issued tag=%u\n", unsigned(entry->rs_tag));
      assert_always(complete(entry->rs_tag), "SmeshRS could not retire issued Load CONFIG");
    } else {
      markIssued(entry->rs_tag);
    }
  }
}

// runs each cycle ("update"): send oldest ready execute command to ExCtrl and mark its RS entry issued
void SmeshRS::updateIssueExecute() {
  const auto* entry = execute_issue_port_enabled_ ? issueExecute() : nullptr;
  issue_ex_val = bit(entry != nullptr);
  issue_ex_bits = SmeshIssue{};
  if (entry == nullptr) {
    return;
  }

  SmeshIssue issue{};
  issue.cmd = entry->cmd;
  issue.rs_tag_valid = true;
  issue.rs_tag = entry->rs_tag;
  issue.mode = entry->mode;
  issue_ex_bits = issue;
  if (issue_ex_rdy == 1) {
    markIssued(entry->rs_tag);
  }
}

// Present the oldest ready Store command; retire CONFIG or mark STORE issued on acceptance.
void SmeshRS::updateIssueStore() {
  loop_st_config_issued = 0;
  conv_st_config_issued = 0;
  const auto* entry = store_issue_port_enabled_ ? issueStore() : nullptr;
  issue_st_val = bit(entry != nullptr);
  issue_st_bits = SmeshIssue{};
  if (entry == nullptr) {
    return;
  }

  SmeshIssue issue{};
  issue.cmd = entry->cmd;
  issue.rs_tag_valid = true;
  issue.rs_tag = entry->rs_tag;
  issue.mode = entry->mode;
  issue_st_bits = issue;
  if (issue_st_rdy == 1) {
    if (entry->complete_on_issue) {
      loop_st_config_issued = entry->from_mmul_loop;
      conv_st_config_issued = entry->from_conv_loop;
      if (entry->from_conv_loop == 1)
        trace("rs: convolution store CONFIG issued tag=%u\n", unsigned(entry->rs_tag));
      assert_always(complete(entry->rs_tag), "SmeshRS could not retire issued Store CONFIG");
    } else {
      markIssued(entry->rs_tag);
    }
  }
}

// Mark a normal issued cmd as waiting for its completion.
// (i.e., issued cmds are not immediately removed from RS, they are marked as issued)
// You also clear dependencies that are satisfied by issue, those are same-queue
// ld and ex dependencies.  Once earlier ld is accepted later ld in ld queue are ready to issue,
// and once earlier ex is accepted later ex in ex queue are ready to issue.
// Dependencies inovolving other queue have to wait for completion, so they are not cleared here.
bool SmeshRS::markIssued(SmeshRsTag rs_tag) {
  for (std::size_t i = 0; i < entries_ld_.size(); ++i) { // for ea ld entry...
    auto& entry = entries_ld_[i];
    if (entry.valid && entry.rs_tag == rs_tag) {         // if it's occupied & mathches issued tag
      entry.issued = true;                               // mark it issued
      const auto bit = ~(std::uint32_t{1} << i);         // all 1's bit mask w/ 0 at i-th position
      for (auto& dependent : entries_ld_) dependent.deps_ld &= bit; // clear bit i from every entry's deps_ld
      return true;
    }
  }
  for (std::size_t i = 0; i < entries_ex_.size(); ++i) { // for ea ex entry...
    auto& entry = entries_ex_[i];
    if (entry.valid && entry.rs_tag == rs_tag) {
      entry.issued = true;                               // mark issued as issued
      const auto bit = ~(std::uint32_t{1} << i);
      for (auto& dependent : entries_ex_) dependent.deps_ex &= bit; // remove dependency in ex queue
      return true;
    }
  }
  for (auto& entry : entries_st_) {                     // for ea st entry...
    if (entry.valid && entry.rs_tag == rs_tag) {
      entry.issued = true;                              // mark issued as issued
      return true;
    }
  }

  return false;
}

// ********** COMPLETION **********

void SmeshRS::updateComplete() {
  loop_ld_completed = 0;
  loop_ex_completed = 0;
  loop_st_completed = 0;
  conv_ld_completed = 0;
  conv_ex_completed = 0;
  conv_st_completed = 0;
  if (completed.empty()) {
    return;
  }

  const auto rs_tag = completed.pop();
  SmeshQueueClass completed_q = SmeshQueueClass::Invalid;
  bit from_mmul_loop = false;
  bit from_conv_loop = false;
  assert_always(complete(rs_tag, &completed_q, &from_mmul_loop, &from_conv_loop),
                "SmeshRS received completion for an unknown RS tag");
  if (from_mmul_loop == 1) {
    loop_ld_completed = bit(completed_q == SmeshQueueClass::Load);
    loop_ex_completed = bit(completed_q == SmeshQueueClass::Execute);
    loop_st_completed = bit(completed_q == SmeshQueueClass::Store);
  }
  if (from_conv_loop == 1) {
    trace("rs: convolution completed tag=%u queue=%u\n", unsigned(rs_tag), unsigned(completed_q));
    conv_ld_completed = bit(completed_q == SmeshQueueClass::Load);
    conv_ex_completed = bit(completed_q == SmeshQueueClass::Execute);
    conv_st_completed = bit(completed_q == SmeshQueueClass::Store);
  }
}

// mark RS entry as completed (based on rs_tag) and free it, clearing dependencies in other entries
bool SmeshRS::complete(SmeshRsTag rs_tag, SmeshQueueClass* completed_q_out,
                       bit* from_mmul_loop_out, bit* from_conv_loop_out) {
  SmeshRsEntry* completed_entry = nullptr;
  std::size_t completed_row = 0;

  // search all all the LD entries
  for (std::size_t i = 0; i < entries_ld_.size(); ++i) {
    if (entries_ld_[i].valid && entries_ld_[i].rs_tag == rs_tag) {
      completed_entry = &entries_ld_[i];
      completed_row = i;
      break;
    }
  }
  // if not found in LD, search all the EX entries
  if (completed_entry == nullptr) {
    for (std::size_t i = 0; i < entries_ex_.size(); ++i) {
      if (entries_ex_[i].valid && entries_ex_[i].rs_tag == rs_tag) {
        completed_entry = &entries_ex_[i];
        completed_row = i;
        break;
      }
    }
  }
  // if not found in EX, search all the ST entries
  if (completed_entry == nullptr) {
    for (std::size_t i = 0; i < entries_st_.size(); ++i) {
      if (entries_st_[i].valid && entries_st_[i].rs_tag == rs_tag) {
        completed_entry = &entries_st_[i];
        completed_row = i;
        break;
      }
    }
  }
  if (completed_entry == nullptr) {
    return false;
  }

  const auto completed_q = completed_entry->q; // remember whether it was a LOAD, EXECUTE, or STORE entry
  if (completed_q_out != nullptr) *completed_q_out = completed_q;
  if (from_mmul_loop_out != nullptr) *from_mmul_loop_out = completed_entry->from_mmul_loop;
  if (from_conv_loop_out != nullptr) *from_conv_loop_out = completed_entry->from_conv_loop;
  const auto completed_bit = std::uint32_t{1} << completed_row; // dep bit to clear corresponding to the completed entry's row

  // visit every entry that might have a dependency on the completed entry and clear that dependency
  switch (completed_q) {
    case SmeshQueueClass::Load:
      for (auto& dependent : entries_ld_) {
        dependent.deps_ld &= ~completed_bit; // clear completed row's bit in deps_ld if LOAD completed
      }
      for (auto& dependent : entries_ex_) {
        dependent.deps_ld &= ~completed_bit;
      }
      for (auto& dependent : entries_st_) {
        dependent.deps_ld &= ~completed_bit;
      }
      break;
    case SmeshQueueClass::Execute:
      for (auto& dependent : entries_ld_) {
        dependent.deps_ex &= ~completed_bit; // clear completed row's bit in deps_ex if EXECUTE completed
      }
      for (auto& dependent : entries_ex_) {
        dependent.deps_ex &= ~completed_bit;
      }
      for (auto& dependent : entries_st_) {
        dependent.deps_ex &= ~completed_bit;
      }
      break;
    case SmeshQueueClass::Store:
      for (auto& dependent : entries_ld_) {
        dependent.deps_st &= ~completed_bit; // clear completed row's bit in deps_st if STORE completed
      }
      for (auto& dependent : entries_ex_) {
        dependent.deps_st &= ~completed_bit;
      }
      for (auto& dependent : entries_st_) {
        dependent.deps_st &= ~completed_bit;
      }
      break;
    case SmeshQueueClass::System:
    case SmeshQueueClass::Invalid:
      break;
  }

  *completed_entry = SmeshRsEntry{}; // clear completed entry itself
  return true;
}

void SmeshRS::reset() {
  conv_ld_completed.reset(0);
  conv_ex_completed.reset(0);
  conv_st_completed.reset(0);
  conv_ld_config_issued.reset(0);
  conv_st_config_issued.reset(0);
  loop_ld_completed.reset(0);
  loop_ex_completed.reset(0);
  loop_st_completed.reset(0);
  loop_st_config_issued.reset(0);
  config_state_ = {};
  entries_ld_ = {};
  entries_ex_ = {};
  entries_st_ = {};
  next_rs_tag_ = 0;
  instructions_allocated_ = 0;
  load_issue_port_enabled_ = false;
  store_issue_port_enabled_ = false;
}

} // namespace smesh
