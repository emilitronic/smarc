// **********************************************************************
// smesh/include/CmdModeTagger.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Baseline command mode: no MX formats or codebooks.

#pragma once

#include "SmeshPorts.hpp"

namespace smesh {

class CmdModeTagger : public Component {
  DECLARE_COMPONENT(CmdModeTagger);

 public:
  CmdModeTagger(std::string name, COMPONENT_CTOR);
  Clock(clk);
  Input(bit, cmd_val);
  Input(SmeshCmd, cmd_bits);
  Input(bit, cmd_rdy);
  Output(SmeshCmdMode, mode);
  void updateMode();
  void reset();
};

} // namespace smesh
