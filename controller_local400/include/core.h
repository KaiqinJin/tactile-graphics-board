#pragma once
#include "config.h"
#include "critical.h"
#include <math.h>
#include <stdint.h>
#include <string.h>
namespace tactile {
enum class Error : uint8_t {
  None,
  Stop,
  Cover,
  Estop,
  ContradictoryLimits,
  Limit,
  SeekTimeout,
  SwitchStuck,
  Travel,
  Heartbeat,
  CoilLease,
  Bus,
  ResetNotUp,
  SwitchUnstable,
  SwitchPosition
};
struct Inputs {
  volatile bool front = false, rear = false, top = false, bottom = false,
                cover = true, estop = true;
};
struct Axis {
  volatile int32_t position = 0, remaining = 0;
  volatile float velocity = 0, phase = 0, speed = 1;
  float ppm = 80;
  volatile int8_t direction = 1;
  volatile bool busy = false, seeking = false, hit = false, step = false,
                firstTick = true, allowAway = false;
  volatile Error error = Error::None;
  volatile uint32_t hitAt = 0;
  uint32_t stableSince = 0;
  bool stableTracking = false;
  volatile uint32_t awayInactiveTicks = 0;
  void stop() {
    busy = false;
    velocity = phase = 0;
    step = false;
  }
  void start(int32_t delta, float mmps, bool seek = false) {
    step = false;
    direction = delta >= 0 ? 1 : -1;
    remaining = delta >= 0 ? delta : -delta;
    speed = mmps;
    velocity = phase = 0;
    seeking = seek;
    hit = false;
    releaseDistance = 0;
    stableTracking = false;
    awayInactiveTicks = 0;
    firstTick = true;
    allowAway = false;
    error = Error::None;
    busy = remaining > 0;
  }
  // Runs at10kHz. 'toward' is the end switch in travel direction.
  void tick(bool toward, bool away, bool scan, uint32_t now = 0) {
    step = false;
    if (!busy)
      return;
    if (toward) {
      stop();
      if (seeking) {
        hitAt = now;
        hit = true;
      } else
        error = Error::Limit;
      return;
    }
    if (firstTick) {
      allowAway = away;
      firstTick = false;
    }
    if (!away) {
      if (++awayInactiveTicks >= cfg::tickHz / 200)
        allowAway = false;
    } else
      awayInactiveTicks = 0;
    if (away && !allowAway) {
      stop();
      error = Error::Limit;
      return;
    }
    float vmax = speed;
    if (scan && !seeking &&
        (position > -11 * cfg::scanPPM || position < cfg::scanRear + 11 * cfg::scanPPM))
      vmax = fminf(vmax, 2.f);
    const float acceleration = 100.f;
    const float braking =
        sqrtf(2 * acceleration * fmaxf(1.f / ppm, float(remaining) / ppm));
    if (!seeking)
      vmax = fminf(vmax, braking);
    const float dv = acceleration / cfg::tickHz;
    velocity = velocity < vmax ? fminf(vmax, velocity + dv)
                               : fmaxf(vmax, velocity - dv);
    phase += velocity * ppm / cfg::tickHz;
    if (phase >= 1) {
      phase -= 1;
      step = true;
      position += direction;
      --remaining;
      // Until release is continuously confirmed, count TOTAL escape travel.
      // Short inactive gaps from a bouncing contact cannot reset the 0.8 mm
      // budget and let an intermittently stuck switch pass unnoticed.
      if (allowAway)
        ++releaseDistance;
      else
        releaseDistance = 0;
      if (releaseDistance > int32_t(ppm * .8f)) {
        stop();
        error = Error::SwitchStuck;
        return;
      }
      if (!remaining) {
        stop();
        step = true;
        if (seeking)
          error = Error::SeekTimeout;
      }
    }
  }
  volatile int32_t releaseDistance = 0;
};
struct Hardware : Critical {
  virtual ~Hardware() {}
  virtual bool setMask(uint32_t) = 0;
  virtual uint32_t timeMs() const = 0;
  virtual void permit(bool) = 0;
  virtual void event(const char *) = 0;
};
enum class State : uint8_t {
  Idle,
  HomeResetBack,
  HomeResetSeek,
  HomeResetRelease,
  HomeResetLatch,
  HomeScanBack,
  HomeScanSeek,
  HomeScanRelease,
  HomeScanLatch,
  HomeScanZero,
  ToRear,
  ResetDown,
  ResetDwell,
  ResetUp,
  AtStation,
  Cooldown,
  Lift,
  Transfer,
  Release,
  Park,
  CoilTest,
  Jog,
  Fault
};
class Controller {
public:
  Hardware &hw;
  Axis scan, reset;
  Inputs in;
  State state = State::Idle;
  volatile Error pending = Error::None;
  volatile bool armed = false;
  volatile bool homed = false;
  volatile bool scanReferenced = false;
  bool confirmed = false, frameReady = false, afterClearWrite = false;
  uint8_t frame[75] = {};
  int station = 0;
  volatile uint32_t mask = 0, coilSince = 0;
  uint32_t stamp = 0, cooldown = cfg::startupCooldownMs, lastOff = 0;
  volatile uint32_t armedAt = 0;
  volatile uint32_t heartbeat = 0;
  explicit Controller(Hardware &h) : hw(h) {
    scan.ppm = cfg::scanPPM;
    reset.ppm = cfg::resetPPM;
  }
  bool idle() const { return state == State::Idle; }
  bool load(const uint8_t *bytes) {
    if (!idle() || pending != Error::None)
      return false;
    frameReady = false;
    for (int r = 0; r < cfg::rows; ++r) {
      if (cfg::activeRow(r)) continue;
      for (int c = 0; c < cfg::cols; ++c) {
        const int bit = r * cfg::cols + c;
        if (bytes[bit / 8] & (1u << (bit % 8))) return false;
      }
    }
    memcpy(frame, bytes, 75);
    frameReady = true;
    return true;
  }
  void emergency(Error e) {
    Guard guard(hw);
    armed = homed = false;
    scanReferenced = false;
    if (pending == Error::None)
      pending = e;
    scan.stop();
    reset.stop();
    hw.permit(false);
  }
  void interrupt(uint32_t now, const Inputs &inputs) {
    // STEP is a one-tick event, including disarmed/power-settling ticks.
    scan.step = reset.step = false;
    in = inputs;
    if (!armed)
      return;
    if (!in.estop)
      emergency(Error::Estop);
    else if (!in.cover)
      emergency(Error::Cover);
    else if ((in.front && in.rear) || (in.top && in.bottom))
      emergency(Error::ContradictoryLimits);
    else if (uint32_t(now - heartbeat) > cfg::heartbeatTimeoutMs)
      emergency(Error::Heartbeat);
    else if (mask && uint32_t(now - coilSince) > cfg::maxCoilMs)
      emergency(Error::CoilLease);
    else if ((scan.busy || mask) && !in.top)
      emergency(Error::ResetNotUp);
    if (pending != Error::None)
      return;
    if (uint32_t(now - armedAt) < cfg::powerSettleMs)
      return;
    if (scanReferenced && scan.busy) {
      const int32_t next = scan.position + scan.direction;
      if (next < cfg::scanRear || next > cfg::scanHomeTrip) {
        emergency(Error::Travel);
        return;
      }
    }
    scan.tick(scan.direction > 0 ? in.front : in.rear,
              scan.direction > 0 ? in.rear : in.front, true, now);
    reset.tick(reset.direction > 0 ? in.top : in.bottom,
               reset.direction > 0 ? in.bottom : in.top, false, now);
    if (scan.error != Error::None)
      emergency(scan.error);
    if (reset.error != Error::None)
      emergency(reset.error);
  }
  bool arm(uint32_t) {
    if (armed || pending != Error::None || !confirmed || !idle())
      return false;
    // Force OFF/readback in the board adapter while the load gate is still LOW.
    if (!hw.setMask(0)) {
      emergency(Error::Bus);
      return false;
    }
    Guard guard(hw);
    if (armed || pending != Error::None || !in.cover || !in.estop ||
        (in.front && in.rear) || (in.top && in.bottom))
      return false;
    heartbeat = armedAt = hw.timeMs();
    armed = true;
    hw.permit(
        true); // EN and gate published together, never re-enabled in command().
    return true;
  }
  void disarm() { emergency(Error::Stop); }
  bool canClear() const {
    return !armed && !scan.busy && !reset.busy &&
           (state == State::Idle || state == State::Fault);
  }
  bool clearFault() {
    if (!canClear())
      return false;
    hw.permit(false);
    if (!hw.setMask(0)) {
      emergency(Error::Bus);
      return false;
    }
    {
      Guard guard(hw);
      if (!in.cover || !in.estop || (in.front && in.rear) ||
          (in.top && in.bottom))
        return false;
      homed = false;
      scanReferenced = false;
      mask = 0;
      scan.error = reset.error = Error::None;
      pending = Error::None;
      state = State::Idle;
    }
    hw.event("CLEARED; ARM THEN HOME");
    return true;
  }
  bool readMode() {
    if (!idle() || pending != Error::None || mask || scan.busy || reset.busy)
      return false;
    {
      Guard guard(hw);
      armed = homed = false;
      scanReferenced = false;
      scan.stop();
      reset.stop();
      hw.permit(false);
    }
    if (!hw.setMask(0)) {
      emergency(Error::Bus);
      return false;
    }
    hw.event("READ READY; POWER DISABLED; ARM AND HOME BEFORE NEXT WRITE");
    return true;
  }
  bool home() {
    if (!armed || pending != Error::None || !idle())
      return false;
    homed = false;
    scanReferenced = false;
    if (in.top) {
      moveReset(-cfg::resetPPM, 1);
      state = State::HomeResetBack;
    } else {
      moveReset(14 * cfg::resetPPM, cfg::seekSpeed, true);
      state = State::HomeResetSeek;
    }
    return true;
  }
  bool start(bool write) {
    if (!armed || pending != Error::None || !homed || !idle() ||
        (write && !frameReady) || !in.top)
      return false;
    afterClearWrite = write;
    moveScan(cfg::scanRear - scan.position, cfg::scanSpeed);
    state = State::ToRear;
    return true;
  }
  bool jog(bool isScan, int32_t steps) {
    if (!armed || pending != Error::None || !idle() || !steps)
      return false;
    float ppm = float(isScan ? cfg::scanPPM : cfg::resetPPM);
    if (absSteps(steps) > int32_t(ppm * .5f))
      return false;
    if (isScan && !in.top) {
      return false;
    }
    homed = false;
    if (!(isScan ? moveScan(steps, .5f) : moveReset(steps, .5f)))
      return false;
    state = State::Jog;
    return true;
  }
  bool coilTest(uint8_t index, uint32_t ms, uint32_t now) {
    if (!armed || pending != Error::None || !idle() || !in.top ||
        uint32_t(now - armedAt) < cfg::powerSettleMs || index >= 20 || ms < 1 ||
        ms > 100 || uint32_t(now - lastOff) < cooldown)
      return false;
    if (!coils(1UL << index, now)) {
      return false;
    }
    stamp = hw.timeMs();
    testMs = ms;
    state = State::CoilTest;
    return true;
  }
  uint32_t stationMask() const {
    int32_t q = cfg::firstWrite + station * cfg::writePitch;
    uint32_t m = 0;
    for (int b = 0; b < 4; b++) {
      int32_t numerator = -cfg::scanPPM * 1223 / 10 + cfg::scanPPM * 40 * b -
                          q - cfg::scanPPM * 5;
      if (numerator % cfg::writePitch) {
        continue;
      }
      int row = numerator / cfg::writePitch;
      if (!cfg::activeRow(row))
        continue;
      for (int col = b; col < 20; col += 4) {
        int bit = row * 20 + col;
        if (frame[bit / 8] & (1u << (bit % 8)))
          m |= 1UL << col;
      }
    }
    return m;
  }
  void poll(uint32_t now) {
    heartbeat = now;
    if (pending != Error::None) {
      if (state != State::Fault) {
        armed = homed = false;
        scanReferenced = false;
        hw.permit(false);
        // Keep the worst-case cooldown even across STOP/X/ARM recovery.
        if (mask) {
          lastOff = hw.timeMs();
          cooldown = cfg::startupCooldownMs;
        }
        mask = 0;
        hw.setMask(0);
        state = State::Fault;
        hw.event("FAULT");
      }
      return;
    }
    if (!armed)
      return;
    if ((state == State::ToRear || state == State::AtStation ||
         state == State::Cooldown || state == State::Lift ||
         state == State::Transfer || state == State::Release ||
         state == State::Park) &&
        !in.top) {
      emergency(Error::ResetNotUp);
      return;
    }
    switch (state) {
    case State::HomeResetBack:
      if (!reset.busy) {
        if (in.top)
          emergency(Error::SwitchStuck);
        else {
          moveReset(14 * cfg::resetPPM, 1, true);
          state = State::HomeResetSeek;
        }
      }
      break;
    case State::HomeResetSeek:
      if (seekDone(reset, in.top, now)) {
        {
          moveReset(-cfg::resetPPM, 1);
          state = State::HomeResetRelease;
        }
      }
      break;
    case State::HomeResetRelease:
      if (!reset.busy) {
        if (in.top)
          emergency(Error::SwitchStuck);
        else {
          moveReset(int32_t(cfg::resetPPM * 1.2f), .5f, true);
          state = State::HomeResetLatch;
        }
      }
      break;
    case State::HomeResetLatch:
      if (seekDone(reset, in.top, now)) {
        {
          reset.position = 0;
          beginScanHome();
        }
      }
      break;
    case State::HomeScanBack:
      if (!scan.busy) {
        if (in.front)
          emergency(Error::SwitchStuck);
        else {
          moveScan(cfg::scanHomeSearch, 1, true);
          state = State::HomeScanSeek;
        }
      }
      break;
    case State::HomeScanSeek:
      if (seekDone(scan, in.front, now)) {
        {
          moveScan(-cfg::scanPPM, 1);
          state = State::HomeScanRelease;
        }
      }
      break;
    case State::HomeScanRelease:
      if (!scan.busy) {
        if (in.front)
          emergency(Error::SwitchStuck);
        else {
          moveScan(int32_t(cfg::scanPPM * 1.2f), .5f, true);
          state = State::HomeScanLatch;
        }
      }
      break;
    case State::HomeScanLatch:
      if (seekDone(scan, in.front, now)) {
        {
          scan.position = cfg::scanHomeTrip;
          scanReferenced = true;
          moveScan(-cfg::scanHomeTrip, 1);
          state = State::HomeScanZero;
        }
      }
      break;
    case State::HomeScanZero:
      if (!scan.busy) {
        if (in.front)
          emergency(Error::SwitchStuck);
        else {
          complete("HOME OK", true);
        }
      }
      break;
    case State::ToRear:
      if (!scan.busy) {
        moveReset(cfg::resetBottom - cfg::resetSeekOvertravel, cfg::resetSpeed,
                  true);
        state = State::ResetDown;
      }
      break;
    case State::ResetDown:
      if (seekDoneAt(reset, in.bottom, now, cfg::resetBottom)) {
        {
          reset.position = cfg::resetBottom;
          stamp = now;
          state = State::ResetDwell;
        }
      }
      break;
    case State::ResetDwell:
      if (uint32_t(now - stamp) >= 80) {
        moveReset(-cfg::resetBottom + cfg::resetSeekOvertravel, cfg::resetSpeed,
                  true);
        state = State::ResetUp;
      }
      break;
    case State::ResetUp:
      if (seekDoneAt(reset, in.top, now, 0)) {
        {
          reset.position = 0;
          if (afterClearWrite) {
            station = 0;
            nextStation();
          } else {
            moveScan(-scan.position, cfg::scanSpeed);
            state = State::Park;
          }
        }
      }
      break;
    case State::AtStation:
      if (!scan.busy) {
        stamp = now;
        state = State::Cooldown;
      }
      break;
    case State::Cooldown:
      if (uint32_t(now - stamp) >= 20 && uint32_t(now - lastOff) >= cooldown) {
        uint32_t m = stationMask();
        if (!m) {
          finishStation();
          break;
        }
        if (coils(m, now)) {
          stamp = hw.timeMs();
          state = State::Lift;
        }
      }
      break;
    case State::Lift:
      if (uint32_t(now - stamp) >= cfg::liftMs) {
        moveScan(cfg::transfer, cfg::transferSpeed);
        state = State::Transfer;
      }
      break;
    case State::Transfer:
      if (!scan.busy && coils(0, now)) {
        stamp = hw.timeMs();
        state = State::Release;
      }
      break;
    case State::Release:
      if (uint32_t(now - stamp) >= cfg::releaseMs)
        finishStation();
      break;
    case State::Park:
      if (!scan.busy) {
        complete(afterClearWrite ? "WRITE OK" : "CLEAR OK");
      }
      break;
    case State::CoilTest:
      if (uint32_t(now - stamp) >= testMs && coils(0, now)) {
        complete("COIL OK");
      }
      break;
    case State::Jog:
      if (!scan.busy && !reset.busy) {
        complete("JOG OK; HOME REQUIRED");
      }
      break;
    default:
      break;
    }
  }

private:
  void complete(const char *message, bool homeReference = false) {
    {
      Guard guard(hw);
      if (!armed || pending != Error::None || scan.busy || reset.busy || mask)
        return;
      if (homeReference)
        homed = true;
      state = State::Idle;
    }
    hw.event(message);
  }
  uint32_t testMs = 0;
  static int32_t absSteps(int32_t n) { return n < 0 ? -n : n; }
  bool moveReset(int32_t d, float v, bool seek = false) {
    Guard guard(hw);
    if (!armed || pending != Error::None || reset.busy)
      return false;
    reset.start(d, v, seek);
    return true;
  }
  bool moveScan(int32_t d, float v, bool seek = false) {
    Guard guard(hw);
    if (!armed || pending != Error::None || scan.busy)
      return false;
    if (scanReferenced && (scan.position + d < cfg::scanRear ||
                           scan.position + d > cfg::scanHomeTrip)) return false;
    scan.start(d, v, seek);
    return true;
  }
  bool seekDone(Axis &axis, bool target, uint32_t now) {
    if (axis.busy)
      return false;
    if (!axis.hit) {
      emergency(Error::SeekTimeout);
      return false;
    }
    if (target) {
      if (!axis.stableTracking) {
        axis.stableTracking = true;
        axis.stableSince = now;
      }
      if (uint32_t(now - axis.stableSince) >= cfg::switchStableMs)
        return true;
    } else
      axis.stableTracking = false;
    if (uint32_t(now - axis.hitAt) >= cfg::switchSettleTimeoutMs)
      emergency(Error::SwitchUnstable);
    return false;
  }
  bool seekDoneAt(Axis &axis, bool target, uint32_t now, int32_t expected) {
    // A broken NC switch wire also reads active. During a referenced 12 mm
    // stroke, never mistake an early active edge for reaching the endpoint.
    if (!axis.busy && axis.hit &&
        (axis.position < expected - cfg::resetEndpointTolerance ||
         axis.position > expected + cfg::resetEndpointTolerance)) {
      emergency(Error::SwitchPosition);
      return false;
    }
    return seekDone(axis, target, now);
  }
  void beginScanHome() {
    if (in.front) {
      moveScan(-cfg::scanPPM, 1);
      state = State::HomeScanBack;
    } else {
      moveScan(cfg::scanHomeSearch, 1, true);
      state = State::HomeScanSeek;
    }
  }
  void nextStation() {
    int32_t q = cfg::firstWrite + station * cfg::writePitch;
    if (q < cfg::scanRear || q > 0) {
      emergency(Error::Travel);
      return;
    }
    moveScan(q - scan.position, cfg::scanSpeed);
    state = State::AtStation;
  }
  void finishStation() {
    if (++station < cfg::stations)
      nextStation();
    else {
      moveScan(-scan.position, cfg::scanSpeed);
      state = State::Park;
    }
  }
  bool coils(uint32_t m, uint32_t now) {
    int count = 0;
    for (int i = 0; i < 20; i++)
      if (m & (1UL << i))
        count++;
    if (count > cfg::maxCoils) {
      emergency(Error::CoilLease);
      return false;
    }
    if (m) {
      Guard guard(hw);
      if (!armed || pending != Error::None || !in.top)
        return false;
      coilSince = now;
      mask = m;
    }
    if (!hw.setMask(m)) {
      emergency(Error::Bus);
      return false;
    }
    if (pending != Error::None) {
      hw.permit(false);
      return false;
    }
    if (!m && mask) {
      lastOff = hw.timeMs();
      cooldown = uint32_t(lastOff - coilSince) * cfg::coilOffMultiplier;
      mask = 0;
    }
    return true;
  }
};
} // namespace tactile
