#pragma once
constexpr int HERTZ_FORMAT = 0;
struct HardwareTimer {
  explicit HardwareTimer(void *) {}
  void setOverflow(unsigned, int) {}
  void attachInterrupt(void (*)()) {}
  void setInterruptPriority(unsigned, unsigned) {}
  void resume() {}
};
