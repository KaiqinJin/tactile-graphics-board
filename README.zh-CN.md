**简体中文** · [English](README.md)

# 触见 · 可刷新触觉图形板

**让学生用手指沿着图形的边界走一圈。** 在几何课上，语音能说出“十字的两条线互相垂直”，视障学生还需要知道两条线在哪里相交、各自延伸多远。触见尝试把这些空间关系写成一组凸起的触点。老师切换题目时，可以复位原来的触针，在同一块板上写入下一幅图。

![装配中的原型，左侧是控制器与电磁铁，右侧是带黄色触针的滑动针板](photos/prototype.jpg)

*装配记录 · 左侧为写入机构与控制板，右侧为导轨和针板。照片拍摄时两部分分开放置。*

[原理与实例](docs/design.zh-CN.md) · [技术报告 PDF](docs/design.pdf) · [控制器与上位机](controller_local400/README.zh-CN.md) · [打印清单](printing/README.zh-CN.md) · [装配图纸](drawings/README.zh-CN.md) · [接线与通道](electronics/README.zh-CN.md) · [实物照片](photos/README.zh-CN.md)

[English design overview](docs/design.en.md) · [中文版导轨方案](00_先读_400导轨局部显示方案.md)

## 20 只电磁铁怎样写出 400 个点

针板下方有四排电磁铁，每排五只。针板沿导轨移动时，同一只电磁铁会依次对准不同位置的针。控制器在每个工位选择需要顶起的针，保持机构让已写入的针留在高位。写完后机构停止，供人触读。换图时，复位横梁将针压回初始位置。

| 从图案到触点 | 具体做法 |
| --- | --- |
| 选图 | 电脑读取 20 × 20 的黑白点阵。先用边框、十字或方向图检查坐标。 |
| 传输 | Python 将图案打包成 75 字节，末 25 字节填零。STM32 检查帧校验和停用区。 |
| 写入 | 固件将有效点分配到 44 个扫描工位，三块 M122 按通道控制 20 只电磁铁。 |
| 触读与换图 | 完成写入后进入 READ，撤销动力许可。下一幅图需要重新使能、回零和复位。 |

机械针板有 20 列 × 30 行，点距 5 mm。**当前用 400 mm 导轨，固定启用前 20 行，共 400 点**。第 0 行靠近有效区后侧。下图给出针板朝向与停用区域。

![有效触点和停用区的机械位置](图示/02_有效400点与停用区域.png)

## 先从哪里看

| 目标 | 文件 |
| --- | --- |
| 理解设计取舍 | [技术报告](docs/design.pdf) · [400 mm 导轨方案](00_先读_400导轨局部显示方案.md) |
| 查零件编号、数量和打印方向 | [打印说明](printing/README.zh-CN.md) · [零件表](printing/parts.csv) · [STL 模型](printing/STL/) · [3MF 排盘](printing/plates/) |
| 找安装孔位、螺钉和前后方向 | [装配图索引](drawings/README.zh-CN.md) · [STEP 参考装配](hardware/) · [沿用件清单](01_本次物料与沿用清单.csv) |
| 检查电磁铁与控制板 | [布线图](electronics/README.zh-CN.md) · [20 路通道表](electronics/channels.csv) |
| 修改控制程序 | [STM32 入口](controller_local400/src/main.cpp) · [状态机](controller_local400/include/core.h) · [Python 发送器](controller_local400/tools/send_pattern.py) |
| 检查调试进度 | [验证记录](controller_local400/VALIDATION.md) · [现场验收表](02_现场验收记录_待填写.csv) |

## 在电脑上看一个图案

从仓库根目录执行下面的命令。第一条进入工程，第二条运行主机测试，最后一条把十字图案打印到终端。全程可离线运行。

```sh
cd controller_local400
python -m unittest discover -s tests -p "test*.py"
python -c "import json, pathlib; g=json.loads(pathlib.Path('examples/cross_20x20.json').read_text()); print('\n'.join(''.join('#' if v else '.' for v in row) for row in g))"
```

每个 `#` 对应一个目标凸点，`.` 表示低位。[六组示例](controller_local400/examples/README.zh-CN.md)同时提供 JSON 与二进制帧。实体方向以非对称的 `orientation` 图案核对。

固件面向 **NUCLEO-F446RE**。使用 PlatformIO 打开 `controller_local400`，在该目录运行 `pio run -e nucleo_f446re`。串口参数为 115200、8N1。首次调试时断开动力电池，仅连接主控 USB。依次发送 `PING 12345`、`S`，分别核对 `PONG 12345` 和 `profile=LOCAL400 active=20x20`。诊断命令见[控制器说明](controller_local400/README.zh-CN.md)。

## 实物细节

| 四排电磁铁与线束 | 导轨下方的配合位置 |
| --- | --- |
| ![20 路写入组件](photos/actuators.jpg) | ![支架与推头的间隙](photos/clearance.jpg) |

## 样机进度

针板、导轨和四组写入组件已有实物。V17 Rev 1 已编译、烧录并通过读回校验。软件测试覆盖点位映射、通信和异常停机。实机串口回包仍待排查，三块 M122 同时通信、带载刷新、触针保持与复位、温升和连续运行仍需实测。现有 CanMV 示例负责传输已确认的点阵，图像识别和课堂使用效果有待验证。

技术报告记录 V17 设计阶段的方案。后续装机资料采用 P05 R4S、P08 R5、P56 和 M122 固定件 R2。较早图纸与新版发生冲突时，按[打印版本表](printing/README.zh-CN.md)和[导轨方案](00_先读_400导轨局部显示方案.md)查对应零件。
