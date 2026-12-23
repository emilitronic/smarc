// **********************************************************************
// smesh/include/mx/MxReadTag.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Encode the MX routing information for each SPAD read issued by ExCtrl.

#pragma once

#include "SmeshPorts.hpp"

namespace smesh {

class MxReadTag : public Component {
  DECLARE_COMPONENT(MxReadTag);

 public:
  MxReadTag(std::string name, bool e4m3_quad_throughput = kDefaultConfig.e4m3_quad_throughput,
            COMPONENT_CTOR);
  Clock(clk);
  InputArray(bit, read_val, kSpBanks);
  InputArray(u2, read_operand, kSpBanks);
  Input(SmeshIssue, head0_bits);
  Input(SmeshIssue, head1_bits);
  Input(bit, performing_mul_pre);
  OutputArray(SpadReadTag, tag, kSpBanks);

  void updateTags();
  void reset();

 private:
  const bool e4m3_quad_throughput_;
};

} // namespace smesh
