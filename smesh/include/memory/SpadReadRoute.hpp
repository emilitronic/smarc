// **********************************************************************
// smesh/include/memory/SpadReadRoute.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Scratchpad read-response routing between SpadExReadPipe and ExCtrl.
// The baseline passes the response through without adding a clock cycle.

#pragma once

#include <cascade/Cascade.hpp>
#include "SmeshPorts.hpp"

namespace smesh {

class SpadReadRoute : public Component {
  DECLARE_COMPONENT(SpadReadRoute);

 public:
  SpadReadRoute(std::string name, COMPONENT_CTOR);
  Clock(clk);

  Input(bit, in_val);
  Input(SpadReadResp, in_bits);
  Output(bit, in_rdy);
  Output(bit, out_val);
  Output(SpadReadResp, out_bits);
  Input(bit, out_rdy);
};

} // namespace smesh
