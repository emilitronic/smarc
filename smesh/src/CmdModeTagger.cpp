// **********************************************************************
// smesh/src/CmdModeTagger.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026

#include "CmdModeTagger.hpp"

namespace smesh {

CmdModeTagger::CmdModeTagger(std::string /*name*/, IMPL_CTOR) {
  UPDATE(updateMode).writes(mode);
}

void CmdModeTagger::updateMode() {
  mode = SmeshCmdMode{};
}

void CmdModeTagger::reset() {
  mode.reset(SmeshCmdMode{});
}

} // namespace smesh
