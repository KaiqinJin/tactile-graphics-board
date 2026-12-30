**English** · [简体中文](README.zh-CN.md)

# LOCAL400 controller · V17 Rev 1

[Project home](../README.md) · [Mechanical setup](../LOCAL400.en.md) · [Validation](VALIDATION.en.md) · [Example patterns](examples/)

This PlatformIO project targets the **NUCLEO-F446RE** and the 20 × 20 window on 400 mm rails. Move the rear limit and stop forward by 50 mm and complete the [mechanical checks](../acceptance.en.csv) before enabling motion.

## Build and test

Open this directory in VS Code with PlatformIO. Use a checkout path containing only ASCII characters so the ARM linker can write its map file. [platformio.ini](platformio.ini) pins the build dependencies. Run the following commands from this directory.

```sh
python -m unittest discover -s tests -p "test*.py" -v
pio run -e nucleo_f446re
```

On Windows, run `tests\run_tests.cmd` for the native C++ suites. The script uses the Visual Studio 2022 Community C++ tools. Once dependencies are installed, the build and simulated tests can run offline. PlatformIO creates its own local `.pio` cache.

| File | Purpose |
| --- | --- |
| [config.h](include/config.h) | Scan travel of 225 mm, 44 stations, active rows 0–19 and step calibration |
| [core.h](include/core.h) | Homing, reset, write, jogging, travel limits, faults and cooldown |
| [main.cpp](src/main.cpp) | Motion permit, emergency stop, I²C diagnostics and serial commands |
| [send_pattern.py](tools/send_pattern.py) | PC sender using pyserial. Reads 20 × 20 JSON or 75-byte payloads. |
| [canmv_link_example.py](tools/canmv_link_example.py) | Optional K230 UART helper for a prepared grid |
| [BUILD_INFO.json](firmware/BUILD_INFO.json) | SHA-256 digests of the build inputs and firmware files |

## Check the USB connection

Disconnect the drive battery and power the controller through ST-LINK USB. Use 115200 baud, 8N1, with a newline after each command. Keep the machine disarmed.

| Command | Expected result |
| --- | --- |
| `PING 12345` | `PONG 12345` |
| `S` | Look for `v=17.0 profile=LOCAL400 active=20x20 q_min=-225 q_max=0` and `rev=1`. |
| `I2C` | Read SDA and SCL levels plus the firmware register at A (0x45), B (0x46) and C (0x47) when the driver logic is connected. |

Rev 1 reports serial status before bus access. A line held low causes the controller to skip bus initialization or transfers. Each address reports `OK`, `NO_REPLY` or `SKIPPED`. The `X` command performs the separate all-outputs-off readback as part of fault clearing. See [wiring](../electronics/README.md).

## Sending a pattern

Install pyserial with `python -m pip install pyserial`. The protocol preserves the original 30 × 20 frame. The last 25 bytes must be zero. Rejection invalidates the previous frame too. The sender leaves confirmation, arming and homing to the operator. Use [the commissioning sequence](../LOCAL400.en.md) before requesting motion. Successful writing enters `READ` and drops the power permit. Arm and home again for the next write.
