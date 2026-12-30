#pragma once
#include <stdint.h>
namespace cfg {
constexpr int32_t scanPPM = 80, resetPPM = 1600;
constexpr int32_t scanRear = -225 * scanPPM, scanHomeTrip = scanPPM * 3 / 10;
constexpr int32_t resetBottom = -12 * resetPPM;
// A referenced reset stroke may hit only within 0.1 mm of its calibrated end.
// Initial homing starts at an unknown position and uses separate release/latch
// checks.
constexpr int32_t resetSeekOvertravel = resetPPM / 10,
                  resetEndpointTolerance = resetPPM / 10;
constexpr int activeRowBegin = 0, activeRowEnd = 20;
constexpr int32_t scanHomeSearch = 227 * scanPPM;
constexpr int32_t firstWrite = -scanPPM * 2223 / 10, writePitch = scanPPM * 5,
                  transfer = scanPPM * 17 / 10;
constexpr int stations = 44, cols = 20, rows = 30, frameBytes = 75;
constexpr float scanSpeed = 8, transferSpeed = 2, resetSpeed = 1, seekSpeed = 1;
constexpr uint32_t liftMs = 50, releaseMs = 50, maxCoilMs = 1500;
constexpr uint32_t coilOffMultiplier =
    4; // <=20% nominal duty with automatic cooldown
constexpr uint8_t maxCoils = 20;
constexpr uint8_t addresses[3] = {0x45, 0x46, 0x47};
// 0=ST-LINK USB commissioning; 1=UART4 K230 standalone deployment.
constexpr uint8_t defaultControlPort = 0;
static_assert(defaultControlPort <= 1, "control port must be USB0 or AUX1");
constexpr uint32_t tickHz = 10000, heartbeatTimeoutMs = 100;
constexpr uint32_t powerSettleMs = 100, switchStableMs = 10,
                   switchSettleTimeoutMs = 100;
constexpr uint32_t startupCooldownMs = maxCoilMs * coilOffMultiplier;
static_assert(transfer < writePitch, "transfer must be less than pitch");
static_assert(scanPPM > 0 && resetPPM > 0 && scanPPM % 10 == 0 &&
                  resetPPM % 10 == 0,
              "calibration must represent0.1mm exactly");
static_assert(resetEndpointTolerance <= resetSeekOvertravel &&
                  resetSeekOvertravel < resetPPM / 5,
              "reset endpoint window must stay inside mechanical overtravel");
static_assert(scanSpeed > 0 && scanSpeed <= 8 && transferSpeed > 0 &&
                  transferSpeed <= 2 && resetSpeed > 0 && resetSpeed <= 2 &&
                  seekSpeed > 0 && seekSpeed <= 1,
              "initial validated command speed range exceeded");
static_assert(scanSpeed * scanPPM < tickHz / 3 &&
                  resetSpeed * resetPPM < tickHz / 3 &&
                  seekSpeed * resetPPM < tickHz / 3,
              "STEP high/low timing needs a lower speed or faster timer");
static_assert(maxCoils == 20, "Full frame geometry requires up to20 coils; do "
                              "not silently split a station");
static_assert(stations == 44 && cols == 20 && rows == 30 && frameBytes == 75,
              "LOCAL400 geometry and protocol must change together");
static_assert(liftMs > 0 && releaseMs > 0 && maxCoilMs <= 1500 &&
                  coilOffMultiplier >= 4 && switchStableMs > 0,
              "Commissioning timing limits exceeded");
static_assert(activeRowBegin == 0 && activeRowEnd == 20, "LOCAL400 is a fixed 20x20 window");
static_assert(firstWrite >= scanRear && firstWrite + (stations-1)*writePitch + transfer <= 0, "station or transfer outside work travel");
constexpr bool activeRow(int r) { return r >= activeRowBegin && r < activeRowEnd; }
} // namespace cfg
