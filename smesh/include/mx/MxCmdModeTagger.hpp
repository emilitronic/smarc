// **********************************************************************
// smesh/include/mx/MxCmdModeTagger.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Attach the active MX formats to each command before loop unrolling.

#pragma once

#include "SmeshPorts.hpp"

namespace smesh {

class MxCmdModeTagger : public Component {
  DECLARE_COMPONENT(MxCmdModeTagger);

 public:
  MxCmdModeTagger(std::string name, COMPONENT_CTOR);
  Clock(clk);
  Input(bit, cmd_val);
  Input(SmeshCmd, cmd_bits);
  Input(bit, cmd_rdy);
  Output(SmeshCmdMode, mode);

  void updateMode();
  void updateState();
  void reset();

 private:
  struct Formats {
    u2 act_fmt = 0;
    u2 wgt_fmt = 0;
    bit act_alt = 0;
    bit wgt_alt = 0;
    bit uselut = 0;
  };

  Output(Formats, formats_Q_);
  Register(Formats, formats_D_);
  Output(Formats, decoded_formats_);
  Output(bit, config_formats_);
};

} // namespace smesh
