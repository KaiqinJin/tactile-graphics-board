#pragma once
#include "config.h"
#include <stdint.h>
namespace tactile {
// Only the selected link can load a frame or request motion. Both links may
// STOP.
struct LinkOwner {
  uint8_t active = cfg::defaultControlPort;
  bool accepts(uint8_t source) const { return source == active; }
  bool select(uint8_t source, uint8_t next, bool disarmedIdle) {
    if (source != active || next > 1 || !disarmedIdle)
      return false;
    active = next;
    return true;
  }
};
} // namespace tactile
