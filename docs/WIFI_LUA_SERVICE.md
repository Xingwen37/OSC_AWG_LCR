# ESP8266 WiFi Lua Service

本文档记录通过 ESP8266/USART2 暴露的 Lua 脚本运维 TCP 服务。它面向现场配置、上传脚本、运行脚本和查看诊断信息，不是 HTTP 服务，也不是 Lua REPL。

## Build

WiFi Lua service 与旧的 ESP8266 TCP echo/server demo、TCP control demo 互斥。首版默认 STA 模式，WiFi 凭据仍通过 CMake 编译期变量传入。

```powershell
cmake --preset Debug `
  -DESP8266_LUA_SERVICE=1 `
  -DESP8266_TCP_CONTROL_DEMO=0 `
  -DESP8266_TCP_SERVER_TEST=0 `
  -DESP8266_TCP_TEST_MODE=2 `
  -DESP8266_TCP_TEST_STA_SSID="<ssid>" `
  -DESP8266_TCP_TEST_STA_PASSWORD="<password>"
cmake --build --preset Debug
```

Release 使用同样开关重新 configure 后构建：

```powershell
cmake --preset Release `
  -DESP8266_LUA_SERVICE=1 `
  -DESP8266_TCP_CONTROL_DEMO=0 `
  -DESP8266_TCP_SERVER_TEST=0 `
  -DESP8266_TCP_TEST_MODE=2 `
  -DESP8266_TCP_TEST_STA_SSID="<ssid>" `
  -DESP8266_TCP_TEST_STA_PASSWORD="<password>"
cmake --build --preset Release
```

默认端口是 `5000`，USART2 运行波特率默认 `460800`。服务线程优先级沿用 WiFi demo 的 `14`，栈大小首版为 6 KiB。

## Runtime Model

- ESP8266 初始化、USART2 RX DMA、AT parser、TCP server transport 复用现有 ESP8266 组件。
- WiFi Lua service 只调用 `lua_service_*`、`lua_engine_*` 和 `lua_script_paths_*` API，不直接执行 Lua 字符串。
- USART1 shell 与 WiFi service 共存；USART1 仍是本地救援入口。
- 上传脚本必须先落盘为 `.lua`，通过 CRC32 校验后 rename 到目标路径，再由 `LUA:RUN` 选择运行。
- 首版只支持一个活动 TCP client；第二个 client 会被关闭或拒绝。
- 首版没有应用层 token、TLS、HTTP 或 Web UI，安全边界依赖 WiFi 接入控制、路径白名单、CRC、`.lua` 后缀和 busy 仲裁。

## Commands

基础命令：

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
```

上传命令：

```text
LUA:PUT <path.lua> size=<bytes> crc=<hex> [force]
```

协议流程：

```text
PC -> LUA:PUT 1:/tmp/lua/test.lua size=1024 crc=0x12345678 force
MCU -> READY chunk=256 size=1024
PC -> <256 raw bytes>
MCU -> NEXT offset=256 chunk=256
...
MCU -> OK path=1:/tmp/lua/test.lua size=1024 crc=12345678
```

上传期间普通文本命令暂停解析，TCP payload 作为 raw script data 消费。若 CRC 不匹配、串口 RX overflow、断连或上传空闲超时，固件删除 `<target>.part` 并返回错误。

## Path Rules

- 允许脚本根目录：`1:/lua`、`1:/tmp/lua`。
- 相对路径默认映射到 `1:/lua`。
- 拒绝 `..`、反斜杠、控制字符、空路径、目录目标、非 `.lua` 后缀和非白名单根目录。
- 默认拒绝覆盖已有文件；`force` 才允许覆盖。
- 单脚本上传上限固定 32 KiB。
- Lua 正在 `LOADING`/`RUNNING` 或已有上传会话时，新的 `LUA:PUT`/`LUA:RUN` 返回 busy。

## PC Tool

仓库提供辅助工具：

```powershell
python tools/lua_wifi_upload.py --host 192.168.1.102 --path 1:/tmp/lua/test.lua --force test.lua
python tools/lua_wifi_upload.py --host 192.168.1.102 --path 1:/lua/main.lua --force --run --timeout-ms 5000 main.lua
```

工具会计算 CRC32，按固件提示分块发送，并可选在上传后发送 `LUA:RUN`。

## Debug Variables

常用 GDB 观察变量：

```text
g_esp8266_lua_service_ready
g_esp8266_lua_service_loop_running
g_esp8266_lua_service_active_link_id
g_esp8266_lua_service_ip_info
g_esp8266_lua_service_last_cmd
g_esp8266_lua_service_last_response
g_esp8266_lua_service_last_at_error
g_esp8266_lua_service_rx_count
g_esp8266_lua_service_tx_count
g_esp8266_lua_service_upload_count
g_esp8266_lua_service_upload_error_count
g_esp8266_lua_service_rx_overflow_count
g_esp8266_lua_service_uart_error_count
```

`STATUS` 命令返回简短服务状态；完整 IP 文本保存在 `g_esp8266_lua_service_ip_info`，避免 TCP 单行应答被截断。

## Verification

- Debug/Release 构建通过。
- 同时启用 `ESP8266_LUA_SERVICE` 和任一旧 TCP demo 时 CMake 应报错。
- 上板后确认 `g_esp8266_lua_service_ready == 1`，`g_esp8266_lua_service_ip_info` 包含 STA IP。
- PC 连接 TCP `5000` 后，`PING` 返回 `OK PONG`。
- 上传 1 KiB、8 KiB、32 KiB `.lua` 到 `1:/tmp/lua` 和 `1:/lua`，再用 `LUA:RUN <path> timeout=<ms>` 运行。
- CRC 错误、无 `force` 覆盖、越界路径、非 `.lua` 后缀、运行中再次上传或运行都返回明确错误。
- USART1 shell 的 `lua put/run/status/log/history` 保持可用。

