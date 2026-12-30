#pragma once
#include <stdint.h>
namespace tactile {
struct Critical {
  virtual uint32_t lock() = 0;
  virtual void unlock(uint32_t saved) = 0;
};
struct Guard {
  Critical &hw;
  uint32_t saved;
  explicit Guard(Critical &h) : hw(h), saved(h.lock()) {}
  ~Guard() { hw.unlock(saved); }
  Guard(const Guard &) = delete;
  Guard &operator=(const Guard &) = delete;
};
} // namespace tactile
