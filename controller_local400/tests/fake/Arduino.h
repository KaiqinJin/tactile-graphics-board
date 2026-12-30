#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <initializer_list>
#include <sstream>
#include <string>
constexpr int LOW = 0, HIGH = 1, OUTPUT = 1, INPUT_PULLUP = 2;
enum : uint32_t {
  PA8,
  PB0,
  PB1,
  PA9,
  PB2,
  PB3,
  PC0,
  PC1,
  PC2,
  PC3,
  PC4,
  PC5,
  PC6,
  PB4,
  PB9,
  PB8,
  PC11,
  PC10
};
inline uint32_t &fakeTime() {
  static uint32_t v = 10000;
  return v;
}
inline uint32_t &fakeIrq() {
  static uint32_t v = 0;
  return v;
}
inline int *fakePins() {
  static int v[64] = {};
  return v;
}
inline uint8_t (*fakeRegs())[8] {
  static uint8_t v[3][8] = {};
  return v;
}
inline int &fakeWrites() {
  static int v = 0;
  return v;
}
inline unsigned &fakeMissingModules() {
  static unsigned mask = 0;
  return mask;
}
inline std::function<void()> &fakeHook() {
  static std::function<void()> v;
  return v;
}
inline uint32_t millis() { return fakeTime(); }
inline void delayMicroseconds(unsigned) {}
inline uint32_t __get_PRIMASK() { return fakeIrq(); }
inline void __disable_irq() { fakeIrq() = 1; }
inline void __enable_irq() { fakeIrq() = 0; }
inline void digitalWrite(uint32_t p, int v) { fakePins()[p] = v; }
inline int digitalRead(uint32_t p) { return fakePins()[p]; }
inline void pinMode(uint32_t, int) {}
class Print {
public:
  std::string text;
  template <class T> void print(T v) {
    std::ostringstream s;
    s << v;
    text += s.str();
  }
  template <class T> void println(T v) {
    print(v);
    text += '\n';
  }
};
class Uart : public Print {
public:
  std::deque<uint8_t> rx;
  Uart(uint32_t = 0, uint32_t = 0) {}
  void begin(unsigned) {}
  int available() { return int(rx.size()); }
  int read() {
    auto b = rx.front();
    rx.pop_front();
    return b;
  }
  void feed(const std::string &s) {
    for (auto b : s)
      rx.push_back(uint8_t(b));
  }
};
static Uart Serial;
struct IWDG_HandleTypeDef {
  void *Instance;
  struct {
    uint32_t Prescaler, Reload;
  } Init;
};
static void *IWDG = nullptr, *TIM2 = nullptr;
constexpr int HAL_OK = 0, HAL_ERROR = 1, IWDG_PRESCALER_64 = 64,
              I2C_MEMADD_SIZE_8BIT = 1;
inline int HAL_IWDG_Init(IWDG_HandleTypeDef *) { return HAL_OK; }
inline void HAL_IWDG_Refresh(IWDG_HandleTypeDef *) {}
inline int HAL_I2C_Mem_Write(void *, uint16_t a, uint16_t reg, int, uint8_t *v,
                             int, int) {
  if (fakeIrq()) {
    std::fputs("I2C while IRQ masked", stderr);
    std::abort();
  }
  ++fakeWrites();
  unsigned m = (a >> 1) - 0x45;
  if (m >= 3 || (fakeMissingModules() & (1u << m)))
    return HAL_ERROR;
  if (reg >= 0x20 && reg < 0x28)
    fakeRegs()[m][reg - 0x20] = *v;
  if (fakeHook()) {
    auto hook = fakeHook();
    fakeHook() = nullptr;
    hook();
  }
  return HAL_OK;
}
inline int HAL_I2C_Mem_Read(void *, uint16_t a, uint16_t reg, int, uint8_t *v,
                            int, int) {
  if (fakeIrq())
    std::abort();
  unsigned m = (a >> 1) - 0x45;
  if (m >= 3 || (fakeMissingModules() & (1u << m)))
    return HAL_ERROR;
  *v = reg == 0xFE ? 1 : fakeRegs()[m][reg - 0x20];
  return HAL_OK;
}
