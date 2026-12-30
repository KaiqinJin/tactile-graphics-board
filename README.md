**English** · [简体中文](README.zh-CN.md)

# Touch & See · Refreshable Tactile Graphics Board

**Touch & See (触见)** is a prototype for blind and low-vision students to explore geometry by touch. A teacher can load a new diagram on the same pin board between exercises. With a raised cross, for example, students can trace each arm, locate the intersection and compare distances from the center.

![Two halves of the prototype before assembly. The controller and four actuator banks are on the left. The sliding pin board with yellow pin tips is on the right.](photos/prototype.jpg)

*Prototype before final assembly. The sliding pin board passes over the four banks of solenoids.*

[How it works](docs/design.en.md) · [Firmware & Python](controller_local400/) · [3D printing](printing/) · [Assembly drawings](drawings/) · [Wiring](electronics/) · [Photos](photos/)

## How 20 solenoids address 400 dots

The board moves over four staggered banks of five solenoids. Each solenoid can reach several pins as the board travels. A pusher lifts a pin, the board shifts it onto a retaining surface, and the pusher retracts. The pin stays raised for reading. A reset bar pushes the pins down before the next diagram.

| Stage | What happens |
| --- | --- |
| Choose a diagram | The host reads a 20 × 20 binary grid. A cross or a border makes a simple first example. |
| Send the frame | Python packs the grid into 75 bytes. The STM32 checks the checksum and requires the last 25 bytes to be zero. |
| Write the pattern | The firmware maps the active dots to 44 scan positions and selects the coils through three M122 modules. |
| Read by touch | The controller enters `READ` and withdraws the power permit. Before writing again, the operator must arm and home the mechanism. |

The physical plate has **20 columns × 30 rows** at 5 mm pitch. The 400 mm rails give this revision a **20 × 20 active window**. Row 0 is at the rear of the active area. The diagram shows the active and unused rows.

![The 400 active positions and the 200 reserved positions on the full pin plate](图示/02_有效400点与停用区域.png)

## Try a pattern without hardware

Run these commands from the repository root with Python 3. They run the host tests and print a cross in your terminal. Each `#` represents a raised pin and each `.` a lowered pin.

```sh
cd controller_local400
python -m unittest discover -s tests -p "test*.py"
python -c "import json, pathlib; g=json.loads(pathlib.Path('examples/cross_20x20.json').read_text()); print('\n'.join(''.join('#' if v else '.' for v in row) for row in g))"
```

[Six example patterns](controller_local400/examples/) include JSON grids and matching binary payloads. The asymmetric orientation pattern helps you tell front from back.

## Build and explore

| Task | Start here |
| --- | --- |
| Understand the design | [Design overview](docs/design.en.md) · [Technical report in Chinese](docs/design.pdf) · [400 mm rail guide](LOCAL400.en.md) |
| Print the parts | [Print order and revisions](printing/README.md) · [Parts list](printing/parts.en.csv) · [STL](printing/STL/) · [3MF plates](printing/plates/) |
| Assemble the mechanism | [Illustrated assembly index](drawings/README.md) · [STEP references](hardware/) · [Materials](materials.en.csv) |
| Identify the wiring | [Controller and drivers](electronics/README.md) · [All 20 channels](electronics/channels.en.csv) |
| Work on the software | [STM32 entry point](controller_local400/src/main.cpp) · [State machine](controller_local400/include/core.h) · [Python sender](controller_local400/tools/send_pattern.py) |
| Check progress | [Validation results](controller_local400/VALIDATION.en.md) · [Commissioning checklist](acceptance.en.csv) |

The target is **NUCLEO-F446RE**. Build from `controller_local400` with `pio run -e nucleo_f446re`. For the initial serial check, disconnect the drive battery and power only the controller over USB. At 115200 baud, 8N1, send `PING 12345` and then `S`, one line at a time. Look for `PONG 12345` and `profile=LOCAL400 active=20x20`. See the [controller guide](controller_local400/README.md) for diagnostics.

## Inside the prototype

| Four banks of five solenoids | Clearance below the rail |
| --- | --- |
| ![Solenoid pushers and wiring during assembly](photos/actuators.jpg) | ![Outer pusher under a rail bracket](photos/clearance.jpg) |

## What has been verified

The pin board, rails and four actuator banks have been assembled as subassemblies. V17 Rev 1 compiled and passed ST-LINK flash verification. Software tests cover coordinate mapping, communications and fault handling.

**Hardware commissioning is in progress.** USB serial replies still need troubleshooting. The three M122 modules must respond together before testing loaded refreshes, pin retention, reset, temperature rise and continuous operation. The CanMV example sends a reviewed grid. Image recognition and classroom learning outcomes remain open research questions.

The V17 report describes the design at the time it was written. For the current build, follow the [print guide](printing/README.md) for P05 R4S, P08 R5 and the R2 module mounts, and the [LOCAL400 guide](LOCAL400.en.md) for P56 and rail placement.
