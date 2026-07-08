# AWG_OSC HostUI — 上位机远程控制与显示软件

在 Windows 上以 800×480 桌面窗口运行与 MCU **完全相同**的仪器 GUI（示波器 /
信号发生器 / LCR 表）。定位是**远程控制与显示**：在电脑上操作这套 UI，应当
控制真实设备、显示真实测量（经 Ai-WB2 WiFi 通道）。远程通路当前为占位状态
（见下文"远程控制与读取"），设备离线时由 mock 后端本地回退（合成波形 +
假测量值），因此现在也可作为纯 UI 开发/演示环境使用。

核心原则：**`User_UI/` 与 `lvgl-release-v9.0/` 与固件共享同一份源码，一行不改。**
PC 与 MCU 的 UI 一致性由此保证，也是"电脑操作 = 设备操作"的基础。

## 构建

依赖：完整的 MinGW-w64 GCC（需带 Windows 导入库 libgdi32.a 等；MSVC 不支持——
`UI_MODULE_REGISTER` 依赖 `__attribute__((constructor))`）+ CMake + Ninja。

```powershell
# 在仓库根目录执行。若 PATH 里的 gcc 就是完整 MinGW，可省略 -DCMAKE_C_COMPILER
cmake -S HostUI -B HostUI/build -G Ninja -DCMAKE_BUILD_TYPE=Debug `
      -DCMAKE_C_COMPILER="D:/project/LVGL/LVGL_test/mingw64/bin/gcc.exe"
cmake --build HostUI/build -j

# 运行
HostUI\build\AWG_OSC_HostUI.exe
```

> 注意：`D:\MINGW\mingw64` 的 GCC 13.1 安装不完整（缺 libgdi32.a 等系统导入库，
> 链接必失败），所以显式指定了上面那份完整的 GCC 14.2。

## 目录结构

```
HostUI/
├── CMakeLists.txt        独立 CMake 工程（与固件构建完全无关）
├── lv_conf.h             PC 版 LVGL 配置（渲染相关设置与 MCU 版逐项一致）
├── main_pc.c             入口：Windows GDI 显示 + 鼠标 + ui_kernel 调度
├── mock/
│   └── ui_mock_backend.c 本地回退后端（替代 bridge/ui_fpga_backend.c）
├── remote/               远程设备通路（占位桩，见"远程控制与读取"）
│   ├── remote_link.c     TCP 连接层：connect/心跳/重连（TODO）
│   └── remote_backend.c  命令转发 + 测量回读（TODO）
├── control/              本地调试注入（TCP:5001 服务器 + GUI 面板）
├── tools/
│   ├── sim_ctl.py        本地注入客户端（LCR 假测量）
│   └── remote_smoke.py   真机连通冒烟测试（PING/STATUS/lcr.read）
└── compat/
    ├── pthread.h/.c      SRWLOCK 实现的 pthread mutex（ui_sync.h 需要）
    ├── fpga_axil.h       空壳类型（ui_fpga_backend.h 解析所需）
    └── tx_api.h          空壳 ULONG（同上）
```

## 与 MCU 版的平台差异（也是全部差异）

| 环节 | MCU | HostUI (PC) |
|------|-----|-------------|
| 显示 | LTDC + DMA2D + HyperRAM framebuffer | LVGL 原生 Windows GDI 驱动 (`LV_USE_WINDOWS`) |
| 输入 | 电容触摸 (I2C) | 鼠标（同一 pointer indev 语义） |
| tick | TIM3 1 kHz → `lv_tick_inc` | `GetTickCount()`（lv_init 自动接） |
| 调度 | ThreadX GUI 线程 | 主循环 `lv_timer_handler()` + `Sleep` |
| 后端 | `ui_fpga_backend.c`（SPI→FPGA，ThreadX 线程） | `ui_mock_backend.c`（lv_timer，5 ms）+ `remote/`（RC 远程通路） |
| LVGL 堆 | 自定义 TLSF over HyperRAM (`LV_STDLIB_CUSTOM`) | `LV_STDLIB_CLIB`（malloc） |
| SIMD | Helium MVE via Arm-2D | 纯 C 软件渲染 |

`HostUI/lv_conf.h` 中颜色深度 (RGB565)、字体子集、widget 集、主题、刷新周期
均与 `LVGL/lv_conf.h` 保持一致，改 MCU 配置时请同步核对这份。

## 远程控制与读取（RC 协议，已实装）

通道：MCU 侧 **Ai-WB2 WiFi TCP:5000** 服务（`BSP/AiWB2/aiwb2_lua_service.c`）
上新增的 **RC 行协议**（`BSP/AiWB2/aiwb2_rc.c`），与既有 `PING`/`LUA:*` 共存。
两端共享 `User_UI/bridge/ui_backend_cmd.h`，命令以原始枚举/字段值传输，无需
逐条翻译——**转发一条 UI 命令 = 在设备上按一次按钮**（MCU 收到后注入自身
`ui_backend_cmd` 队列，设备屏幕同步显示）。协议详见 [docs/WIFI_LUA_SERVICE.md](../docs/WIFI_LUA_SERVICE.md)。

数据流：
- **控制（PC→MCU）**：UI 命令 → `remote_backend_forward()` 序列化 `RC:CMD` →
  `remote_link` worker 线程发送 → MCU 提交并等 ack → 单行结果回传 → worker 线程
  调 `ui_backend_cmd_ack/reject`（PC 端锁是 SRWLOCK，跨线程安全）
- **回读（MCU→PC）**：`remote_backend_poll_readings()` 每 200ms 轮询 `RC:GET`
  各分组 → 解析回写 `ui_backend_data_set_*` → 共享 UI 显示真机数据
- **模式**：连接成功→REMOTE；断线自动回落 LOCAL（mock 接管）并后台指数退避
  重连；REMOTE 期间本地 `lcr_inject` 注入被忽略

### 能力矩阵（MCU 侧 vs HostUI 侧）

| # | 功能 | MCU 侧 | HostUI 侧 | 实现位置 |
|---|------|--------|-----------|---------|
| A | 远程连接层：TCP 连接/心跳 PING/断线重连/状态显示 | TCP 服务 | 已实装 | `remote/remote_link.c`（worker 线程） |
| B | 控制方向 PC→MCU：三域全量命令 `RC:CMD` 转发 | `aiwb2_rc.c` 提交+等 ack | 已实装 | `remote_backend_forward()` |
| C1 | LCR 测量读数回读 → 本地数据层驱动显示 | `RC:GET LCR` | 已实装 | `remote_backend_poll_readings()` |
| C2 | OSC 测量值/三域状态同步 | `RC:GET OSC/OSCCH/MEAS/AWG` | 已实装 | 同上 |
| C3 | 设备信息（FPGA 版本/时钟）→ 状态栏 | `RC:GET INFO` | 已实装 | 同上（写 `g_ui_fpga_backend_*`） |
| C4 | **OSC 波形采样读取** | **双端缺口**：无波形导出命令 | **缺失** | 需加 MCU 波形命令 + 二进制分块回传（见下） |
| D | LOCAL/REMOTE 模式切换 + 断线回退 | — | 已实装 | `remote_backend_set_mode()` / `_get_mode()` |

C4 波形回传未做：MCU 侧无导出示波器采样的命令，且 Ai-WB2 传输层限制严
（TX 单包 256B、RX 帧 512B、UART2 115200 约 11.5KB/s）。实装需新增 MCU 波形
导出命令 + 二进制分块协议，建议先把 UART2 提到更高波特率。

### 连接方式

```powershell
# 启动时连接（也可在控制面板 Remote 区运行时连接/断开）
HostUI\build\AWG_OSC_HostUI.exe --remote 192.168.1.105:5000

# 无硬件端到端联调：先起假设备，再连它
python HostUI\tools\fake_device.py --verbose
HostUI\build\AWG_OSC_HostUI.exe --remote 127.0.0.1:5000

# 真机通道连通冒烟（PING/STATUS）
python HostUI\tools\remote_smoke.py --host 192.168.1.105
```

## mock 后端行为（LOCAL 模式 / 离线回退）

`mock/ui_mock_backend.c` 复刻了 `bridge/ui_fpga_backend.c` 的命令语义
（参数校验 → `ui_backend_cmd_ack/reject` → `ui_backend_data_set_*` 回写）：

- **OSC**：RUN 模式每 ~33 ms 生成一帧相位滚动的合成波形（CH1 双音正弦、
  CH2 方波，8-bit 采样走同一条 `osc_data` 双缓冲 commit 路径）；SINGLE/AUTO/
  CLEAR/STOP 语义与硬件一致。
- **AWG**：频率（四舍五入到整数 Hz，与硬件一致）/Vpp/偏置/波形/通道开关校验后回写。
- **LCR**：功能选择、测试条件回写；使能时每 200 ms 产出一组缓慢漂移的假测量值。
- 波形区左上角显示 `FPGA v0x53494D00`（"SIM"），提示当前为本地模拟身份。

## LCR 测量注入（本地 mock + 真机写入）

HostUI 提供从外部实时设置 LCR 显示值的入口。行为随模式不同：

- **LOCAL 模式（离线）**：注入到**本地 mock**（`control/lcr_inject.c`，互斥保护，
  写入发生在 LVGL 线程的 mock timer），用于纯 UI 开发/演示。
- **REMOTE 模式（已连真机）**：GUI 面板的 **Apply** 改为经 `RC:LCRSET` 把读数
  **写入真机数据层**，真机 LCD 同步显示，回读随即刷新（见"远程控制与读取"）。
  下面的本地 TCP:5001 命令（`sim_ctl.py`）始终只作用于本地 mock。

本地注入通路（TCP:5001，始终本地）：

### 1. TCP 文本命令服务器（127.0.0.1:5001）

行协议（一行命令 → 一行响应），可用 `HostUI/tools/sim_ctl.py`、netcat
或任何脚本语言直连：

| 命令 | 响应 | 说明 |
|------|------|------|
| `PING` | `PONG` | 连通性检查 |
| `LCR:SET primary=47e-9 q=8.8 esr=0.5` | `OK` | SI 基本单位（F/H/Ohm/deg)，字段可部分给出；隐含冻结漂移，UI 精确显示所设值 |
| `LCR:DRIFT ON\|OFF` | `OK` | 围绕当前基线开/关小幅漂移 |
| `LCR:GET` | `primary=... q=... ... drift=OFF mode=MANUAL` | 返回 UI 当前显示值（SI）+ 注入状态 |

```powershell
python HostUI\tools\sim_ctl.py ping
python HostUI\tools\sim_ctl.py set --primary 47e-9 --q 8.8 --esr 0.5
python HostUI\tools\sim_ctl.py drift on
python HostUI\tools\sim_ctl.py get
python HostUI\tools\sim_ctl.py raw "LCR:SET theta=-45"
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

## 已知坑（PC 侧）

- LVGL 的内建 sprintf（`LV_USE_STDLIB_SPRINTF = BUILTIN`，与 MCU 一致）**不支持
  `%g`**——给 `lv_label_set_text_fmt` 传 `%g` 会错位 va_list 直接崩溃。需要 `%g`
  时先用 libc `snprintf` 格式化到栈缓冲，再 `lv_label_set_text`。
