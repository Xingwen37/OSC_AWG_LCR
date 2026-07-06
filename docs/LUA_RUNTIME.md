# Lua Runtime

本文档固化 MCU Lua runtime 的当前能力、资源边界、串口运维命令，以及后续 P2/P3 路线图。实现代码位于 `Appli/LuaEngine/`，第三方 Lua 源码位于 `vendor/lua-5.4.8/`。

## 当前状态

- Lua 版本：Lua.org 官方 Lua 5.4.8。
- 运行模型：Lua service 是长期 ThreadX 服务线程；每次 run 创建新的 Lua state，运行结束销毁，避免全局状态污染和泄漏累积。
- 脚本来源：默认运行 `1:/lua/main.lua`；保留内置 selftest 脚本作为自检入口。
- 安全库：只手动注册允许的 Lua 标准库和项目 binding，不调用 `luaL_openlibs()`。
- 禁止库：不开放 Lua `io`、`os`、`package`、`debug`。
- MCU API：`print()`、`mcu.sleep_ms(ms)`、`mcu.ticks()`、`led.set(index, bool)`、`led.toggle(index)`。
- AWG API：`awg.set_freq(ch, hz)`、`awg.set_vpp(ch, vpp)`、`awg.set_offset(ch, v)`、`awg.set_wave(ch, name_or_id)`、`awg.output(ch, bool)`。
- AWG 闭环 API：`awg.status(seq)`、`awg.wait(seq, timeout_ms)`。
- OSC API：`osc.run(bool)`、`osc.single()`、`osc.set_time_scale(s)`、`osc.set_vscale(ch, v)`、`osc.measure(ch, name)`。
- LCR API：`lcr.enable(bool)`、`lcr.set_freq(hz)`、`lcr.set_level(vrms)`、`lcr.read()`。
- Script 管理 API：`script.roots()`、`script.list(path)`、`script.set_default(path)`、`script.run_next(path, timeout_ms)`。
- AWG 当前语义：提交 `ui_backend_cmd` 后立即返回 `{ ok=true, seq=n, result=0 }` 或 `{ ok=false, seq=0, error="..." }`，不等待硬件 ACK。

## 资源与线程

- Lua heap：独立 128 KiB，不与 LVGL heap 混用。
- Lua script 线程：独立静态栈，默认 8 KiB，优先级 15。
- Lua shell 线程：独立静态栈，当前 4 KiB，优先级 16。
- TIM4：Lua runtime 专用 1 ms timebase。
  - 当前配置按 APB1 100 MHz：`PSC=99`、`ARR=999`。
  - TIM4 update interrupt 调用 Lua time 层累加毫秒。
- FatFs：`FF_USE_LFN=2`，LFN 工作区使用栈，避免 FatFs 路径解析使用 newlib heap。

## USART1 Shell

USART1 作为 CH340 调试口，shell 只调用 Lua service C API，不执行任意 Lua 代码。

已支持命令：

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

- `lua run` 无参数时运行当前配置的 `default_script`。
- `lua run main.lua` 等价 `lua run 1:/lua/main.lua`。
- 允许脚本根目录：`1:/lua`、`1:/tmp/lua`；`lua roots` 可查看。
- `lua ls` 默认列出 `1:/lua`。
- shell 文件管理命令只允许访问脚本白名单根目录内路径。
- 拒绝 `..`、反斜杠、控制字符、非白名单完整路径。
- `lua rm` 只删除 `.lua` 文件，不递归删除目录。
- `lua cat` 有最大输出长度限制，避免串口长时间阻塞。
- `lua put` 使用 size + CRC32 + 分块 ACK 上传；默认拒绝覆盖，带 `force` 才覆盖。

配置命令：

- `lua config` 显示当前配置来源、autorun、默认脚本、timeout、log level 和配置错误。
- `lua autorun on` / `lua autorun off` 会写回 `1:/lua/config.lua`，重启后生效。
- `lua autorun status` 等价于查看当前配置。

## 可观测性

- GDB 变量：`g_lua_status`、`g_lua_run_count`、`g_lua_last_error[]`、`g_lua_last_output[]`、`g_lua_heap_used/free/max_used`。
- Shell 状态：`lua status`、`lua heap`。
- 日志 ring：`print()` 同时输出 USART1 和 Lua log ring。
- 日志命令：`lua log tail [n]`、`lua log clear`、`lua log stats`。
- 运行历史：最近 8 次 run/selftest，包含序号、脚本路径、最终状态、开始时间、耗时、heap max 和错误摘要。

## 串口上传

- 上传命令：`lua put <path.lua> size=<bytes> crc=<hex> [force]`。
- 单文件上限：32 KiB。
- 固件先写 `<target>.part`，CRC 校验通过后 rename 为目标脚本。
- 命令成功进入上传模式后，固件输出 `READY chunk=<n> size=<bytes>`；每块写入后输出 `NEXT offset=<bytes> chunk=<n>`；最终输出 `OK path=...`。
- 推荐 PC 工具：`tools/lua_uart_upload.py`。
- 示例：`python tools/lua_uart_upload.py --port COM3 --path 1:/tmp/lua/test.lua --force test.lua`。
- 上传默认不运行；PC 工具可加 `--run --timeout-ms <ms>` 上传后发送 `lua run`。

## 已验证事项

- Debug/Release 构建通过。
- Release ELF 未链接 `luaopen_io`、`luaopen_os`、`luaopen_package`、`luaopen_debug` 或 `luaL_openlibs`。
- USART1 shell 已验证：`help/status/history/log/ls/cat/stat/mkdir/rm/path guard/selftest`。
- `lua run main.lua timeout=5000` 可正常运行。
- `lua run main.lua timeout=1` 可进入 `TIMEOUT`。
- `mcu.sleep_ms()` 返回点会检查 wall-time timeout，避免 C binding 内耗时绕过 Lua hook。
- `lua mkdir tmp` 曾因 shell 2 KiB 栈不足触发 HardFault；shell 栈提升到 4 KiB 后通过。
- TIM4 已通过 GDB 验证寄存器装载：`PSC=99`、`ARR=999`、update interrupt enabled。
- P2 配置命令已通过 USART1 验证：`lua config`、`lua autorun off`、`lua autorun on`。
- `autorun=false` 写回 `1:/lua/config.lua` 后，重新加载 Debug 固件进入 `IDLE` 且 `run_count=0`。
- 恢复 `autorun=true` 后，重新加载 Debug 固件自动运行 `1:/lua/main.lua`，`history` 记录 `OK`。
- P3 selftest 已通过 USART1 验证：`awg.set_freq/status/wait` 返回 `acked`，`osc.measure("freq")` 返回缓存值，`lcr.read()` 返回当前 LCR 缓存快照。
- USART1 Lua 上传已通过实测：`lua_uart_upload.py` 上传 `1:/tmp/lua/awg_50k_5v_sine.lua`，CRC32 校验通过，随后 `lua run` 运行 OK，AWG 10 条命令均 ACK。

## P2: 配置与开机策略

状态：已实现，待完整上板回归。

目标：让 Lua runtime 从“手动串口运行脚本”升级为“可配置、可部署”的脚本运行时。

- 新增 `1:/lua/config.lua`，格式为安全 Lua 表：

```lua
return {
  autorun = true,
  default_script = "main.lua",
  timeout_ms = 0,
  log_level = "info",
}
```

- 配置文件只作为数据读取，不暴露 `print/mcu/led/awg/osc/lcr` 等运行时 API，也不打开 Lua 标准库。
- 配置字段白名单：`autorun`、`default_script`、`timeout_ms`、`log_level`；未知字段视为无效配置。
- 配置缺失时使用内置默认值。
- 配置解析失败时记录错误，不影响 USART1 shell 启动，且不执行 autorun 脚本。
- autorun 上电只尝试一次；失败后记录状态和错误，不周期重试。
- 保留 `1:/lua/main.lua` 作为默认脚本。
- `default_script` 可写相对路径，例如 `main.lua`，运行时归一为 `1:/lua/main.lua`。
- `default_script` 禁止 `..`、反斜杠、非 `1:/lua` 完整路径。
- `timeout_ms=0` 表示不启用 wall-time timeout；允许范围为 0..600000。
- `log_level` 当前只保存配置，预留给后续日志过滤；允许 `debug/info/warn/error`。
- `lua autorun on/off` 会以规范格式写回 `1:/lua/config.lua`。

新增 shell：

```text
lua config
lua autorun on
lua autorun off
lua autorun status
```

后续建议新增示例目录：

```text
1:/lua/examples/main.lua
1:/lua/examples/awg_basic.lua
1:/lua/examples/timeout_demo.lua
1:/lua/examples/error_demo.lua
```

P2 验收：

- 缺失 `config.lua` 时 shell 和默认脚本运行不受影响。
- 错误 `config.lua` 能记录错误并保持可操作。
- autorun 成功、脚本缺失、语法错误、runtime error 都进入可观测状态。
- `lua config` 能显示当前配置来源、默认脚本、timeout 和 autorun 状态。

## P3: 仪器自动化闭环

状态：已实现最小 API；USART1 selftest 已验证 AWG ACK 路径、OSC/LCR 缓存读取路径。

目标：让 Lua 脚本不仅能提交控制命令，还能观察命令结果和读取仪器当前缓存数据。

AWG 已实现：

- 新增 `awg.status(seq)`，复用 `ui_backend_cmd_status(seq)`。
- 新增 `awg.wait(seq, timeout_ms)`，轮询 `ui_backend_cmd_status(seq)`，直到 ACK/REJECT/TIMEOUT 或 Lua runtime timeout。
- 返回 Lua 表，包含 `state`、`ok`、`result`、`backend_code`、`actual_value`。
- 不新增 AWG 专用队列，继续复用 `ui_backend_cmd`。
- 当前未实现硬件 ACK 的 backend 下，`awg.wait(seq, timeout_ms)` 会在 timeout 到期后把该 seq 标记为 `timeout`。

OSC 最小 API 已实现：

```lua
osc.run(true)
osc.run(false)
osc.single()
osc.set_time_scale(seconds)
osc.set_vscale(ch, volts_per_div)
osc.measure(ch, name)
```

- 控制命令走 `UI_BACKEND_DOMAIN_OSC`。
- `osc.measure()` 第一版读取 `ui_backend_data` 当前缓存值，不直接等待采集完成。
- 未知测量名时返回可读错误；缓存尚未被 backend 更新时返回当前默认值。

LCR 最小 API 已实现：

```lua
lcr.enable(true)
lcr.enable(false)
lcr.set_freq(hz)
lcr.set_level(vrms)
lcr.read()
```

- 控制命令走 `UI_BACKEND_DOMAIN_LCR`。
- `lcr.read()` 第一版读取 `ui_backend_data` 当前缓存值，返回 primary、q、d、esr、z、theta 等已有缓存字段。
- 不直接访问 HAL/BSP/寄存器。
- `lua selftest` 会执行一组 P3 smoke：`awg.set_freq/status/wait`、`osc.measure`、`lcr.read`，用于串口快速确认绑定是否可用。

## Script 管理 API

- `script.roots()` 返回允许脚本根目录。
- `script.list(path)` 只列白名单根目录内的 `.lua` 文件。
- `script.set_default(path)` 更新 `1:/lua/config.lua` 的 `default_script`。
- `script.run_next(path, timeout_ms)` 只登记下一次运行请求；当前脚本 OK 结束后，Lua service 用新的 Lua state 运行目标脚本。
- 不提供 `script.exec()`，避免同一 Lua state 内加载子脚本导致全局状态污染。

P3 验收：

- `awg.wait()` 能观察 ACK、REJECT、TIMEOUT。
- OSC/LCR 控制 API 能返回 `{ ok=true, seq=n }` 或可读错误。
- OSC/LCR 读 API 能返回当前缓存值或明确的 unavailable 错误。
- Lua timeout/stop 能中断 `awg.wait()` 等等待型 API。

## 非目标

- 不做 USART1 Lua REPL。
- 不开放 Lua 任意文件 IO。
- 不开放 Lua `io/os/package/debug` 标准库。
- 不允许 Lua 直接访问 HAL/BSP/寄存器。
- 不在 ISR、DMA callback、LVGL timer 内执行 Lua。
- 不把 SD NAND 全盘暴露给 Lua shell 文件命令；只开放 `1:/lua` 与 `1:/tmp/lua`。
