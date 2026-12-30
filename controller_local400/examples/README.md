**English** · [简体中文](README.zh-CN.md)

# LOCAL400 example patterns

Each JSON grid has 20 rows and 20 columns. Row 0 is at Y = 5 mm toward the rear of the active area. Row 19 is at Y = 100 mm. Each binary file contains the 75-byte payload. The sender supplies the header and CRC. The final 25 bytes are zero.

| Pattern | What to look for |
| --- | --- |
| [blank](blank_20x20.json) | All pins low |
| [orientation](orientation_20x20.json) | Short bar on the left of row 0, seven points along column 0, one isolated point at row 15, column 16 |
| [cross](cross_20x20.json) | Row 10 and column 10 intersect at a single dot |
| [border](border_20x20.json) | The four edges of the active area |
| [checker](checker_20x20.json) | Alternating high and low pins |
| [all](all_20x20.json) | All 400 active positions, reserved for the last stage of testing |

Start with sparse pins after mechanical and electrical checks. Keep the 200 inactive positions clear. The old 600-point full pattern exceeds this profile.
