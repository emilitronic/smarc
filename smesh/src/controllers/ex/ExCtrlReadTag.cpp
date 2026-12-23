// **********************************************************************
// smesh/src/controllers/ex/ExCtrlReadTag.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026

#include "ExCtrlReadTag.hpp"

namespace smesh {

ExCtrlReadTag::ExCtrlReadTag(std::string /*name*/, IMPL_CTOR) {
  UPDATE(updateTags).writes(tag);
}

void ExCtrlReadTag::updateTags() {
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) tag[bank] = SpadReadTag{};
}

void ExCtrlReadTag::reset() {
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) tag[bank].reset(SpadReadTag{});
}

} // namespace smesh
