# AWG_OSC Windows PC 模拟器

在 Windows 上以 800×480 桌面窗口运行与 MCU 完全相同的仪器 GUI（示波器 / 信号发生器 / LCR 表）。
鼠标代替触摸；FPGA 硬件后端替换为模拟后端（合成波形 + 假测量值）。

核心原则：**`User_UI/` 与 `lvgl-release-v9.0/` 与固件共享同一份源码，一行不改。**
PC 与 MCU 的一致性由此保证，也是将来"电脑操作同步控制 MCU"的基础。

## 构建

依赖：完整的 MinGW-w64 GCC（需带 Windows 导入库 libgdi32.a 等；MSVC 不支持——
`UI_MODULE_REGISTER` 依赖 `__attribute__((constructor))`）+ CMake + Ninja。

```powershell
# 在仓库根目录执行。若 PATH 里的 gcc 就是完整 MinGW，可省略 -DCMAKE_C_COMPILER
cmake -S Simulator -B Simulator/build -G Ninja -DCMAKE_BUILD_TYPE=Debug `
      -DCMAKE_C_COMPILER="D:/project/LVGL/LVGL_test/mingw64/bin/gcc.exe"
cmake --build Simulator/build -j

# 运行
Simulator\build\AWG_OSC_Simulator.exe
```

> 注意：`D:\MINGW\mingw64` 的 GCC 13.1 安装不完整（缺 libgdi32.a 等系统导入库，
> 链接必失败），所以显式指定了上面那份完整的 GCC 14.2。

## 目录结构

```
Simulator/
├── CMakeLists.txt        独立 CMake 工程（与固件构建完全无关）
├── lv_conf.h             PC 版 LVGL 配置（渲染相关设置与 MCU 版逐项一致）
├── main_pc.c             入口：Windows GDI 显示 + 鼠标 + ui_kernel 调度
├── mock/
│   └── ui_mock_backend.c 模拟仪器后端（替代 bridge/ui_fpga_backend.c）
└── compat/
    ├── pthread.h/.c      SRWLOCK 实现的 pthread mutex（ui_sync.h 需要）
    ├── fpga_axil.h       空壳类型（ui_fpga_backend.h 解析所需）
    └── tx_api.h          空壳 ULONG（同上）
```

## 与 MCU 版的平台差异（也是全部差异）

| 环节 | MCU | PC 模拟器 |
|------|-----|-----------|
| 显示 | LTDC + DMA2D + HyperRAM framebuffer | LVGL 原生 Windows GDI 驱动 (`LV_USE_WINDOWS`) |
| 输入 | 电容触摸 (I2C) | 鼠标（同一 pointer indev 语义） |
| tick | TIM3 1 kHz → `lv_tick_inc` | `GetTickCount()`（lv_init 自动接） |
| 调度 | ThreadX GUI 线程 | 主循环 `lv_timer_handler()` + `Sleep` |
| 后端 | `ui_fpga_backend.c`（SPI→FPGA，ThreadX 线程） | `ui_mock_backend.c`（lv_timer，5 ms） |
| LVGL 堆 | 自定义 TLSF over HyperRAM (`LV_STDLIB_CUSTOM`) | `LV_STDLIB_CLIB`（malloc） |
| SIMD | Helium MVE via Arm-2D | 纯 C 软件渲染 |

`Simulator/lv_conf.h` 中颜色深度 (RGB565)、字体子集、widget 集、主题、刷新周期
均与 `LVGL/lv_conf.h` 保持一致，改 MCU 配置时请同步核对这份。

## mock 后端行为

`mock/ui_mock_backend.c` 复刻了 `bridge/ui_fpga_backend.c` 的命令语义
（参数校验 → `ui_backend_cmd_ack/reject` → `ui_backend_data_set_*` 回写）：

- **OSC**：RUN 模式每 ~33 ms 生成一帧相位滚动的合成波形（CH1 双音正弦、
  CH2 方波，8-bit 采样走同一条 `osc_data` 双缓冲 commit 路径）；SINGLE/AUTO/
  CLEAR/STOP 语义与硬件一致。
- **AWG**：频率（四舍五入到整数 Hz，与硬件一致）/Vpp/偏置/波形/通道开关校验后回写。
- **LCR**：功能选择、测试条件回写；使能时每 200 ms 产出一组缓慢漂移的假测量值。
- 波形区左上角显示 `FPGA v0x53494D00`（"SIM"），提示当前为模拟身份。

## 后台控制入口（LCR 测量注入）

模拟器提供两个从外部实时设置 LCR 测量结果的入口，共用同一条注入通路
（`control/lcr_inject.c`，互斥保护；实际数据层写入统一发生在 LVGL 线程的
mock timer 里）：

### 1. TCP 文本命令服务器（127.0.0.1:5001）

行协议（一行命令 → 一行响应），可用 `Simulator/tools/sim_ctl.py`、netcat
或任何脚本语言直连：

| 命令 | 响应 | 说明 |
|------|------|------|
| `PING` | `PONG` | 连通性检查 |
| `LCR:SET primary=47e-9 q=8.8 esr=0.5` | `OK` | SI 基本单位（F/H/Ohm/deg)，字段可部分给出；隐含冻结漂移，UI 精确显示所设值 |
| `LCR:DRIFT ON\|OFF` | `OK` | 围绕当前基线开/关小幅漂移 |
| `LCR:GET` | `primary=... q=... ... drift=OFF mode=MANUAL` | 返回 UI 当前显示值（SI）+ 注入状态 |

```powershell
python Simulator\tools\sim_ctl.py ping
python Simulator\tools\sim_ctl.py set --primary 47e-9 --q 8.8 --esr 0.5
python Simulator\tools\sim_ctl.py drift on
python Simulator\tools\sim_ctl.py get
python Simulator\tools\sim_ctl.py raw "LCR:SET theta=-45"
```

注意：数据层的 primary 存的是显示基准单位（C 页 nF、L 页 mH——见
`common/ui_conf.h` 的 `UI_UNIT_BASE_*`），协议层统一说 SI，换算由
`lcr_inject_primary_si_to_display()` 按当前 LCR 功能自动完成。

### 2. GUI 调试面板（第二个窗口 "Simulator Control - LCR Inject"）

六个数值框（SI 单位，支持物理键盘和屏上数字键盘输入）+ Apply（注入并冻结
漂移）+ Drift 开关 + 底部实时回显 UI 当前显示值。关闭面板窗口不影响主窗口，
本次运行内不会重开。

模式语义：启动为 AUTO（内置基线 + 漂移，与无控制入口时行为一致）；任一次
SET/Apply 后进入 MANUAL（显示注入值）；MANUAL 下 `LCR:DRIFT ON` 围绕注入
基线漂移。

## 将来接 MCU 同步

`mock_process_command()` 是所有 UI 命令的唯一 dispatch 点。将来把每条 pop 出的
命令序列化后经 TCP/WiFi（可复用 LuaConsole 的 Ai-WB2 通道）发给 MCU、由 MCU 端
注入它自己的 `ui_backend_cmd` 队列，即可实现 PC→MCU 同步操控，UI 层零改动。
控制服务器的行协议与 LuaConsole→MCU 通道同构，也可整体搬到真机上。

## 已知坑（PC 侧）

- LVGL 的内建 sprintf（`LV_USE_STDLIB_SPRINTF = BUILTIN`，与 MCU 一致）**不支持
  `%g`**——给 `lv_label_set_text_fmt` 传 `%g` 会错位 va_list 直接崩溃。需要 `%g`
  时先用 libc `snprintf` 格式化到栈缓冲，再 `lv_label_set_text`。
