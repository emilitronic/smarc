// **********************************************************************
// smesh/src/mx/MxCmdModeTagger.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026

#include "MxCmdModeTagger.hpp"
#include "SmeshCommand.hpp"

namespace smesh {

MxCmdModeTagger::MxCmdModeTagger(std::string /*name*/, IMPL_CTOR) {
  formats_Q_ <= formats_D_;
  UPDATE(updateMode).reads(formats_Q_, cmd_val, cmd_bits)
                    .writes(decoded_formats_, config_formats_, mode);
  UPDATE(updateState).reads(config_formats_, decoded_formats_, cmd_rdy)
                     .writes(formats_D_);
}

// CONFIG_EX carries its own new formats. Other commands carry the saved formats.
void MxCmdModeTagger::updateMode() {
  auto formats = *formats_Q_;
  const auto cmd = *cmd_bits;
  const auto rs1 = static_cast<std::uint64_t>(cmd.rs1);
  const bool configure = cmd_val == 1 &&
      cmd.funct == static_cast<unsigned>(SmeshFunct::Config) &&
      (rs1 & 3u) == static_cast<unsigned>(ConfigKind::Execute) &&
      !unpackConfigExSetOnlyStrides(rs1);

  if (configure) {
    formats.act_fmt = (rs1 >> 10) & 3u;
    formats.wgt_fmt = (rs1 >> 12) & 3u;
    formats.act_alt = (rs1 >> 6) & 1u;
    formats.wgt_alt = bit(formats.act_alt ^ bit((rs1 >> 31) & 1u));
    formats.uselut  = (rs1 >> 5) & 1u;
  }
  decoded_formats_ = formats;
  config_formats_ = bit(configure);

  // Direct FP6 uses the E4M3-single route with a separate FP6 sideband.
  const bool direct_a = kDefaultConfig.mx_fp6_direct && formats.act_fmt == 1 && formats.uselut == 0;
  const bool direct_w = kDefaultConfig.mx_fp6_direct && formats.wgt_fmt == 1 && formats.uselut == 0;
  SmeshCmdMode tagged{};
  // LUT flags stay zero until the LUT commands are implemented.
  tagged.act = direct_a ? 0u : (unsigned(formats.act_fmt) << 1) | unsigned(formats.act_alt);
  tagged.wgt = direct_w ? 0u : (unsigned(formats.wgt_fmt) << 1) | unsigned(formats.wgt_alt);
  tagged.act_fp6 = direct_a ? 2u | unsigned(formats.act_alt) : 0u;
  tagged.wgt_fp6 = direct_w ? 2u | unsigned(formats.wgt_alt) : 0u;
  mode = tagged;
}

// Save new formats only when CONFIG_EX is accepted by the command path.
void MxCmdModeTagger::updateState() {
  if (config_formats_ == 1 && cmd_rdy == 1) {
    formats_D_ = *decoded_formats_;
    trace("mx mode: act_fmt=%u act_alt=%u wgt_fmt=%u wgt_alt=%u uselut=%u\n",
          unsigned(decoded_formats_->act_fmt), unsigned(decoded_formats_->act_alt),
          unsigned(decoded_formats_->wgt_fmt), unsigned(decoded_formats_->wgt_alt),
          unsigned(decoded_formats_->uselut));
  }
}

void MxCmdModeTagger::reset() {
  formats_D_.reset(Formats{});
  decoded_formats_.reset(Formats{});
  config_formats_.reset(0);
  mode.reset(SmeshCmdMode{});
}

} // namespace smesh
