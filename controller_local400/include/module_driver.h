#pragma once
#include "config.h"
#include "module_map.h"
namespace tactile {
// The adapter supplies HAL I2C and a permit latch. No blocking I2C in the ISR.
struct ModuleTransport {
  virtual ~ModuleTransport() {}
  virtual bool write(uint8_t address, uint8_t reg, uint8_t value) = 0;
  virtual bool read(uint8_t address, uint8_t reg, uint8_t &value) = 0;
  virtual bool permitted() const = 0;
  virtual void cut() = 0;
};
class Modules {
  ModuleTransport &io;
  uint8_t shadow[3] = {};
  bool valid = false;

public:
  explicit Modules(ModuleTransport &t) : io(t) {}
  void invalidate() { valid = false; }
  bool ready() const { return valid; }
  bool apply(uint32_t mask, bool force = false) {
    if (mask & ~0xFFFFFUL)
      return fail();
    bool ok = true;
    for (unsigned m = 0; m < 3; ++m) {
      uint8_t bits = moduleBits(mask, m);
      for (unsigned ch = 0; ch < 8; ++ch) {
        uint8_t want = (bits >> ch) & 1;
        if (want && !io.permitted())
          return fail();
        if (force || !valid || ((shadow[m] >> ch) & 1) != want) {
          uint8_t actual = 255;
          bool matched =
              io.write(cfg::addresses[m], outputRegister(ch), want) &&
              io.read(cfg::addresses[m], outputRegister(ch), actual) &&
              actual == want;
          if (!matched) {
            io.cut();
            ok = false;
            // Never continue turning channels ON after a partial failure.
            if (mask)
              return fail();
          }
        }
      }
      shadow[m] = bits;
    }
    valid = ok;
    return ok;
  }
  bool check(unsigned m) {
    if (!valid || m >= 3)
      return fail();
    uint8_t actual = 255;
    for (unsigned ch = 0; ch < 8; ++ch)
      if (!io.read(cfg::addresses[m], outputRegister(ch), actual) ||
          actual != ((shadow[m] >> ch) & 1))
        return fail();
    return true;
  }

private:
  bool fail() {
    valid = false;
    io.cut();
    return false;
  }
};
} // namespace tactile
