# HostUI 指令清单

AWG_OSC 上位机远程控制与显示软件的常用命令速查。详细说明见 [README.md](README.md)。

## 构建与运行

```powershell
# 配置（仓库根目录执行；PATH 里 gcc 已是完整 MinGW 时可省略 -DCMAKE_C_COMPILER）
cmake -S HostUI -B HostUI/build -G Ninja -DCMAKE_BUILD_TYPE=Debug `
      -DCMAKE_C_COMPILER="D:/project/LVGL/LVGL_test/mingw64/bin/gcc.exe"

# 编译
cmake --build HostUI/build -j

# 运行
HostUI\build\AWG_OSC_HostUI.exe
```

> `D:\MINGW\mingw64` 的 GCC 13.1 安装不完整（缺 libgdi32.a 等导入库，链接必失败），
> 故显式指定完整的 GCC 14.2。

## 本地调试注入（操纵本地 mock 的 LCR 显示）

`tools/sim_ctl.py` → TCP 127.0.0.1:5001。注意：这是调试本地 mock 的工具，
**不触碰远程设备**。

```powershell
python HostUI\tools\sim_ctl.py ping                                    # 连通检查 → PONG
python HostUI\tools\sim_ctl.py get                                     # 读回当前显示值(SI)+模式
python HostUI\tools\sim_ctl.py set --primary 47e-9 --q 8.8 --esr 0.5   # 注入(自动冻结漂移)
python HostUI\tools\sim_ctl.py set --theta -45                         # 部分字段(其余保持)
python HostUI\tools\sim_ctl.py drift on                               # 围绕基线恢复漂移
python HostUI\tools\sim_ctl.py drift off                              # 冻结
python HostUI\tools\sim_ctl.py raw "LCR:SET z=159.2"                  # 直发原始协议行
```

字段：`--primary --q --d --esr --z --theta`（SI 基本单位 F/H/Ohm/deg）。

### 底层行协议（127.0.0.1:5001，可用 netcat 直连）

| 命令 | 响应 |
|------|------|
| `PING` | `PONG` |
| `LCR:SET primary=47e-9 q=8.8 esr=0.5` | `OK` / `ERR ...` |
| `LCR:DRIFT ON` \| `LCR:DRIFT OFF` | `OK` |
| `LCR:GET` | `primary=... q=... ... drift=OFF mode=MANUAL` |

## 远程控制真机/假设备（RC 协议，已实装）

在电脑上操作 UI 直接控制设备、显示真机数据。连接后进入 REMOTE 模式，断线
自动回落 LOCAL（mock）并后台重连。

```powershell
# 启动时连接真机（host[:port]，端口默认 5000）
HostUI\build\AWG_OSC_HostUI.exe --remote 192.168.1.105:5000

# 无硬件端到端联调：起 RC 假设备，再连它
python HostUI\tools\fake_device.py --verbose         # 终端会打印收发的 RC 行
HostUI\build\AWG_OSC_HostUI.exe --remote 127.0.0.1:5000

# 运行时连接/断开：控制面板窗口顶部 Remote 区（host 输入框 + Connect 按钮 + 状态标签）

# 真机通道连通冒烟（PING/STATUS）
python HostUI\tools\remote_smoke.py --host 192.168.1.105
```

### RC 行协议（设备端 `BSP/AiWB2/aiwb2_rc.c`，一行请求 → 一行响应）

```
RC:CMD d=<domain> t=<type> ch=<ch> p=<param> f=<f32> i=<i32> u=<u32> [timeout=<ms>]
    → OK CMD seq=.. state=acked actual=.. code=..   | ERR CMD state=rejected|timeout ..
RC:GET LCR        → OK LCR ver=.. primary=.. value=.. q=.. d=.. esr=.. z=.. theta=.. ...
RC:GET OSC        → OK OSC run=.. acq=.. tscale=.. ...
RC:GET OSCCH <ch> → OK OSCCH ch=.. en=.. wave=.. vscale=.. ...
RC:GET MEAS <ch>  → OK MEAS ch=.. freq=.. min=.. max=.. ...
RC:GET AWG <ch>   → OK AWG ch=.. freq=.. vpp=.. offset=.. wave=.. en=..
RC:GET INFO       → OK INFO fpga=0x.. ver=0x.. status=.. clk=..
RC:LCRSET primary=.. q=.. d=.. esr=.. z=.. theta=..  → OK LCRSET
    （host→device 写 LCR 测量值：真机屏幕直接显示所写值；primary 用显示单位 nF/mH/Ohm）
```

### 向真机写 LCR 读数

调试面板（"HostUI Debug - LCR Inject"）的 **Apply** 按钮在 **REMOTE 模式**下会把六个字段
经 `RC:LCRSET` 写入**真机**（真机 LCD 同步显示，回读随之刷新）；**LOCAL 模式**下仍是注入
本地 mock。Primary 输入按 SI（F/H/Ohm），发送时按当前档位自动换算为显示单位。

字段即 `ui_backend_cmd_t` 的原始枚举/数值（两端共享头文件）。HostUI 侧序列化在
[remote/remote_backend.c](remote/remote_backend.c)，连接层在
[remote/remote_link.c](remote/remote_link.c)。完整协议与语义见
[docs/WIFI_LUA_SERVICE.md](../docs/WIFI_LUA_SERVICE.md) 及 [README.md](README.md)
能力矩阵。波形回传（C4）为双端缺口，暂未实装。

## Git

```powershell
# 本 PowerShell 不支持 &&，命令分开或用 ;
git add HostUI/
git commit -m "..."
```
