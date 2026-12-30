**English** · [简体中文](VALIDATION.md)

# LOCAL400 V17 Rev 1 verification

The firmware compiled and passed ST-LINK flash verification. The [build manifest](firmware/BUILD_INFO.json) lists the SHA-256 hashes for source and firmware. Flash readback verifies the program stored on the chip.

| Suite | Result | Coverage |
| --- | --- | --- |
| C++ core | 34,635 assertions passed | Nine motion simulations, travel limits, fault recovery and protocol checks |
| Board adapter | 98 assertions passed | Simulated GPIO, serial, I²C lines held low, bus recovery, missing modules and refusal of diagnostics while armed |
| Python host | 24 tests passed | Mock serial framing, sessions and exceptions |

See [test commands](README.md). The debugger observed the MCU running the serial handler. Stable USB replies, all three M122 boards responding together, and single-pin write and reset remain pending. Use the [commissioning checklist](../acceptance.en.csv) to record measurements. Blank cells indicate pending tests.
