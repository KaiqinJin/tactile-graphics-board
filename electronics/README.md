**English** · [简体中文](README.zh-CN.md)

# Controller, drivers and solenoids

[Home](../README.md) · [Breadboard connections](01_面包板与三块M122_逐孔接线.png) · [12 V distribution](02_12V分配与电磁铁端子.png) · [Output terminals](03_20只电磁铁_全部OUT通道对应.png) · [Channel coordinates](channels.en.csv)

![Actuator banks and the wiring along both sides of the writing mechanism](../photos/actuators.jpg)

## Find a coil

Four mechanical banks each hold five coils. The controller distributes those coils across three I²C modules. Read the table from left to right in **zero-based software channel order**. For example, coil 7 belongs to module B, channel 2, register `0x22`. Trace the physical output label in the [terminal drawing](03_20只电磁铁_全部OUT通道对应.png) before connecting a lead.

| Module | Address | Coil IDs in channel order |
| --- | --- | --- |
| A | `0x45` | 0, 3, 6, 9, 12, 15, 18 |
| B | `0x46` | 1, 4, 7, 10, 13, 16, 19 |
| C | `0x47` | 2, 5, 8, 11, 14, 17 |

For coil index `i`, select the board by `i % 3`, its channel by `i // 3` and its mechanical bank by `i % 4`. The [firmware configuration](../controller_local400/include/config.h) and [channel mapping](../controller_local400/include/module_map.h) define these assignments. Photos were taken from several angles. Label each wire using the physical coil, board address and connector marking.

[Perfboard front and back](02_洞洞板正反面与双驱动接线.png) · [Single driver socket soldering](04_一只驱动的排母_背面焊点_STEP示例.png)

## Reading the wiring figures

| Drawing label | English | Drawing label | English |
| --- | --- | --- | --- |
| 面包板 | Breadboard | 逐孔接线 | Individual hole assignments |
| 共地 | Common ground | 逻辑供电 | Logic supply |
| 电池 | Battery | 降压器 | Step-down converter |
| 电磁铁 | Solenoid | 通道 | Channel |
| 正面 | Component side | 背面 | Solder side |

## Logic and power

Disconnect USB and the battery before changing wiring. Use the breadboard for logic and route the 12 V solenoid supply through its own distribution wiring. Verify the converter output, coil ratings and polarity on the actual equipment.

| NUCLEO-F446RE | Breadboard connection shared by A, B and C |
| --- | --- |
| GND | Common logic ground |
| 3V3 | Logic supply. Verify the current budget for all three boards |
| D14 / PB9 | SDA |
| D15 / PB8 | SCL |

![Four separate breadboard columns distribute ground, logic supply, SDA and SCL to three M122 modules](01_面包板与三块M122_逐孔接线.png)

## Read the bus status

Check the controller over USB alone first. Once the driver logic has power, a common ground and both signal lines connected, keep actuator power disconnected. Send `I2C` while disarmed. Read the SDA and SCL levels and each board’s reply.

| Reply | Interpretation |
| --- | --- |
| `OK` | The firmware register at that address could be read. |
| `NO_REPLY` | The read failed. Check the address and logic connections. |
| `SKIPPED` | A line was low and the read was skipped. |
| `ERR I2C DISARM FIRST` | The diagnostic requires the controller to be disarmed. |

Record single-coil motion separately on the [acceptance sheet](../acceptance.en.csv).
