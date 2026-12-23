// **********************************************************************
// smesh/include/common/SmeshVariant.hpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Select baseline or MX implementations at build time.

#pragma once

#include "SmeshConfig.hpp"

#if SMESH_MX
#include "MxCmdModeTagger.hpp"
#include "MxReadTag.hpp"
#else
#include "CmdModeTagger.hpp"
#include "ExCtrlReadTag.hpp"
#endif

namespace smesh::variant {

#if SMESH_MX
using CmdModeTagger = MxCmdModeTagger;
using ReadTagGen = MxReadTag;
#else
using CmdModeTagger = smesh::CmdModeTagger;
using ReadTagGen = ExCtrlReadTag;
#endif

} // namespace smesh::variant
