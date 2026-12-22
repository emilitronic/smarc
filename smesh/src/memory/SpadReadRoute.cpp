// **********************************************************************
// smesh/src/memory/SpadReadRoute.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026

#include "SpadReadRoute.hpp"

namespace smesh {

SpadReadRoute::SpadReadRoute(std::string /*name*/, IMPL_CTOR) {
  out_val  << in_val;
  out_bits << in_bits;
  in_rdy   << out_rdy;
}

} // namespace smesh
