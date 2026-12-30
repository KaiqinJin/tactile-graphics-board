**English** · [简体中文](design.zh-CN.md) · [Full report in Chinese](design.pdf)

# From a diagram to a tactile surface

Imagine a teacher showing a square, then adding a diagonal. A student can follow the outline with a finger and compare where the new line meets the corners. The design goal is to reuse one surface for both diagrams, cutting down on the number of separate raised sheets a teacher needs to prepare.

## A worked example

The [cross](../controller_local400/examples/cross_20x20.json) sets every bit in row 10 and column 10. The two lines share one point, so the grid has 39 raised positions. The computer sends the pattern once. The controller determines which of the 20 pushers can reach each target as the carriage moves.

1. **Prepare the grid.** Review orientation and simplify details that would merge at 5 mm pitch. The host validates 20 rows of 20 binary values.
2. **Map the coordinates.** The four banks are offset along the scan axis. At a given station, each bank covers five columns. The [station calculation](../controller_local400/include/core.h) selects the active row for each bank.
3. **Lift and hold.** The nominal lift is 3 mm. The carriage transfers the lifted pin by 1.7 mm onto P05. The intended retained height is about 2.6 mm. The solenoid can then retract.
4. **Read and reset.** Motion stops for reading. At the reset position the platen covers the active window and pushes pins back down for the next pattern.

## Trace one pin from JSON to the driver

The diagram uses zero-based coordinates. Find row 10, column 10 in the [JSON grid](../controller_local400/examples/cross_20x20.json). This pin is 2.5 mm to the right of the plate centerline at model Y = 55 mm.

| Where to look | Calculation | Result |
| --- | --- | --- |
| [Host packer](../controller_local400/tools/tactile_link.py) | `10 × 20 + 10 = 210` | Byte 26, bit 2. The bit mask is `0x04`. |
| [Mechanical bank](../electronics/channels.en.csv) | `10 % 4 = 2` | Coil 10 is in bank 2, at Y = −42.3 mm. |
| [Scan position](../controller_local400/include/core.h) | `−42.3 − 55 = −97.3 mm` | Station 25, counting from 0 at −222.3 mm in 5 mm steps. |
| [Driver](../controller_local400/include/module_map.h) | `10 % 3 = 1`, `10 // 3 = 3` | Module B, address `0x46`, software channel 3, register `0x23`. |

The distinction between the four mechanical banks and three electronic modules matters when tracing a missing dot. A whole missing column points to a shared pusher or channel. A single missing position also calls for checking that pin’s guide and retaining surface.

## What crosses the serial link

Each payload occupies 75 bytes. The first 50 contain the grid, with the least significant bit first in each byte. The final 25 bytes reserve rows 20–29. The [sender](../controller_local400/tools/tactile_link.py) prefixes `A5 5A 4B` in hexadecimal and appends a one-byte CRC over the payload, giving **79 bytes on the wire**. The [parser](../controller_local400/include/protocol.h) checks the frame before the controller accepts it. Selecting a pattern and writing it are separate operations.

## Why this configuration

| Design choice | Benefit | What to check on the prototype |
| --- | --- | --- |
| Reuse 20 coils at 44 stations | Fewer actuators than a dedicated coil at each active point | Scan time, timing accuracy and coil temperature |
| Keep the original 5 mm pitch | Reuse the existing guide plates with 400 mm rails | Limits, clearances and the 200 inactive positions |
| Retain pins mechanically | A raised pin can stay up after the coil releases | Friction, holding under touch and repeatable release |
| Review a grid before motion | Teachers can examine what the controller will receive | Classroom readability and orientation |

The original [Chinese report](design.pdf) covers the mechanical design, power budget, communication protocol and proposed content processing. The [test record](../controller_local400/VALIDATION.md) distinguishes simulations from observations on hardware. The current software includes a PC sender and a CanMV serial helper. Automatic image interpretation and learning outcomes still need evaluation.
