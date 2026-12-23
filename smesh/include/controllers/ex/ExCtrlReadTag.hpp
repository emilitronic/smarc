// **********************************************************************
// smesh/include/controllers/ex/ExCtrlReadTag.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Baseline SPAD read tags are always zero.

#pragma once

#include "SmeshPorts.hpp"

namespace smesh {

class ExCtrlReadTag : public Component {
  DECLARE_COMPONENT(ExCtrlReadTag);

 public:
  ExCtrlReadTag(std::string name, COMPONENT_CTOR);
  Clock(clk);
  InputArray(bit, read_val, kSpBanks);
  InputArray(u2, read_operand, kSpBanks);
  Input(SmeshIssue, head0_bits);
  Input(SmeshIssue, head1_bits);
  Input(bit, performing_mul_pre);
  OutputArray(SpadReadTag, tag, kSpBanks);

  void updateTags();
  void reset();
};

} // namespace smesh
