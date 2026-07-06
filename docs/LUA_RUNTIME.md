# Lua Runtime

本文档固化 MCU Lua runtime 的当前能力、资源边界、USART1/WiFi 运维入口和仪器自动化 API。实现代码位于 `Appli/LuaEngine/`，官方 Lua 源码位于 `vendor/lua-5.4.8/`。

## 当前状态

- Lua 版本：Lua.org 官方 Lua 5.4.8。
- 运行模型：Lua service 是长期 ThreadX 服务线程；每次 run 创建新的 Lua state，运行结束销毁。
- 脚本来源：默认 `1:/lua/main.lua`；支持 USART1 或 ESP8266 WiFi TCP 上传到 `1:/lua` / `1:/tmp/lua` 后选择运行；保留内置 selftest。
- 安全库：只手动注册 base/table/string/coroutine 和项目 binding；不调用 `luaL_openlibs()`。
- 禁止库：不开放 Lua `io`、`os`、`package`、`debug`。
- 调度边界：Lua 只在 Lua 线程运行，不在 ISR、DMA callback、LVGL timer 中执行。
- 时间层：TIM4 是 Lua runtime 专用 1 ms timebase，当前 APB1 100 MHz 下配置为 `PSC=99`、`ARR=999`。
- 资源：Lua heap 128 KiB，Lua thread stack 8 KiB，Lua shell stack 4 KiB。

## USART1 Shell

USART1 是 CH340 调试口，shell 只调用 Lua service C API，不执行任意 Lua 代码。

```text
help
lua run [path] [timeout=<ms>]
lua put <path.lua> size=<bytes> crc=<hex> [force]
lua roots
lua config
lua autorun on|off|status
lua stop
lua status
lua heap
lua log [tail [n]|clear|stats]
lua history
lua ls [path]
lua cat <path>
lua stat <path>
lua mkdir <path>
lua rm <path>
lua selftest
```

路径规则：
- 脚本根目录固定为 `1:/lua` 和 `1:/tmp/lua`。
- 相对路径默认映射到 `1:/lua`。
- 拒绝 `..`、反斜杠、控制字符、非白名单根目录和非 `.lua` 上传/删除目标。
- `lua put` 使用 size + CRC32 + 分块 ACK；先写 `<target>.part`，校验成功后 rename。
- 单脚本上传上限 32 KiB；默认拒绝覆盖，带 `force` 才覆盖。

## ESP8266 WiFi Lua Service

WiFi Lua service 是 USART1 shell 之外的远程运维入口，使用 ESP8266、USART2 RX DMA、AT parser 和 TCP server transport。它不做 HTTP、不做 Lua REPL、不执行 TCP 即时 Lua 代码；上传脚本必须落盘、CRC32 校验并通过白名单路径检查后，才能用 `LUA:RUN` 选择运行。

启用方式：

```powershell
cmake --preset Debug -DESP8266_LUA_SERVICE=1 -DESP8266_TCP_CONTROL_DEMO=0 -DESP8266_TCP_SERVER_TEST=0 -DESP8266_TCP_TEST_MODE=2 -DESP8266_TCP_TEST_STA_SSID="<ssid>" -DESP8266_TCP_TEST_STA_PASSWORD="<password>"
cmake --build --preset Debug
```

TCP 端口默认 `5000`，首版默认 STA 模式，凭据仍由 CMake 编译期变量提供。基础命令包括：

```text
PING
STATUS
LUA:ROOTS
LUA:RUN <path> [timeout=<ms>]
LUA:STOP
LUA:STATUS
LUA:HISTORY
LUA:LOG TAIL [n]
LUA:LOG CLEAR
LUA:LS [path]
LUA:STAT <path>
LUA:PUT <path.lua> size=<bytes> crc=<hex> [force]
```

PC 上传工具：

```powershell
python tools/lua_wifi_upload.py --host 192.168.1.102 --path 1:/tmp/lua/test.lua --force test.lua
python tools/lua_wifi_upload.py --host 192.168.1.102 --path 1:/lua/main.lua --force --run --timeout-ms 5000 main.lua
```

WiFi 与 USART1 shell 共用 Lua service 状态仲裁。Lua 正在 `LOADING`/`RUNNING` 或已有上传会话时，新的上传/运行请求返回 busy。完整协议和 GDB 变量见 `docs/WIFI_LUA_SERVICE.md`。

## Lua 基础 API

- `print(...)`：输出到 USART1，并写入 Lua log ring。
- `mcu.sleep_ms(ms)`：阻塞 Lua 线程，不阻塞 GUI/backend 线程。
- `mcu.ticks()`：返回 runtime tick。
- `led.set(index, bool)`、`led.toggle(index)`：控制 LED0/LED1。
- `script.roots()`、`script.list(path)`、`script.set_default(path)`、`script.run_next(path, timeout_ms)`：受限脚本管理 API。

通道规则：
- 新脚本推荐使用字符串：`"ch1"`、`"ch2"`。
- 数字通道只按仪器面板习惯支持 `1`、`2`。
- 旧的 `0/1` 通道兼容逻辑已经删除。

## 仪器 API

所有控制命令默认提交即返回 `{ ok, seq, result }`，不阻塞等待硬件完成。需要闭环时，调用对应模块的 `status(seq)` 或 `wait(seq, timeout_ms)`。

统一状态返回字段：
- `ok`：只有 ACKED 时为 true。
- `seq`：命令序号。
- `state`：`"pending"`、`"acked"`、`"rejected"`、`"timeout"` 等。
- `result`、`backend_code`、`actual_value`、`updated_ms`。

### AWG

```lua
awg.set_freq("ch1", hz)
awg.set_vpp("ch1", vpp)
awg.set_offset("ch1", volts)
awg.set_wave("ch1", "sine")      -- sine/square/triangle/pulse/noise
awg.output("ch1", true)
awg.configure("ch1", {
  freq = 50000,
  vpp = 5.0,
  offset = 0.0,
  wave = "sine",
  output = true,
})
awg.status(seq)
awg.wait(seq, timeout_ms)
```

`awg.configure()` 逐项提交，返回结果数组；已提交项不回滚。

### OSC

```lua
osc.run(true)
osc.stop()
osc.single()
osc.auto("ch1")                  -- 面板 Auto 动作，不等同 trigger auto
osc.clear()
osc.default()

osc.set_time_scale(seconds)
osc.set_time_offset(seconds)
osc.set_vscale("ch1", volts_per_div)
osc.set_voffset("ch1", volts)
osc.channel("ch1", true)
osc.waveform("ch1", true)
osc.set_coupling("ch1", "dc")    -- dc/ac/gnd
osc.set_probe("ch1", 1)          -- 1 or 10
osc.set_acquire_mode("normal")   -- normal/peak/average

osc.set_trigger_mode("auto")     -- auto/normal/single
osc.set_trigger_source("ch1")
osc.set_trigger_slope("rising")  -- rising/falling
osc.set_trigger_level("ch1", volts)

osc.measure("ch1", "freq")       -- freq/min/max/avg/vpp/up_time/down_time/duty
osc.configure({
  time_scale = 0.00001,
  trigger_mode = "auto",
  trigger_source = "ch1",
  ch1 = { vscale = 1.0, coupling = "dc", probe = 1 },
})
osc.status(seq)
osc.wait(seq, timeout_ms)
```

`osc.measure()` 读取 `ui_backend_data` 当前缓存值，不直接等待采集完成。本阶段不开放 OSC 波形数组读取。

### LCR

```lua
lcr.enable(true)
lcr.set_freq(hz)
lcr.set_level(vrms)
lcr.set_primary("c")             -- l/c/r/z
lcr.set_equiv("series")          -- series/parallel
lcr.set_range("auto")            -- auto/manual
lcr.set_condition("manual")      -- auto/manual
lcr.default()
lcr.open_cal()
lcr.short_cal()
lcr.configure({
  primary = "c",
  freq = 1000,
  level = 1.0,
  equiv = "series",
  range = "auto",
  condition = "manual",
  enabled = true,
})
lcr.write_result({
  primary = "c",
  primary_value = 47000.0,
  q = 6.3,
  d = 0.15,
  esr = 12.0,
  z = 66.0,
  theta = -89.0,
})
lcr.read()
lcr.status(seq)
lcr.wait(seq, timeout_ms)
```

LCR backend 第一版不直接访问 HAL/BSP；控制命令更新 `ui_backend_data` 缓存并 ACK。`lcr.open_cal()` / `lcr.short_cal()` 在硬件校准流程接入前返回 rejected/unsupported，不伪装成功。

`lcr.write_result()` 是正式能力，表示 Lua 可以作为 LCR 测量结果生产者。字段白名单为 `primary`、`primary_value`、`q`、`d`、`esr`、`z`、`theta`；`primary_value` 必填，辅助字段缺省时沿用当前缓存值。

## 示例脚本

仓库内示例位于 `docs/lua_examples/`：

```text
awg_50k_5v_sine.lua
awg_configure_both.lua
osc_single_measure.lua
osc_auto_setup.lua
lcr_configure_read.lua
lcr_write_result_demo.lua
```

上传并运行示例：

```powershell
python tools/lua_uart_upload.py --port COM3 --path 1:/tmp/lua/osc_single_measure.lua --force --run --timeout-ms 5000 docs/lua_examples/osc_single_measure.lua
```

## 可观测性

- GDB 变量：`g_lua_status`、`g_lua_run_count`、`g_lua_last_error[]`、`g_lua_last_output[]`、`g_lua_heap_used/free/max_used`。
- Shell 状态：`lua status`、`lua heap`、`lua history`。
- 日志 ring：`print()` 同时输出 USART1 和 Lua log ring；可用 `lua log tail [n]`、`lua log clear`、`lua log stats` 查看。
- 运行历史：最近 8 次 run/selftest，包含序号、脚本路径、最终状态、开始时间、耗时、heap max 和错误摘要。

## 验证清单

- Debug/Release 构建通过。
- 最终 ELF 不链接 `luaopen_io`、`luaopen_os`、`luaopen_package`、`luaopen_debug` 或 `luaL_openlibs`。
- `lua selftest` 覆盖 `awg.configure()`、`osc.configure()`、`osc.single/status/wait`、`osc.auto()`、`lcr.configure()`、`lcr.write_result()`、`lcr.read()`。
- 串口上传并运行 AWG/OSC/LCR 示例脚本，确认命令 seq 可 status/wait，错误路径返回可读错误表。
- Lua timeout/stop 能中断等待型 API，GUI、LED、backend 线程继续运行。

## 非目标

- 不做 USART1 Lua REPL。
- 不开放 Lua 任意文件 IO。
- 不开放 Lua `io/os/package/debug`。
- 不允许 Lua 直接访问 HAL/BSP/寄存器。
- 不把 SD NAND 全盘暴露给 shell 文件命令或 Lua 脚本。
