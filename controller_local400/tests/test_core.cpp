#include "core.h"
#include "link_owner.h"
#include "module_driver.h"
#include "module_map.h"
#include "protocol.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace tactile;
static int assertions = 0;
#define CHECK(x)                                                               \
  do {                                                                         \
    ++assertions;                                                              \
    if (!(x)) {                                                                \
      std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x);         \
      std::exit(1);                                                            \
    }                                                                          \
  } while (0)
struct Rig : Hardware {
  Controller c;
  int32_t physicalScan = -8000, physicalReset = -8000, onAt = 0;
  uint32_t now = 0, us = 0, output = 0;
  bool gate = false, failBus = false;
  bool forceTop = false, forceBottom = false;
  bool faultDuringIo = false;
  unsigned ioDelayMs = 0;
  int locks = 0;
  uint32_t outputChangedAt = 0;
  bool previousScanStep = false, previousResetStep = false;
  unsigned mergedPulses = 0, travelViolations = 0;
  uint32_t timeMs() const override { return now; }
  uint32_t lock() override { return unsigned(locks++); }
  void unlock(uint32_t) override { --locks; }
  int clears = 0;
  std::vector<uint32_t> masks;
  bool displayed[600] = {};
  std::vector<int32_t> startQ, endQ;
  int hits[600] = {};
  int lastStation = -1;
  bool expected[600] = {};
  Rig() : c(*this) {}
  bool setMask(uint32_t m) override {
    CHECK(locks == 0); // I2C must never run with the motion interrupt masked.
    for (unsigned n = 0; n < ioDelayMs * 10; ++n)
      tick(false);
    if (faultDuringIo)
      c.emergency(Error::Estop);
    if (failBus)
      return false;
    if (m && !output) {
      onAt = physicalScan;
      masks.push_back(m);
      startQ.push_back(onAt);
      if (c.state == State::Cooldown) {
        CHECK(c.station > lastStation);
        lastStation = c.station;
        for (int col = 0; col < 20; col++)
          if (m & (1u << col)) {
            int row = (-9784 + 3200 * (col % 4) - onAt - 400) / 400;
            CHECK(row >= 0 && row < 30);
            CHECK(expected[row * 20 + col]);
            ++hits[row * 20 + col];
          }
      }
    }
    if (!m && output) {
      endQ.push_back(physicalScan);
      if (c.state == State::Transfer && c.pending == Error::None) {
        if (physicalScan - onAt != cfg::transfer)
          std::printf("transfer start=%d end=%d logical=%d station=%d delta=%d "
                      "expected=%d\n",
                      onAt, physicalScan, int(c.scan.position), c.station,
                      physicalScan - onAt, int(cfg::transfer));
        CHECK(physicalScan - onAt == cfg::transfer);
        // A dot is physically latched only after the entire transfer;
        // energizing alone does not count as a successful display operation.
        for (int col = 0; col < 20; ++col)
          if (output & (1u << col)) {
            int numerator = -9784 + 3200 * (col % 4) - onAt - 400;
            CHECK(numerator % 400 == 0);
            int row = numerator / 400;
            displayed[row * 20 + col] = true;
          }
      }
    }
    output = m;
    outputChangedAt = now;
    return true;
  }
  void permit(bool b) override { gate = b; }
  void event(const char *) override {}
  Inputs sensor() {
    Inputs i;
    i.front = physicalScan >= 24;
    i.rear = physicalScan <= (cfg::scanRear - cfg::scanHomeTrip);
    i.top = forceTop || physicalReset >= 0;
    i.bottom = forceBottom || physicalReset <= -19200;
    return i;
  }
  void tick(bool polling = true) {
    Inputs i = sensor();
    c.interrupt(now, i);
    if (gate && c.pending == Error::None) {
      if ((c.scan.step && previousScanStep) ||
          (c.reset.step && previousResetStep))
        ++mergedPulses;
      if (c.scan.step && !previousScanStep)
        physicalScan += c.scan.direction;
      if (c.reset.step && !previousResetStep)
        physicalReset += c.reset.direction;
      if (physicalScan < (cfg::scanRear - cfg::scanHomeTrip) || physicalScan > 24 ||
          physicalReset < -19200 || physicalReset > 0)
        ++travelViolations;
    }
    previousScanStep = c.scan.step && gate;
    previousResetStep = c.reset.step && gate;
    us += 100;
    if (us % 1000 == 0) {
      now++;
      if (polling) {
        State old = c.state;
        c.poll(now);
        if (old == State::ResetDown && c.state == State::ResetDwell) {
          ++clears;
          memset(displayed, 0, sizeof displayed);
        }
      }
    }
  }
  void untilIdle() {
    uint32_t t = now;
    while (!c.idle() && c.state != State::Fault && now - t < 1500000)
      tick();
    CHECK(c.idle());
    CHECK(c.pending == Error::None);
    CHECK(mergedPulses == 0 && travelViolations == 0);
  }
  void boot() {
    c.in = sensor();
    c.confirmed = true;
    CHECK(c.arm(now));
    CHECK(c.home());
    untilIdle();
    CHECK(c.homed);
    CHECK(physicalScan == 0);
    CHECK(physicalReset == 0);
  }
  void loadPattern(int pattern) {
    lastStation = -1;
    uint8_t data[75] = {};
    for (int r = 0; r < 30; r++)
      for (int col = 0; col < 20; col++) {
        int k = r * 20 + col;
        bool bit = pattern == 0   ? true
                   : pattern == 1 ? false
                   : pattern == 2 ? (r + col) % 2
                   : pattern == 3 ? (r == 0 || r == 29 || col == 0 || col == 19)
                   : pattern == 4 ? (r == 15 || col == 10)
                                  : col == (r * 19 + 14) / 29;
        bit = bit && cfg::activeRow(r);
        expected[k] = bit;
        if (bit)
          data[k / 8] |= 1u << (k % 8);
      }
    CHECK(c.load(data));
  }
};
struct FakeModules : ModuleTransport {
  uint8_t actual[3][8] = {};
  bool gate = true, ackButIgnore = false;
  int failAt = -1, abortAt = -1, writes = 0;
  bool write(uint8_t addr, uint8_t reg, uint8_t v) override {
    ++writes;
    if (writes == failAt)
      return false;
    if (!ackButIgnore)
      actual[addr - 0x45][reg - 0x20] = v;
    if (writes == abortAt)
      gate = false;
    return true;
  }
  bool read(uint8_t addr, uint8_t reg, uint8_t &v) override {
    v = actual[addr - 0x45][reg - 0x20];
    return true;
  }
  bool permitted() const override { return gate; }
  void cut() override { gate = false; }
};
int main() {

  {
    Rig r; r.boot();
    r.loadPattern(0);
    // Every disabled dot is rejected, and an older frame is invalidated.
    for (int bit = 400; bit < 600; ++bit) {
      uint8_t data[75] = {}; data[bit/8] |= 1u << (bit%8);
      CHECK(!r.c.load(data)); CHECK(!r.c.frameReady);
      CHECK(!r.c.start(true));
    }
    // A referenced short jog must not bypass the software bound.
    r.c.scan.position = cfg::scanRear;
    CHECK(!r.c.jog(true, -1)); CHECK(!r.c.scan.busy);
    // Even an erroneous direct axis request is cut before a STEP is emitted.
    r.c.scan.start(-1, .5f);
    r.c.interrupt(r.now, r.sensor());
    CHECK(r.c.pending == Error::Travel); CHECK(!r.c.scan.step); CHECK(!r.gate);
  }
  {
    Rig r;
    for (int bit=0; bit<400; ++bit) {
      uint8_t data[75] = {}; data[bit/8] |= 1u << (bit%8);
      CHECK(r.c.load(data)); int found=0;
      for (int k=0;k<cfg::stations;++k) {
        r.c.station=k; auto m=r.c.stationMask();
        CHECK(m==0 || m==(1u << (bit%20)));
        if(m) ++found;
      }
      CHECK(found==1);
    }
  }

  {
    // A broken bottom NC wire at -1 mm must not certify a full 12 mm clear.
    Rig r;
    r.boot();
    CHECK(r.c.start(false));
    while (r.c.state != State::ResetDown)
      r.tick();
    while (r.physicalReset > -1600)
      r.tick();
    r.forceBottom = true;
    while (r.c.pending == Error::None)
      r.tick();
    CHECK(r.c.pending == Error::SwitchPosition);
    CHECK(!r.gate && !r.c.homed && r.clears == 0);
    CHECK(r.physicalReset == -1600);
  }
  {
    // A false top edge halfway up must not release the scan with the plate
    // down.
    Rig r;
    r.boot();
    CHECK(r.c.start(true) == false); // no frame yet
    CHECK(r.c.start(false));
    while (r.c.state != State::ResetUp)
      r.tick();
    while (r.physicalReset < -9600)
      r.tick();
    r.forceTop = true;
    while (r.c.pending == Error::None)
      r.tick();
    CHECK(r.c.pending == Error::SwitchPosition);
    CHECK(!r.gate && !r.c.homed);
    CHECK(r.physicalScan == cfg::scanRear && r.physicalReset == -9600);
  }
  for (bool top : {false, true}) {
    for (int delta : {-161, -160, 0, 160, 161}) {
      Rig r;
      r.boot();
      const int32_t target = top ? 0 : cfg::resetBottom;
      r.c.state = top ? State::ResetUp : State::ResetDown;
      r.c.reset.position = target + delta;
      r.c.reset.start(top ? 320 : -320, 1, true);
      Inputs i;
      i.top = top;
      i.bottom = !top;
      r.c.interrupt(r.now, i);
      r.c.poll(r.now);
      r.c.poll(r.now + cfg::switchStableMs);
      const bool inWindow = delta >= -160 && delta <= 160;
      CHECK(r.c.pending == (inWindow ? Error::None : Error::SwitchPosition));
      if (inWindow)
        CHECK(r.c.reset.position == target);
      else
        CHECK(!r.gate && !r.c.homed);
    }
  }
  for (int32_t q : {int32_t((cfg::scanRear - cfg::scanHomeTrip)), int32_t(-80), int32_t(24)}) {
    for (int32_t z : {int32_t(-19200), int32_t(0)}) {
      Rig r;
      r.physicalScan = q;
      r.physicalReset = z;
      r.boot();
      CHECK(r.physicalScan == 0 && r.physicalReset == 0);
    }
  }
  {
    Rig r;
    r.boot();
    r.c.emergency(Error::Stop); // main poll has NOT run yet.
    CHECK(!r.c.armed);
    CHECK(!r.c.arm(r.now));
    CHECK(r.c.pending == Error::Stop && !r.gate);
    CHECK(!r.c.home());
    CHECK(!r.c.jog(true, -1));
    CHECK(!r.c.coilTest(0, 50, r.now));
  }
  {
    Rig r;
    r.boot();
    r.loadPattern(0);
    CHECK(r.c.start(true));
    while (r.c.state != State::Transfer)
      r.tick();
    const auto out = r.output;
    CHECK(!r.c.canClear());
    CHECK(!r.c.clearFault());
    CHECK(r.gate && r.output == out && r.c.state == State::Transfer);
  }
  {
    Rig r;
    r.c.in = r.sensor();
    r.c.confirmed = true;
    CHECK(r.c.arm(r.now));
    CHECK(!r.c.coilTest(0, 50, 10000)); // reset down: no brief ON pulse.
    CHECK(r.output == 0);
  }
  {
    Rig r;
    r.boot();
    CHECK(r.c.coilTest(0, 100, r.now));
    for (int i = 0; i < 900; i++)
      r.tick();
    r.c.emergency(Error::Stop);
    r.c.poll(r.now);
    CHECK(r.c.clearFault());
    CHECK(r.c.arm(r.now));
    // Even repeated X/read-mode/ARM cannot erase the cooling debt.
    CHECK(!r.c.coilTest(0, 100, r.now + 100));
    CHECK(r.c.cooldown == cfg::startupCooldownMs);
  }
  {
    Rig r;
    r.boot();
    r.ioDelayMs = 20;
    CHECK(r.c.coilTest(0, 50, r.now));
    auto on = r.outputChangedAt;
    CHECK(r.c.stamp == on);
    while (uint32_t(r.now - on) < 49)
      r.tick();
    CHECK(r.output == 1);
    r.untilIdle();
    CHECK(r.outputChangedAt - on >= 50);
    CHECK(r.c.lastOff == r.outputChangedAt);
    CHECK(r.c.cooldown >= 70 * 4);
  }
  {
    Rig r;
    r.boot();
    r.faultDuringIo = true;
    CHECK(!r.c.coilTest(0, 50, r.now));
    CHECK(!r.gate && !r.c.armed && r.c.pending == Error::Estop);
    CHECK(!r.c.arm(r.now));
  }
  {
    Rig r;
    r.c.in = r.sensor();
    r.c.confirmed = true;
    r.faultDuringIo = true;
    CHECK(
        !r.c.arm(r.now)); // abort during all-OFF verification cannot be erased.
    CHECK(!r.gate && r.c.pending == Error::Estop);
  }
  {
    Rig r;
    r.boot();
    CHECK(r.c.readMode());
    CHECK(!r.gate && !r.c.armed && !r.c.homed && r.c.idle());
    CHECK(r.c.pending == Error::None);
    CHECK(!r.c.start(false));
    CHECK(r.c.arm(r.now));
    CHECK(r.c.home());
    r.untilIdle();
    CHECK(r.c.homed);
  }
  {
    Rig r;
    r.c.confirmed = true;
    r.c.in = r.sensor();
    CHECK(r.c.arm(r.now));
    CHECK(r.c.home());
    auto z = r.physicalReset;
    for (int n = 0; n < 990; ++n)
      r.tick();
    CHECK(r.physicalReset == z); // load gate settling, no early pulse.
  }
  {
    Rig r;
    r.c.confirmed = true;
    r.c.in = r.sensor();
    CHECK(r.c.arm(r.now));
    r.c.reset.start(100, .5f, true);
    r.c.state = State::HomeResetSeek;
    r.c.armedAt = r.now - cfg::powerSettleMs;
    Inputs i = r.sensor();
    i.top = true;
    r.c.interrupt(r.now, i);
    r.c.poll(r.now); // single spike stops, never homes.
    CHECK(r.c.state == State::HomeResetSeek && !r.c.homed);
    i.top = false;
    r.c.interrupt(r.now + 1, i);
    r.c.poll(r.now + cfg::switchSettleTimeoutMs);
    CHECK(r.c.pending == Error::SwitchUnstable && !r.gate);
  }
  {
    Axis a;
    a.start(80, 1);
    a.tick(false, true, true);
    for (int n = 0; n < 20; ++n)
      a.tick(false, false, true);
    a.tick(false, true, true);
    CHECK(a.error == Error::None); // release bounce
    for (int n = 0; n < 60; ++n)
      a.tick(false, false, true);
    a.tick(false, true, true);
    CHECK(a.error == Error::Limit); // new unwanted limit
  }
  {
    Axis a;
    a.start(200, 1);
    // Repeated 2 ms inactive gaps never prove release (requires 5 ms), and
    // must not repeatedly reset the maximum escape-distance counter.
    for (int tick = 0; tick < 30000 && a.busy; ++tick)
      a.tick(false, tick % 40 < 20, true);
    CHECK(a.error == Error::SwitchStuck);
    CHECK(!a.busy && a.position <= 65);
  }
  {
    Rig r;
    r.boot();
    r.now = 0xFFFFFFC0U;
    r.c.heartbeat = r.now;
    r.c.armedAt = r.now - 1000;
    r.c.cooldown = 0;
    CHECK(r.c.coilTest(0, 100, r.now));
    r.untilIdle();
    CHECK(r.now < 1000 && r.c.pending == Error::None); // millis() rollover
  }
  {
    for (int delay : {0, 10, 20}) {
      Rig r;
      r.boot();
      r.loadPattern(4);
      r.ioDelayMs = unsigned(delay);
      CHECK(r.c.start(true));
      r.untilIdle();
      CHECK(!r.output && r.physicalScan == 0);
      for (int k = 0; k < 600; ++k)
        CHECK(r.displayed[k] == r.expected[k]);
    }
  }
  {
    // Every channel can fail ON; no subsequent ON transaction is allowed.
    for (int failed = 1; failed <= 20; ++failed) {
      FakeModules io;
      Modules modules(io);
      CHECK(modules.apply(0, true));
      io.writes = 0;
      io.failAt = failed;
      CHECK(!modules.apply(0xFFFFF));
      CHECK(!io.gate && !modules.ready());
      CHECK(io.writes == failed);
    }
    FakeModules io;
    Modules modules(io);
    CHECK(modules.apply(0, true));
    io.ackButIgnore = true;
    CHECK(!modules.apply(1));
    CHECK(!io.gate);
  }
  {
    FakeModules io;
    Modules modules(io);
    CHECK(modules.apply(0, true));
    CHECK(modules.apply(0xFFFFF));
    CHECK(modules.check(0));
    io.actual[0][3] = 0;
    CHECK(!modules.check(0));
    CHECK(!io.gate);
    io.gate = true;
    CHECK(modules.apply(0, true));
    io.writes = 0;
    io.abortAt = 1;
    CHECK(!modules.apply(0xFFFFF));
    CHECK(io.writes == 1 && !io.gate);
  }
  {
    FakeModules io;
    Modules modules(io);
    CHECK(modules.apply(0xFFFFF, true));
    io.writes = 0;
    io.failAt = 3;
    CHECK(!modules.apply(0, true));
    CHECK(io.writes == 24); // best-effort OFF all
    CHECK(!io.gate && !modules.ready());
  }
  {
    LinkOwner link;
    CHECK(link.accepts(0));
    CHECK(!link.accepts(1));
    CHECK(!link.select(1, 1, true));
    CHECK(!link.select(0, 1, false));
    CHECK(link.select(0, 1, true));
    CHECK(!link.accepts(0));
    CHECK(link.accepts(1));
  }
  for (uint8_t corrupt :
       {uint8_t(0), uint8_t(1), uint8_t(0xA5), uint8_t(0xFF)}) {
    Parser p;
    for (uint8_t b :
         {uint8_t('A'), corrupt, uint8_t('R'), uint8_t('M'), uint8_t('\n')})
      p.feed(b, 0);
    CHECK(!p.lineReady);
    CHECK(p.rejection == Parser::Rejection::Text);
  }
  for (unsigned i = 0; i < 20; i++)
    for (unsigned m = 0; m < 3; m++) {
      CHECK(moduleBits(1UL << i, m) ==
            (i % 3 == m ? uint8_t(1U << (i / 3)) : 0));
    }
  CHECK(moduleBits(0xFFFFF, 0) == 0x7F);
  CHECK(moduleBits(0xFFFFF, 1) == 0x7F);
  CHECK(moduleBits(0xFFFFF, 2) == 0x3F);
  for (unsigned ch = 0; ch < 8; ch++)
    CHECK(outputRegister(ch) == 0x20 + ch);
  for (int p = 0; p < 6; p++) {
    Rig r;
    r.boot();
    r.loadPattern(p);
    CHECK(r.c.start(true));
    r.untilIdle();
    CHECK(r.physicalScan == 0);
    CHECK(r.physicalReset == 0);
    CHECK(r.output == 0);
    for (int i = 0; i < 600; i++)
      CHECK(r.hits[i] == (r.expected[i] ? 1 : 0));
    for (int i = 0; i < 600; i++)
      CHECK(r.displayed[i] == r.expected[i]);
    CHECK(r.clears == 1);
    for (size_t i = 0; i < r.startQ.size(); i++)
      CHECK(r.endQ[i] - r.startQ[i] == 136);
  }
  {
    Rig r;
    r.boot();
    r.loadPattern(0);
    CHECK(r.c.start(true));
    r.untilIdle();
    r.loadPattern(1);
    CHECK(r.c.start(true));
    r.untilIdle();
    CHECK(r.clears == 2);
    for (bool b : r.displayed)
      CHECK(!b);
  }
  {
    Rig r;
    CHECK(!r.c.arm(0));
    CHECK(!r.c.home());
    CHECK(!r.c.start(true));
    r.boot();
    CHECK(!r.c.start(true));
  }
  {
    Rig r;
    r.boot();
    r.loadPattern(0);
    CHECK(r.c.start(true));
    uint8_t data[75] = {};
    CHECK(!r.c.load(data));
  }
  // Stop/cover/estop during actual transfer: no extra step after input
  // detection.
  for (int fault = 0; fault < 3; fault++) {
    Rig r;
    r.boot();
    r.loadPattern(0);
    CHECK(r.c.start(true));
    while (r.c.state != State::Transfer)
      r.tick();
    int32_t p = r.physicalScan;
    Inputs i = r.sensor();
    if (fault == 0)
      i.cover = false;
    else if (fault == 1)
      i.estop = false;
    else
      r.c.disarm();
    r.c.interrupt(r.now, i);
    CHECK(!r.gate);
    CHECK(!r.c.scan.busy);
    CHECK(r.physicalScan == p);
    r.c.poll(r.now);
    CHECK(r.c.state == State::Fault);
    CHECK(!r.c.homed);
    CHECK(!r.c.start(true));
  }
  {
    Rig r;
    r.boot();
    r.c.scan.start(80, 1);
    Inputs i = r.sensor();
    i.front = true;
    r.c.interrupt(r.now, i);
    CHECK(!r.gate);
    CHECK(r.c.pending == Error::Limit);
  }
  {
    Rig r;
    r.boot();
    r.c.scan.start(-80, 1);
    Inputs i = r.sensor();
    i.top = false;
    r.c.interrupt(r.now, i);
    CHECK(r.c.pending == Error::ResetNotUp);
    CHECK(!r.gate);
  }
  {
    Rig r;
    r.boot();
    r.c.scan.start(-80, 1);
    Inputs i = r.sensor();
    i.front = i.rear = true;
    r.c.interrupt(r.now, i);
    CHECK(r.c.pending == Error::ContradictoryLimits);
  }
  {
    Rig r;
    r.boot();
    for (int n = 0; n < 1100; n++)
      r.tick(false);
    CHECK(r.c.pending == Error::Heartbeat);
    CHECK(!r.gate);
  }
  {
    Rig r;
    r.boot();
    r.loadPattern(0);
    CHECK(r.c.start(true));
    while (r.c.state != State::Lift)
      r.tick();
    r.c.coilSince = r.now - 1501;
    r.tick();
    CHECK(r.c.pending == Error::CoilLease);
    CHECK(!r.gate);
  }
  {
    Rig r;
    r.boot();
    r.failBus = true;
    CHECK(!r.c.coilTest(0, 20, r.now));
    CHECK(!r.gate);
    CHECK(r.c.pending == Error::Bus);
  }
  {
    Rig r;
    r.boot();
    CHECK(!r.c.jog(true, 81));
    CHECK(r.c.jog(true, -40));
    r.untilIdle();
    CHECK(!r.c.homed);
  }
  {
    Rig r;
    r.boot();
    CHECK(r.c.coilTest(0, 20, r.now));
    r.untilIdle();
    CHECK(!r.c.coilTest(0, 20, r.now));
  }
  {
    Rig r;
    r.c.in = r.sensor();
    r.c.in.front = true;
    r.c.in.rear = true;
    r.c.confirmed = true;
    CHECK(!r.c.arm(0));
  }
  {
    Axis a;
    a.ppm = 80;
    a.start(100, 1, true);
    for (int n = 0; n < 30000 && a.busy; n++)
      a.tick(false, false, true);
    CHECK(a.error == Error::SeekTimeout);
  }
  {
    Axis a;
    a.ppm = 80;
    a.start(100, 1);
    for (int n = 0; n < 30000 && a.busy; n++)
      a.tick(false, true, true);
    CHECK(a.error == Error::SwitchStuck);
  }
  {
    Axis a;
    a.start(100, 1);
    a.tick(false, false, true);
    a.tick(false, true, true);
    CHECK(a.error == Error::Limit);
  }
  {
    Parser p;
    uint8_t b[75] = {};
    b[0] = 123;
    auto feed = [&](uint8_t v) { p.feed(v, 0); };
    feed(0xA5);
    feed(0x5A);
    feed(75);
    for (auto x : b)
      feed(x);
    feed(Parser::crc(b, 75));
    CHECK(p.frameReady);
    CHECK(p.frame[0] == 123);
    p.feed(0xA5, 0);
    CHECK(p.frame[0] == 123);
    p.frameReady = false;
    p.feed(0xA5, 0);
    p.feed(0x5A, 0);
    p.feed(75, 0);
    p.feed(7, 0);
    p.expire(501);
    CHECK(p.rejection == Parser::Rejection::Timeout);
    p.rejection = Parser::Rejection::None;
    p.feed('S', 502);
    p.feed('\n', 502);
    CHECK(p.lineReady);
    CHECK(!strcmp(p.line, "S"));
  }
  {
    Parser p;
    p.feed(0xA5, 0);
    p.feed(0x5A, 0);
    p.feed(75, 0);
    for (int i = 0; i < 75; i++)
      p.feed(0, 0);
    p.feed(1, 0);
    CHECK(!p.frameReady);
  }
  {
    Parser p;
    p.feed('S', 0);
    for (int i = 0; i < 100; i++)
      p.feed('X', 0);
    p.feed('\n', 0);
    CHECK(!p.lineReady);
  }
  for (int bad = 0; bad < 3; ++bad) {
    // A corrupt binary packet cannot expose its remaining payload as motion
    // commands, even after its rejection has been acknowledged by main.cpp.
    Parser p;
    std::vector<uint8_t> bytes = {0xA5, 0x5A, 75};
    if (bad == 0)
      bytes[1] = 0;
    else if (bad == 1)
      bytes[2] = 74;
    else {
      bytes.insert(bytes.end(), 75, 0);
      bytes.push_back(1); // CRC of all-zero payload is zero.
    }
    for (const char *s = "ARM\nR\nW\nH\nC 0 100\n"; *s; ++s)
      bytes.push_back(uint8_t(*s));
    uint32_t now = 0;
    int rejected = 0;
    for (auto b : bytes) {
      p.feed(b, now++);
      if (p.rejection != Parser::Rejection::None) {
        ++rejected;
        CHECK(p.rejection == (bad == 0   ? Parser::Rejection::Header
                              : bad == 1 ? Parser::Rejection::Length
                                         : Parser::Rejection::Crc));
        p.rejection = Parser::Rejection::None;
      }
      CHECK(!p.lineReady && !p.frameReady);
    }
    CHECK(rejected == 1);
    p.feed('W', now + 100); // new traffic extends the required idle gap.
    p.feed('\n', now + 101);
    CHECK(!p.lineReady && !p.frameReady);
    p.feed('S', now + 602); // first byte after the quiet gap is retained.
    p.feed('\n', now + 603);
    CHECK(p.lineReady && !strcmp(p.line, "S"));
    CHECK(p.rejection == Parser::Rejection::None);
  }
  {
    Parser p;
    p.feed(0xA5, 0);
    p.feed(0x5A, 1);
    p.feed(75, 2);
    p.feed(0, 3);
    p.feed('S', 504); // expire() called inside feed(), not pre-called by main.
    CHECK(p.rejection == Parser::Rejection::Timeout);
    p.rejection = Parser::Rejection::None;
    p.feed('\n', 505);
    CHECK(p.lineReady && !strcmp(p.line, "S"));
  }
  {
    Parser p;
    uint8_t payload[75] = {};
    for (int packet = 0; packet < 2; ++packet) {
      payload[0] = uint8_t(packet + 1);
      p.feed(0xA5, 0);
      p.feed(0x5A, 0);
      p.feed(75, 0);
      for (auto b : payload)
        p.feed(b, 0);
      p.feed(Parser::crc(payload, 75), 0);
      CHECK(p.frameReady && p.frame[0] == packet + 1);
      CHECK(p.rejection == Parser::Rejection::None);
      p.frameReady = false; // main consumes this frame before receiving next.
    }
  }
  std::printf(
      "PASS %d assertions;9 complete physical-coordinate simulations; "
      "fault/rearm/cooldown/I2C-delay/readback/limit/rollover/protocol tests\n",
      assertions);
}
