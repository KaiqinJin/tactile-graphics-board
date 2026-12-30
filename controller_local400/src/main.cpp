#include "command_args.h"
#include "core.h"
#include "link_owner.h"
#include "module_driver.h"
#include "pins.h"
#include "protocol.h"
#include <Arduino.h>
#include <HardwareTimer.h>
#include <Wire.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
using namespace tactile;
static Uart hostSerial(pins::hostRx, pins::hostTx);
static LinkOwner owner;
static volatile bool permitRequested = false;
static IWDG_HandleTypeDef watchdog;
static HardwareTimer motionTimer(TIM2);
static bool wireStarted = false;
static bool i2cLinesHigh() {
  return digitalRead(pins::sda) == HIGH && digitalRead(pins::scl) == HIGH;
}
static bool prepareI2C() {
  // Allow the previous STOP to settle before treating a low line as stuck.
  if (!i2cLinesHigh()) {
    delayMicroseconds(8);
    if (!i2cLinesHigh())
      return false;
  }
  if (!wireStarted) {
    // Wire.begin() attempts recovery if SDA is low. Only start on idle pins.
    Wire.setSDA(pins::sda);
    Wire.setSCL(pins::scl);
    Wire.begin(); // Wire defaults to 100 kHz.
    wireStarted = true;
  }
  return true;
}
static bool writeReg(uint8_t addr, uint8_t reg, uint8_t value) {
  return prepareI2C() &&
         HAL_I2C_Mem_Write(Wire.getHandle(), uint16_t(addr) << 1, reg,
                           I2C_MEMADD_SIZE_8BIT, &value, 1, 2) == HAL_OK;
}
static bool readReg(uint8_t addr, uint8_t reg, uint8_t &value) {
  return prepareI2C() &&
         HAL_I2C_Mem_Read(Wire.getHandle(), uint16_t(addr) << 1, reg,
                          I2C_MEMADD_SIZE_8BIT, &value, 1, 2) == HAL_OK;
}
class Board : public Hardware, public ModuleTransport {
public:
  Modules modules;
  Board() : modules(*this) {}
  uint32_t timeMs() const override { return millis(); }
  uint32_t lock() override {
    uint32_t saved = __get_PRIMASK();
    __disable_irq();
    return saved;
  }
  void unlock(uint32_t saved) override {
    if (!saved)
      __enable_irq();
  }
  bool write(uint8_t a, uint8_t r, uint8_t v) override {
    return writeReg(a, r, v);
  }
  bool read(uint8_t a, uint8_t r, uint8_t &v) override {
    return readReg(a, r, v);
  }
  bool permitted() const override { return permitRequested; }
  void cut() override { permit(false); }
  bool setMask(uint32_t mask) override {
    return modules.apply(mask, mask == 0);
  }
  void permit(bool on) override {
    Guard guard(*this);
    permitRequested = on;
    if (on) {
      digitalWrite(pins::scanEnable, LOW);
      digitalWrite(pins::resetEnable, LOW);
      digitalWrite(pins::permit, HIGH);
    } else {
      digitalWrite(pins::permit, LOW);
      digitalWrite(pins::scanEnable, HIGH);
      digitalWrite(pins::resetEnable, HIGH);
      digitalWrite(pins::scanStep, LOW);
      digitalWrite(pins::resetStep, LOW);
    }
  }
  void event(const char *text) override {
    Serial.println(text);
    hostSerial.println(text);
  }
} board;
static Controller controller(board);
static Parser parsers[2];
static Inputs inputs() {
  Inputs i;
  i.front = digitalRead(pins::front);
  i.rear = digitalRead(pins::rear);
  i.top = digitalRead(pins::top);
  i.bottom = digitalRead(pins::bottom);
  i.cover = digitalRead(pins::cover) == LOW;
  i.estop = digitalRead(pins::estop) == LOW;
  return i;
}
static void timerTick() {
  controller.interrupt(millis(), inputs());
  if (!controller.armed || controller.pending != Error::None ||
      !permitRequested) {
    if (controller.pending != Error::None)
      board.permit(false);
    digitalWrite(pins::scanStep, LOW);
    digitalWrite(pins::resetStep, LOW);
    return;
  }
  digitalWrite(pins::scanDir,
               (controller.scan.direction > 0) == pins::scanPositiveHigh ? HIGH
                                                                         : LOW);
  digitalWrite(
      pins::resetDir,
      (controller.reset.direction > 0) == pins::resetPositiveHigh ? HIGH : LOW);
  digitalWrite(pins::scanStep, controller.scan.step ? HIGH : LOW);
  digitalWrite(pins::resetStep, controller.reset.step ? HIGH : LOW);
}
static bool probeAll() {
  bool ok = true;
  for (uint8_t a : cfg::addresses) {
    uint8_t version = 0;
    if (!readReg(a, 0xFE, version))
      ok = false;
  }
  return ok;
}
static void reportI2C(Print &out) {
  if (controller.armed || permitRequested) {
    out.println("ERR I2C DISARM FIRST");
    return;
  }
  const bool sdaHigh = digitalRead(pins::sda) == HIGH;
  const bool sclHigh = digitalRead(pins::scl) == HIGH;
  const char *replies[3] = {"SKIPPED", "SKIPPED", "SKIPPED"};
  if (sdaHigh && sclHigh) {
    for (unsigned index = 0; index < 3; ++index) {
      uint8_t version = 0;
      replies[index] = readReg(cfg::addresses[index], 0xFE, version)
                           ? "OK" : "NO_REPLY";
    }
  }
  char message[110];
  snprintf(message, sizeof message, "I2C SDA=%u SCL=%u A@45=%s B@46=%s C@47=%s",
           unsigned(sdaHigh), unsigned(sclHigh), replies[0], replies[1], replies[2]);
  out.println(message);
}
static void status(Print &out) {
  char b[300];
  Inputs i;
  int32_t q, z;
  bool armed, homed;
  uint32_t mask;
  Error fault;
  {
    Guard guard(board);
    i = controller.in;
    q = controller.scan.position;
    z = controller.reset.position;
    armed = controller.armed;
    homed = controller.homed;
    mask = controller.mask;
    fault = controller.pending;
  }
  snprintf(
      b, sizeof b,
      "S v=17.0 profile=LOCAL400 active=20x20 q_min=-225 q_max=0 state=%u fault=%u armed=%u homed=%u frame=%u q_steps=%ld "
      "z_steps=%ld mask=%05lX FRTB=%u%u%u%u cover=%u estop=%u bus=%u rev=1 link=%s",
      unsigned(controller.state), unsigned(fault), armed, homed,
      controller.frameReady, long(q), long(z), static_cast<unsigned long>(mask),
      i.front, i.rear, i.top, i.bottom, i.cover, i.estop, board.modules.ready(),
      owner.active ? "AUX" : "USB");
  out.println(b);
}
static bool noArgs(const char *s) {
  while (*s == ' ')
    s++;
  return !*s;
}
static void command(const char *s, Print &out, uint8_t source) {
  uint32_t now = millis();
  bool ok = false;
  if (!strcmp(s, "S") || !strcmp(s, "L")) {
    status(out);
    return;
  }
  if (!strncmp(s, "PING ", 5)) {
    uint32_t token = 0;
    const char *args = s + 5;
    if (number(args, token, UINT32_MAX) && noArgs(args)) {
      out.print("PONG ");
      out.println(static_cast<unsigned long>(token));
    } else
      out.println("ERR PING");
    return;
  }
  if (!strcmp(s, "?")) {
    out.println("S L I2C PING <uint32> CONFIRM LOCAL400 ARM DISARM STOP READ LINK "
                "USB|AUX X H R W T C <0..19> "
                "<1..100> JOG S|R <-0.5..0.5> ADDR <oldhex> <newhex>");
    return;
  }
  if (!strcmp(s, "I2C")) {
    reportI2C(out);
    return;
  }
  if (!strcmp(s, "STOP") || !strcmp(s, "DISARM")) {
    controller.disarm();
    out.println("STOPPED");
    return;
  }
  if (!owner.accepts(source)) {
    out.println("ERR LINK OWNER");
    return;
  }
  if (!strcmp(s, "LINK USB") || !strcmp(s, "LINK AUX")) {
    if (owner.select(source, !strcmp(s, "LINK AUX") ? 1 : 0,
                     !controller.armed && controller.idle() &&
                         controller.pending == Error::None)) {
      controller.frameReady = false;
      controller.confirmed = false;
      parsers[0] = Parser();
      parsers[1] = Parser();
      board.event(owner.active ? "LINK AUX; RECONFIRM AND RELOAD"
                               : "LINK USB; RECONFIRM AND RELOAD");
    } else
      out.println("ERR LINK STATE; READ OR STOP/X FIRST");
    return;
  }
  if (!strcmp(s, "X")) {
    // No I2C mutation until state permits recovery. X is NOT an emergency STOP.
    if (!controller.canClear()) {
      out.println("ERR X STATE; STOP FIRST");
      return;
    }
    board.modules.invalidate();
    if (!controller.clearFault())
      out.println("ERR X BUS/INTERLOCK");
    return;
  }
  if (!strcmp(s, "READ")) {
    if (!controller.readMode())
      out.println("ERR READ STATE");
    return;
  }
  if (!strcmp(s, "CONFIRM LOCAL400")) {
    if (!controller.armed && controller.idle() &&
        controller.pending == Error::None) {
      controller.confirmed = true;
      out.println("SESSION CONFIRMED LOCAL400; rear switch/stop relocation and local reset calibration required");
    } else
      out.println("ERR CONFIRM STATE");
    return;
  }
  if (!strcmp(s, "ARM")) {
    ok = board.modules.ready() && controller.arm(now);
    out.println(ok ? "ARM OK" : "ERR ARM");
    return;
  }
  if (!strcmp(s, "H"))
    ok = controller.home();
  else if (!strcmp(s, "R"))
    ok = controller.start(false);
  else if (!strcmp(s, "W"))
    ok = controller.start(true);
  else if (!strcmp(s, "T")) {
    uint8_t bits[75] = {};
    for (int r = cfg::activeRowBegin; r < cfg::activeRowEnd; r++)
      for (int c = 0; c < 20; c++)
        if ((r + c) % 2) {
          int k = r * 20 + c;
          bits[k / 8] |= 1u << (k % 8);
        }
    ok = controller.load(bits);
  } else if (s[0] == 'C' && s[1] == ' ') {
    uint32_t index = 0, ms = 0;
    const char *args = s + 2;
    if (number(args, index, 19) && number(args, ms, 100) && noArgs(args) &&
        ms > 0)
      ok = controller.coilTest(uint8_t(index), uint32_t(ms), now);
  } else if (!strncmp(s, "JOG ", 4)) {
    char axis = s[4];
    if ((axis == 'S' || axis == 'R') && s[5] == ' ') {
      const char *begin = s + 6;
      char *end = nullptr;
      float mm = strtof(begin, &end);
      if (end != begin && noArgs(end) && isfinite(mm) && fabsf(mm) <= .5f)
        ok = controller.jog(
            axis == 'S',
            lroundf(mm * (axis == 'S' ? cfg::scanPPM : cfg::resetPPM)));
    }
  } else if (!strncmp(s, "ADDR ", 5)) {
    uint32_t old = 0, next = 0;
    const char *args = s + 5;
    if (!controller.armed && controller.idle() && number(args, old, 0x77, 16) &&
        number(args, next, 0x77, 16) && noArgs(args) && old >= 8 &&
        old <= 0x77 && next >= 8 && next <= 0x77 && old != next) {
      uint8_t v = 0;
      if (!readReg(uint8_t(next), 0xFE, v))
        ok = writeReg(uint8_t(old), 0xFF, uint8_t(next));
      board.modules.invalidate();
      out.println(ok ? "ADDR SENT; power-cycle, verify45/46/47; send X"
                     : "ERR ADDR");
      return;
    }
  }
  out.println(ok ? "ACCEPTED" : "ERR COMMAND/STATE");
}
void setup() {
  digitalWrite(pins::permit, LOW);
  pinMode(pins::permit, OUTPUT);
  for (uint32_t p : {pins::scanEnable, pins::resetEnable}) {
    digitalWrite(p, HIGH);
    pinMode(p, OUTPUT);
  }
  for (uint32_t p :
       {pins::scanStep, pins::scanDir, pins::resetStep, pins::resetDir}) {
    digitalWrite(p, LOW);
    pinMode(p, OUTPUT);
  }
  for (uint32_t p : {pins::front, pins::rear, pins::top, pins::bottom,
                     pins::cover, pins::estop})
    pinMode(p, INPUT_PULLUP);
  pinMode(pins::fan, OUTPUT);
  digitalWrite(pins::fan, HIGH);
  Serial.begin(115200);
  hostSerial.begin(115200);
  wireStarted = false;
  pinMode(pins::sda, INPUT_PULLUP);
  pinMode(pins::scl, INPUT_PULLUP);
  watchdog.Instance = IWDG;
  watchdog.Init.Prescaler = IWDG_PRESCALER_64;
  watchdog.Init.Reload = 1000;
  if (HAL_IWDG_Init(&watchdog) != HAL_OK) {
    board.permit(false);
    while (true) {
    }
  }
  board.modules.invalidate();
  controller.in = inputs();
  controller.heartbeat = millis();
  motionTimer.setOverflow(cfg::tickHz, HERTZ_FORMAT);
  motionTimer.attachInterrupt(timerTick);
  motionTimer.setInterruptPriority(2, 0);
  motionTimer.resume();
  board.event("TACTILE V17 LOCAL400 REV1 / F446RE / BOOT DISARMED; ? help; nominal config "
              "requires physical commissioning");
  status(Serial);
  status(hostSerial);
  if (prepareI2C()) {
    board.setMask(0);
    if (!probeAll())
      board.modules.invalidate();
  }
}
static void servicePort(Uart &port, uint8_t source) {
  Parser &parser = parsers[source];
  parser.expire(millis());
  int count = 0;
  while (port.available() && !parser.ready() && count++ < 128)
    parser.feed(uint8_t(port.read()), millis());
  if (parser.rejection != Parser::Rejection::None) {
    // A failed new upload must never leave an older frame eligible for W.
    if (owner.accepts(source))
      controller.frameReady = false;
    port.print("ERR RX ");
    port.println(unsigned(parser.rejection));
    parser.rejection = Parser::Rejection::None;
  }
  if (parser.lineReady) {
    // Copy before LINK resets both parsers.
    char line[96];
    memcpy(line, parser.line, sizeof line);
    parser.lineReady = false;
    command(line, port, source);
  }
  if (parser.frameReady) {
    bool ok = owner.accepts(source) && controller.load(parser.frame);
    parser.frameReady = false;
    port.println(ok ? "FRAME OK" : "ERR FRAME BUSY/OWNER");
  }
}
void loop() {
  controller.poll(millis());
  servicePort(Serial, 0);
  servicePort(hostSerial, 1);
  static uint32_t lastProbe = 0;
  static unsigned module = 0;
  if (controller.armed && uint32_t(millis() - lastProbe) >= 50) {
    lastProbe = millis();
    // Verify output states, not merely a version byte: detect reset/stale
    // channels.
    if (!board.modules.check(module))
      controller.emergency(Error::Bus);
    module = (module + 1) % 3;
  }
  digitalWrite(pins::fan, HIGH);
  HAL_IWDG_Refresh(&watchdog);
}
