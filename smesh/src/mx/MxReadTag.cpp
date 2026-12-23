// **********************************************************************
// smesh/src/mx/MxReadTag.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026

#include "MxReadTag.hpp"
#include "ExCtrlReadReqLogic.hpp"

namespace smesh {

MxReadTag::MxReadTag(std::string /*name*/, bool e4m3_quad_throughput, IMPL_CTOR)
    : e4m3_quad_throughput_(e4m3_quad_throughput) {
  UPDATE(updateTags).reads(read_val, read_operand, head0_bits, head1_bits, performing_mul_pre)
                    .writes(tag);
}

void MxReadTag::updateTags() {
  const auto issue_mode = head0_bits->mode;
  // During COMPUTE+PRELOAD overlap, only the weight codebook slot comes from PRELOAD.
  const auto preload_mode = performing_mul_pre == 1 ? head1_bits->mode : issue_mode;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    SpadReadTag result{};
    if (read_val[bank] == 1) {
      const bool read_a = read_operand[bank] == static_cast<unsigned>(ExReadOperand::A);
      const auto code = unsigned(read_a ? issue_mode.act : issue_mode.wgt);
      const auto fmt = (code >> 1) & 3u;
      const bool alt = (code & 1u) != 0;
      const bool lut = (code & 8u) != 0;
      const bool deproject = fmt == 1 || (fmt == 0 && alt) ||
          (e4m3_quad_throughput_ && lut && fmt == 0 && !alt);
      const auto slot = read_a ? 0u : unsigned(preload_mode.slot);
      const auto fp6 = unsigned(read_a ? issue_mode.act_fp6 : issue_mode.wgt_fp6);

      // [11:10] direct FP6, [9:6] slot, [5:4] format, [3] valid,
      // [2] deproject, [1:0] scale-memory halves (zero until implemented).
      result.bits = (fp6 << 10) | (slot << 6) | (fmt << 4) |
                    (1u << 3) | (unsigned(deproject) << 2);
    }
    tag[bank] = result;
  }
}

void MxReadTag::reset() {
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) tag[bank].reset(SpadReadTag{});
}

} // namespace smesh
