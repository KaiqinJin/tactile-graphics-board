**English** · [简体中文](README.zh-CN.md)

# 3D printing guide

[Project home](../README.md) · [Parts and quantities](parts.en.csv) · [Individual STL files](STL/) · [Production plates](plates/) · [Fit tests](trials/) · [STEP files](../hardware/STEP/)

Find a part by its P number. Use a 3MF project to keep plate layout and print settings, or an STL to slice a single part. Count each finished item once. The supplied plates use a Bambu Lab P2S, a 0.4 mm nozzle and PLA at 100% scale. Keep their orientation. Check bed size, support placement, material and the layer preview if changing printers.

## Which parts to print

| Revision | Quantity | First check |
| --- | --- | --- |
| P01, P02, P03 | 600 physical holes, 400 active | Match the [active window](../图示/02_有效400点与停用区域.png). Leave unused positions empty or verify each pin stays down. |
| [P05 R4S](P05/README.md) | 1A, 1B, 2A and 2B, one each | Print the B and A entry samples first. Check retention, release and sliding resistance. Use a matched set. |
| [P08 R5](P08R5/README.md) | 20 bodies and 20 caps | Validate one assembly first. Keep bed supports for A and place B flat. |
| [P56](../图示/03_P56后限位支架与P49.png) | 1 | Relocate the rear P49 on the 400 mm rail version. |
| [P57 R2 and P58 R2](M122固定件/README.md) | 3 stands and 12 retainers | Print each [M122 plate](M122/) once. Use one stand and four retainers per module. |

## Count the plates once

The [seven production projects](plates/) cover **45 parts**. Plates 01 and 02 each hold 20 pieces. Plates 03–06 hold one P05 piece each. Plate 07 holds P56. The separate M122 projects contain 15 mounting pieces. P57 and P58 replace P37 under the M122 modules. Check the [parts table](parts.en.csv) for the frame, pin guides and transmission.

For the first P08, use [the single-channel plate and gauges](trials/). If the pair passes, count it toward the 20 sets and print the two `19_MORE` plates once each. This replaces plates 01 and 02. J08, J10, J11 and the P05 TEST_ONLY pieces are fitting tools. If the board binds during hand travel, check rail alignment, clearance below the pin board and the P05 entry.

The [reference STEP assembly](../hardware/ASSEMBLY_LOCAL400_REFERENCE_DO_NOT_PRINT.step) shows how the rails and limits fit together. Print the individual components listed in the table. Detailed instructions cover [pin retention](P05/README.md), [single-channel testing](P08R5/README.md) and [mounting the M122 boards](M122固定件/README.md).
