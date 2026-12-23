// **********************************************************************
// smesh/include/common/SmeshVariant.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Select baseline or MX implementations at build time.

#pragma once

#include "SmeshConfig.hpp"

#if SMESH_MX
#include "MxCmdModeTagger.hpp"
#else
#include "CmdModeTagger.hpp"
#endif

namespace smesh::variant {

#if SMESH_MX
using CmdModeTagger = MxCmdModeTagger;
#else
using CmdModeTagger = smesh::CmdModeTagger;
#endif

} // namespace smesh::variant
