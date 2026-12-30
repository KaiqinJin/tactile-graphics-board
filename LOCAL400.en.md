**English** · [简体中文](00_先读_400导轨局部显示方案.md)

# LOCAL400 · 400 mm rails and the 20 × 20 window

[Home](README.md) · [Material list](materials.en.csv) · [Acceptance sheet](acceptance.en.csv) · [Controller](controller_local400/README.md)

Use the V17 firmware and Python sender together. The design retains two MGN12H carriages per rail, 110 mm between carriage centers, and the original pin pitch.

| Feature | Original | LOCAL400 |
| --- | --- | --- |
| Rail length | 450 mm | 400 mm, front flush, 50 mm clear at rear |
| Working coordinate q | −275 to 0 mm | −225 to 0 mm |
| Active area | 20 × 30 | 20 × 20, row indices 0–19 |
| Reset | −275 mm | −225 mm with the original reset platen and columns |
| First write | −272.3 mm | −222.3 mm |
| Scan | 54 stations | 44 stations, 5 mm pitch and +1.7 mm transfer |
| Rear limit and hard stop | Original position | Both 50 mm toward the front on P56 |
| Confirmation | CONFIRM V16 | CONFIRM LOCAL400 |
| Frame | 75 bytes | Same 75 bytes with the last 25 zeroed |

Keep the original P01/P02/P03/P09, P17, P21/P22, P23–P25 and reset drive. Use the matched P05 R4S set. See [current print revisions](printing/README.md) for P08 and the M122 mounts.

## 1. Align both rails with power disconnected

![Rail ends aligned at the machine front with the rear switch moved forward](图示/01_400导轨与后限位安装位置.png)

The front is at the top of the drawing. Align the fronts of both rails with the fronts of the 450 mm 2020 extrusions. Leave the entire 50 mm gap at the rear. Keep the carriages on the rails.

P17 expects 16 holes per rail on 25 mm centers, with 12.5 mm from either end to the first hole center. Measured from the frame rear, the first and last centers are 62.5 and 437.5 mm. Use 16 M3 × 18 screws and matching M3 T-nuts per rail. Leave the last two rear P17 positions vacant. Measure the actual end offset before fitting. A different offset requires a revised fit check.

The modeled MGN12H carriage measures 45.4 × 27 mm, with 13 mm assembled height and a 20 × 20 mm M3 hole pattern. Measure the carriage and check P09 contact and screw depth. Use M3 × 6 for the standard carriage positions and M3 × 10 at the belt arm. Start loose and align both rails by hand.

## 2. Install the P56 rear bracket

[STL](printing/STL/P56_LOCAL400_rear_limit_bracket.stl) · [STEP](hardware/P56_LOCAL400_rear_limit_bracket.step) · [Plate 07](printing/plates/07_P56后限位支架_1件_打印1次.3mf) · [Reference assembly for inspection](hardware/ASSEMBLY_LOCAL400_REFERENCE_DO_NOT_PRINT.step)

Print one 29 × 44 × 24 mm bracket with its inner mounting face on the bed. The PLA preset uses 0.20 mm layers, four walls, five top and bottom layers and 40% infill.

![P56 on the right extrusion carrying the P49 switch and stop](图示/03_P56后限位支架与P49.png)

Seat P56 against the outside of the right extrusion, platform up. Measure forward from the rear frame end. Its edges are at 138 and 182 mm, the center at 160 mm. The side M5 holes lie at 143 and 177 mm, halfway up the extrusion. Fit two M5 × 10 screws, two 1 mm washers and two matching T-nuts. Verify clamping depth.

Insert two ordinary M3 nuts in the top recesses. Secure P49 with two original M3 × 6 screws at 154 and 166 mm. Move the rear switch and M3 × 20 stop forward together by 50 mm. Retain the rear lever orientation. Lock the stop with two M3 nuts so its flat end meets the separate P21 pad. The switch lever must stay clear of the mechanical stopping load.

## 3. Verify manual travel and switch order

With the belt disconnected or drive unpowered and the reset platen raised, slowly slide the pin board between q = 0 and −225 mm for ten round trips. Check P05, P08, P13, screw heads, P56 and the harness at all positions. The coordinate q is measured relative to the front working origin.

| Position | Switch trip | Hard stop | Nominal carriage clearance at working endpoint |
| --- | --- | --- | --- |
| Front | +0.3 mm | +0.5 mm | 12.3 mm |
| Rear | −225.3 mm | −225.5 mm | 7.3 mm |

The model gives 6.8 mm clearance at the rear stop. Measure actual clearance and verify each normally closed limit opens before stop contact. The designed separation is only 0.2 mm. Verify switch repeatability, overtravel and bracket flex. Both switches should remain closed at the working endpoints.

## 4. Check pins and reset coverage

[Active area drawing](图示/02_有效400点与停用区域.png). Row 0 is at Y = 5 mm, row 19 at Y = 100 mm. Pin centers span 95 × 95 mm. Leave the last ten rows empty or verify every inactive pin is down and free to move. Zero bits alone cannot physically lower a stuck pin.

At q = −225 mm the active centers lie at Y = −220 to −125 mm and X = −47.5 to +47.5 mm. The 124 mm wide platen covers Y = −285 to −110 mm, including the 1.9 mm head radius. Check the 12 mm reset stroke, switches, shafts, screw, bearings and collars. With motors uncoupled, lower the platen by hand over a few active pins and check release before powered reset.

## 5. Check firmware and interfaces

Use the [build instructions](controller_local400/README.md) and [pin definitions](controller_local400/include/pins.h). The default link is ST-LINK USB.

| Function | STM32 pins in the order shown |
| --- | --- |
| Scan step, direction, enable | PA8, PB0, PB1 |
| Reset step, direction, enable | PA9, PB2, PB3 |
| Front, rear, top and bottom limits | PC0, PC1, PC2, PC3 |
| Cover, emergency stop sense, power permit | PC4, PC5, PC6 |
| I²C SDA, SCL | PB9, PB8 |
| UART4 RX, TX | PC11, PC10 |

Normally closed limits connect to ground and trip on opening. Cover and emergency stop inputs are low in the normal state. Scan calibration assumes 200 full steps, 16 microsteps and a 20-tooth GT2 pulley for 80 pulses/mm. Reset assumes 200 steps, 16 microsteps and 2 mm lead for 1,600 pulses/mm. Check the actual driver settings and screw lead.

Verify the actual battery, converter input rating, measured 12 V high-current output, harness, fuses and physical emergency power cut. Keep the 12 V coils off the raw battery. The small 5 V converter is for a different rail. Check lift direction and P08 travel with one isolated channel before engaging the pin board.

## 6. Commission in stages

1. Power only the logic. Read `S` and compare the profile, active window and travel with the table above. Operate each limit switch, cover and emergency stop in turn. Verify `FRTB`, `cover` and `estop` against the physical switches. Correct any mismatch before arming.
2. After the hardware power permit and limits pass, confirm the calibrated setup with `CONFIRM LOCAL400` and then `ARM`. From a known clear position, check scan direction and scale with a single 0.2 mm jog. Limit each jog to 0.5 mm. Verify physical stops before homing.
3. `H` homes the reset axis upward, then finds the front scan switch, backs off, approaches slowly and returns to q = 0. The controller allows up to 227 mm of search travel when homing from an unknown position. The front switch and hard stop protect the actual travel.
4. After homing, check an unloaded `R` cycle. It should reach −225 mm, lower and raise the platen and return to zero. Stop and recalibrate if the switch trips at the working endpoint or fails to trip before the hard stop.
5. Test blank, cross, border, checkerboard and finally the active full pattern. Record orientation, release, heating, carriage margins and cable movement. Verify that opening the cover or using the emergency stop removes permission. Resolve the fault, clear it, arm and home before resuming.

## 7. Send a pattern

Install pyserial and close any other program holding the port. From [controller_local400](controller_local400/), replace COM5 with your ST-LINK port. The first command uploads a frame only. The last two request physical motion and require the completed checks, confirmation, arming and homing above.

```sh
python tools/send_pattern.py --port COM5 --pattern cross
python tools/send_pattern.py --port COM5 --pattern cross --write
python tools/send_pattern.py --port COM5 --frame examples/cross_20x20.json --write
```

The sender checks the firmware profile, attempts `STOP` on a write exception and avoids automatic movement retries. A reboot requires a fresh session. `T` loads a checker pattern, `W` writes, `R` resets the local area and `READ` stops for reading. `STOP` revokes permission. `X` clears faults after stopping and checking interlocks.

The original V17 CAD review included all 400 positions and 50 bracket poses. Simulation covered mapping, rejection of inactive points, limits, restart, cooldown and communication failures. Use the [Rev 1 record](controller_local400/VALIDATION.en.md) and [acceptance sheet](acceptance.en.csv) for the distinction between design calculations and measured results.
