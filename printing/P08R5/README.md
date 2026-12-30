**English** · [简体中文](00_先读_打印数量与装配测试.md)

# P08 R5 · Solenoid pusher and clamp

[Print guide](../README.md) · [Trial plates](../trials/) · [Counts and orientation](04_图纸与装配说明/01_打印数量与朝向.png) · [Exploded view](04_图纸与装配说明/02_夹体与螺母连接分解图.png)

Mount the LSD-0730B with the spring and fork pointing down. The opposite end drives the pin. The two-piece R5 clamp grips the existing hex nut. Leave the factory locking nut in place. Verify one channel, then a bank of five, before fitting all 20.

## Print one set first

| Trial plate | Contents | Estimated print time |
| --- | --- | --- |
| P08 single channel | A body and B cap | 22 min 44 s |
| J08 and J11 | 3 mm gauge and 1 mm shim | 8 min 9 s |
| J10 | Fixture base and stop cover | 2 h 5 min 31 s |

Use the saved P2S project, 0.4 mm nozzle and PLA. A and B use 0.16 mm layers, four walls, solid infill and five top and bottom layers. A points up with bed-only supports. B lies flat without supports. The gauges use 0.20 mm layers and solid infill. J10 uses 0.20 mm layers, four walls and 35% gyroid. Inspect each plate in the slicer.

Remove support through the clamp opening, keeping the 2 mm stem intact. Clear both nut passages. Check the 9.5 mm stem above the shoulder and measure both gauges. Keep the original hex opening and shoulder dimensions.

## Fit the clamp

1. Disconnect the battery. Label the bank and column of one solenoid. Remove its old P08 and transverse pin. Leave the existing 5.5 mm across-flats nut in place.
2. Insert two standard M2 nuts into A from the back, fully seated. The new opening measures 5.7 mm across flats. Point B away from the P12 backplate and turn the clamp by up to ±30° to align the flats.
3. Place J11 between the nut top and the cavity roof to set a 1 mm gap. Engage the flats. Fit two M2 × 10 socket-head screws with heads at most 3.8 mm across and 2 mm high. Tighten alternately, keeping a visible split. The initial gap is 0.4 mm.
4. Withdraw J11. Grip the thick body and check for axial slip or rotation. A loose, cracked or mismatched clamp needs correction before batch printing.

## Check the stroke with power disconnected

Follow the [single-channel drawing](04_图纸与装配说明/03_单路试装与3mm校准.png). Join the J10 base and cover with two M3 × 12–20 screws and nuts. The flange sits behind the base and the opening sits over the solenoid. Loosely install the original two M3 × 6 screws. Let the spring return naturally with the pusher through the opening.

Use J08 to set the gap between the shoulder and stop to 3 mm, tighten the mount evenly and remove the gauge. The tip should project by about 3.5 mm. Push up gently on the lower fork until the shoulder reaches the stop. Release and repeat 20 times. Verify free return, a stable clamp and at least 1.5 mm clearance below the fork. Nominal clearance above P35 is about 2 mm.

Use a P01 pin with the matched [P05 R4S](../P05/README.md). Lift 3 mm, transfer 1.7 mm along the strip and withdraw the pusher. Look for a retained height near 2.6 mm and a free drop on return to the entry. Keep the pin board clear of the actuator during the initial electrical direction check. Follow the [power and interlock checks](../../LOCAL400.en.md) and record the actual motion, force and heating.

## Install the remaining channels

After the first pair passes, print one of each `19_MORE` plate. The final 20 pairs require 40 M2 × 10 screws, 40 ordinary M2 nuts and the existing 40 M3 × 6 mount screws. Keep the original P12, P13 and P14 mounting faces. Refit one bank at a time, with the lower fork free of the old transverse pin. Route the leads to the side and down with a slack bend, clear of the pin, spring and fork.

Align five stems with the P13 holes. Set each shoulder gap with J08, remove the gauges and check each return 20 times. Inspect the [lower clearance](04_图纸与装配说明/04_整机高度与下部避让.png) at P14, P35 and the base throughout travel. A nominal 4 mm shift from the old CAD position is only a starting reference.

CAD sampled 100 combinations of channels and angles. Estimated minimum lateral and rear clearances were 1.02 and 0.55 mm. The design reaches the stop at 3.0 mm. Actual clamp retention, stroke direction, temperature and loaded life still require measurements.
