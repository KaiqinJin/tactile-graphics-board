**简体中文** · [English](README.md)

# 触觉图形板 LOCAL400 V17 Rev 1

[项目首页](../README.zh-CN.md) · [验证记录](VALIDATION.md) · [图案示例](examples/README.zh-CN.md)

本工程专用于400mm导轨的20列×20行固定窗口，目标板NUCLEO-F446RE。
请先阅读上一级的[400 导轨局部显示方案](../00_先读_400导轨局部显示方案.md)，完成后限位/止挡前移50mm和物理验收，再运行。未完成实机调试。

VS Code打开本文件所在目录，PlatformIO环境nucleo_f446re，执行Build。工程父路径使用英文。
platformio.ini固定平台、框架和工具链版本；编译产物在firmware。

- include/config.h：225mm工作行程、44工位、活动行0..19；微步条件见总说明。
- include/core.h：回零、复位、写入、点动、软限位、故障和冷却状态机。
- src/main.cpp：板级引脚、急停许可、M122 I2C及USB/UART串口协议。
- tools/send_pattern.py：PC发送器，依赖pyserial。支持20×20 JSON；75字节数据体末25字节必须为0。
- examples：六组图案和方向测试文件。
- tests：原生状态机及板级适配测试、Python主机测试。
- firmware/BUILD_INFO.json：编译源码/固件SHA256；不是实机验收报告。

状态S必须含v=17.0 profile=LOCAL400 active=20x20 q_min=-225 q_max=0。
本修订额外返回 `rev=1`。启动时串口先报告状态，SDA 或 SCL 持续为低时跳过 I²C 初始化或访问。
调试时断开动力电池，仅以 USB 给主控供电。串口用 115200 波特率，未使能时整行发送 `I2C` 加换行。
回复分别标出 SDA、SCL 的电平和 A 0x45、B 0x46、C 0x47 的固件寄存器读取结果。
`OK` 表示对应地址回应，`NO_REPLY` 表示读取失败，`SKIPPED` 表示有信号线为低，未发起读取。
`I2C` 仅用于诊断，完整的输出全关读回仍由 `X` 完成。
会话确认改为CONFIRM LOCAL400；旧CONFIRM V16无效。正常写入需明确ARM、H；发送器不自动解锁或回零。写入成功进入READ后动力关闭，下次需重新ARM、H。
75字节协议保持原30×20布局，最后10行不参与刷新。无效帧被拒绝后旧帧也失效。
不安装K230可以用PC串口完成演示；canmv_link_example.py只是可选串口辅助，不代表已经实现AI识别。

测试命令：

```
python -m unittest discover -s tests -p "test*.py" -v
tests\run_tests.cmd
pio run -e nucleo_f446re
```

原生C++脚本依赖本机VS2022 Community C++工具链。仅编译测试，不连接或上传板卡。
首次构建由 PlatformIO 生成 .pio 缓存。
