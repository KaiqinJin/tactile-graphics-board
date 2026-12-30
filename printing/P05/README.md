**English** · [简体中文](00_先读_数量与打印顺序.md)

# P05 R4S · Pin retention plates

[Print guide](../README.md) · [Orientation](05_图示/01_本次四件与打印方向.png) · [Test entry](05_图示/03_试片方向与试针入口.png) · [Assembly and 22 fasteners](05_图示/04_P05_R4S装机_前后上下和22颗螺丝.png)

Print one **B_ENTRY** coupon, then one **A_ENTRY** from [trials](../trials/). Inspect the short supports and retaining surface before using a real P01 pin. Once the coupons pass, print one of each plate 03–06 from [plates](../plates/). Match 1A with 1B and 2A with 2B. Older raised bases can overlap the R4S membrane.

| Piece | Bed face | Dimensions in mm | Infill | Estimated time |
| --- | --- | --- | --- | --- |
| 1A | Flat face | 126 × 224.85 × 5.2 | 35% gyroid | 7 h 34 min |
| 1B | Membrane | 126 × 224.85 × 3.4 | 100% | 5 h 5 min |
| 2A | Flat face | 126 × 224.85 × 5.2 | 35% gyroid | 7 h 34 min |
| 2B | Membrane | 126 × 224.85 × 3.4 | 100% | 7 h 25 min |
| A / B coupons | Same as matching part | 40 × 50 × 5.2 / 3.4 | As above | 35 / 27 min |

## Why the underside changed

The new [short supports](05_图示/02_长细筋与短支承的区别.png) are 8 mm long at 10 mm pitch, separated by 2 mm gaps. They grow from a continuous 0.8 mm membrane. Local 0.4 and 0.8 mm features leave space for the 3.8 mm pin head on a 5 mm grid. The throat is 2.6 mm wide. The paired stack is 8.6 mm high. A has a datum at Z = −22.0 mm and B has a working surface at Z = −21.2 mm.

## Print and fit

Use a textured PEI plate, PLA, a 0.4 mm nozzle and the original 100% orientation. Use 0.20 mm layers, Arachne, three walls, five top and bottom layers and no supports. A has a 4 mm outer skirt. B prints directly on the membrane. The preset uses 220 °C nozzle, 55 °C bed and auxiliary fan off. Check first-layer adhesion, especially on B. Stop and correct lifting or broken lines before continuing.

1. Remove the skirt, turn A into its working position and place B on top. Align the fastener and pusher holes without shims. Tighten the side fasteners lightly.
2. Hold a P01 vertically at the open entry, broad head down. Push it up about 3 mm from below with a smooth rod under 3.3 mm in diameter. Keep it raised and slide it 1.7 mm along the retaining strip. The pin should stay about 2.6 mm high when the rod withdraws.
3. Return the pin to the entry and check that it drops. Inspect for scraping, binding and broken supports. Repeat along each full-length channel and across the seam.
4. Align the two sections with the designed 0.15 mm seam. Fit the 22 M3 × 12 small-head 90° countersunk screws loosely, check the guides for steps or warping and tighten evenly. [Part identification](05_图示/06_P05四片实物辨认_上下和前后.png) · [Layer order](05_图示/05_整机分层_针板P05导轨与电磁铁.png)

CAD checks covered 2,500 pin poses and retention in 20 columns. The six offline slices used no supports. The longest estimated unsupported segment was about 3.88 mm, or 1.89 mm on the first retention layer under its separate overlap criterion. Actual friction, print quality and durability need physical checks.
