**English** · [简体中文](00_打印数量与装配说明.md)

# M122 mounting hardware · P57 R2 and P58 R2

[Print guide](../README.md) · [Two 3MF plates](../M122/) · [Assembly view](03_装配说明/02_单模块装配分解图.png) · [Tray layout](03_装配说明/04_三模块托盘俯视布局.png)

Each module uses one P57 stand and four identical P58 retainers. Keep P10 and remove P37 from these mounting positions. The module sits component side up with the green terminals above the tray and the long headers below.

## Print and collect fasteners

| Item | Quantity | Specification |
| --- | --- | --- |
| P57 | 3 | Base down, 0.20 mm layers, four walls, 35% gyroid. One plate takes about 6 h 14 min. |
| P58 | 12 | Flat face down, 0.16 mm layers, four walls, solid infill. One plate takes about 49 min. |
| Retainer screws | 12 | M3 × 16 preferred, head diameter up to 6.5 mm. Use a flat bearing face. |
| Stand screws | 6 | M3 × 10, two per stand |
| Standard M3 nuts | 18 | 5.5 mm across flats, about 2.4 mm thick. Twelve in posts and six below P10. |

Print each plate once at 100% scale with PLA, a 0.4 mm nozzle and the original P2S orientation. Remove the brims. Preserve the module screws and long headers.

## Fit the three boards

1. Disconnect the power. Check the stand for warp, cracks, debris and intact locating pegs. Load one nut through the outside slot in each tall post. Start a screw through each P58 to capture the nut.
2. Keep the small feet down and the long tongues facing the module. Loosen each screw about two turns, lift the retainer 1 mm and swing it 90° toward the stand centerline. See the [insertion sequence](03_装配说明/03_压片开启与放入顺序.png).
3. With access below P10, orient the rear stands lengthwise at (−40, −240) and (40, −240) mm. Turn the front stand 90° at (0, −170) mm. The rear pairs of holes run front to back, the front pair left to right. Each pair is 40 mm apart.
4. Insert two M3 × 10 screws per stand from above. Hold the nuts below P10 and tighten evenly. A 4 mm base, 3 mm tray and 2.4 mm nut leave about 0.6 mm of thread beyond the nut.
5. Seat the four corners on the short feet and the two open holes on the locating pegs. Face the rear-left headers left, rear-right headers right and front headers toward the solenoids.
6. Swing the tongues back over the case edge. Tighten until stable, respecting the nominal 0.2 mm clearance. Check that the PCB lies flat and that screws and headers clear the base.
7. Seat the connectors before securing the harness. Use the tie slots for strain relief and leave room to unplug each connector.

The 56 × 75 × 33 mm stand has 15 mm feet. The nominal pin clearance above the base is 8.5 mm, with about 3 mm below the modeled plug at P10. Check actual cable bends and plug fit. The CAD study covered three positions and 84 retainer poses. Check retention, heat and carriage travel on the prototype. [Channel map](../../electronics/README.md)
