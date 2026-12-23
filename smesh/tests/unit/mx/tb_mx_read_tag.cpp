// **********************************************************************
// smesh/tests/unit/mx/tb_mx_read_tag.cpp
// **********************************************************************
// Sebastian Claudiusz Magierowski Dec 22 2026
// Verify every MX operand code, direct FP6 sidebands and preload slot selection.

#include "MxReadTag.hpp"
#include "ExCtrlReadReqLogic.hpp"
#include "ExCtrlReadTag.hpp"

#include <cstdio>

namespace {
using namespace smesh;

class Driver : public Component {
  DECLARE_COMPONENT(Driver);
 public:
  Driver(std::string /*name*/, COMPONENT_CTOR) {
    UPDATE(update).writes(read_val, read_operand, head0_bits, head1_bits, performing_mul_pre);
  }
  Clock(clk);
  OutputArray(bit, read_val, kSpBanks);
  OutputArray(u2, read_operand, kSpBanks);
  Output(SmeshIssue, head0_bits);
  Output(SmeshIssue, head1_bits);
  Output(bit, performing_mul_pre);

  SmeshIssue head0{}, head1{};
  bool overlap = false;

  void update() {
    head0_bits = head0;
    head1_bits = head1;
    performing_mul_pre = bit(overlap);
    for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
      read_val[bank] = bit(bank < 3);
      read_operand[bank] = static_cast<unsigned>(bank == 0 ? ExReadOperand::A :
          bank == 1 ? ExReadOperand::B : bank == 2 ? ExReadOperand::D : ExReadOperand::None);
    }
  }
};

template<class Tagger>
void connect(Tagger& tagger, Driver& driver, Clock& clk) {
  tagger.clk << clk;
  tagger.head0_bits << driver.head0_bits;
  tagger.head1_bits << driver.head1_bits;
  tagger.performing_mul_pre << driver.performing_mul_pre;
  for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
    tagger.read_val[bank] << driver.read_val[bank];
    tagger.read_operand[bank] << driver.read_operand[bank];
  }
}
} // namespace

int main() {
  using namespace smesh;
  Clock clk;
  Driver driver("Driver");
  MxReadTag ordinary("ReadTag");
  MxReadTag quad("QuadReadTag", true);
  ExCtrlReadTag baseline("BaselineReadTag");
  driver.clk << clk;
  connect(ordinary, driver, clk);
  connect(quad, driver, clk);
  connect(baseline, driver, clk);
  clk.generateClock();
  Sim::init();
  Sim::reset();

  // Indexed by {lut, fmt[1:0], alt}. These are the exact low six tag bits.
  constexpr unsigned expected[] = {
    0x08, 0x0c, 0x1c, 0x1c, 0x28, 0x28, 0x38, 0x38,
    0x08, 0x0c, 0x1c, 0x1c, 0x28, 0x28, 0x38, 0x38
  };
  bool ok = true;
  for (unsigned overlap = 0; overlap < 2; ++overlap) {
    for (unsigned code = 0; code < 16; ++code) {
      const unsigned weight_code = 15 - code;
      driver.head0.mode.act = code;
      driver.head0.mode.wgt = weight_code;
      driver.head0.mode.slot = 3;
      driver.head0.mode.act_fp6 = 0;
      driver.head0.mode.wgt_fp6 = 0;
      // Different formats on the following PRELOAD must not replace head0's codes.
      driver.head1.mode.act = 0;
      driver.head1.mode.wgt = code;
      driver.head1.mode.slot = 12;
      driver.overlap = overlap != 0;
      Sim::run();
      for (std::size_t bank = 0; bank < kSpBanks; ++bank) {
        const unsigned operand_code = bank == 0 ? code : weight_code;
        const unsigned slot = bank == 0 ? 0 : overlap ? 12 : 3;
        const unsigned normal_bits = bank < 3 ? expected[operand_code] | (slot << 6) : 0;
        const unsigned quad_bits = normal_bits | (bank < 3 && operand_code == 8 ? 4u : 0u);
        if (ordinary.tag[bank]->bits != normal_bits || quad.tag[bank]->bits != quad_bits ||
            baseline.tag[bank]->bits != 0) {
          std::printf("FAIL: code=%u overlap=%u bank=%zu tag=0x%x expected=0x%x\n",
                      code, overlap, bank, unsigned(ordinary.tag[bank]->bits), normal_bits);
          ok = false;
        }
      }
    }
  }
  // Direct FP6 rides format zero (no deprojection) with its own sideband.
  driver.head0.mode.act = 0;
  driver.head0.mode.wgt = 0;
  driver.head0.mode.act_fp6 = 2;
  driver.head0.mode.wgt_fp6 = 3;
  driver.head1.mode.wgt_fp6 = 0;
  Sim::run();
  ok &= ordinary.tag[0]->bits == 0x808;
  ok &= ordinary.tag[1]->bits == 0xf08 && ordinary.tag[2]->bits == 0xf08;
  ok &= ordinary.tag[3]->bits == 0;
  std::printf("[MX_READ_TAG] %s\n", ok ? "PASS" : "FAIL");
  return ok ? 0 : 1;
}
