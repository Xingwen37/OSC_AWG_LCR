# Ai-WB2-01S WiFi Lua Service

This document describes the remote Lua operations service exposed through the
Ai-WB2-01S Combo-AT firmware on USART2. It is a line-oriented TCP service for
field maintenance: upload Lua files, run selected scripts, stop scripts, and
read diagnostics. It is not an HTTP server and it is not a Lua REPL.

## Build

The first Ai-WB2-01S version supports STA mode only. Credentials are still
provided at configure time:

```powershell
cmake --preset Debug `
  -DAIWB2_LUA_SERVICE=1 `
  -DAIWB2_TCP_TEST_MODE=2 `
  -DAIWB2_TCP_TEST_STA_SSID="<ssid>" `
  -DAIWB2_TCP_TEST_STA_PASSWORD="<password>"
cmake --build --preset Debug
```

Release uses the same options with the Release preset:

```powershell
cmake --preset Release `
  -DAIWB2_LUA_SERVICE=1 `
  -DAIWB2_TCP_TEST_MODE=2 `
  -DAIWB2_TCP_TEST_STA_SSID="<ssid>" `
  -DAIWB2_TCP_TEST_STA_PASSWORD="<password>"
cmake --build --preset Release
```

Default TCP port: `5000`.
Default UART startup/runtime baud rate: `115200`.

## Runtime Model

- Ai-WB2-01S runs official Combo-AT firmware.
- STM32 talks to the module over USART2 with GPDMA ReceiveToIdle and an RX ring.
- The AT parser exposes generic events: normal lines, `OK`, `ERROR`, prompt,
  TCP payload frames, connect, and disconnect.
- The service allows one active TCP client. A second client is rejected or
  closed.
- Uploaded scripts must be stored as `.lua`, pass CRC32 validation, and live
  under the approved script roots before `LUA:RUN` can execute them.
- USART1 shell and WiFi share the same Lua service state, so concurrent upload
  or run requests return a clear busy/error response.

## Commands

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

Upload flow:

```text
PC  -> LUA:PUT 1:/tmp/lua/test.lua size=1024 crc=0x12345678 force
MCU -> READY chunk=256 size=1024
PC  -> <256 raw bytes>
MCU -> NEXT offset=256 chunk=256
...
MCU -> OK path=1:/tmp/lua/test.lua size=1024 crc=12345678
```

During `LUA:PUT`, TCP payload bytes are consumed as raw script data until the
transfer completes or fails.

## Path Rules

- Allowed script roots: `1:/lua` and `1:/tmp/lua`.
- Relative paths map to `1:/lua`.
- Reject `..`, backslashes, control characters, empty paths, directory targets,
  non-`.lua` upload targets, and non-whitelisted roots.
- Existing files require `force`.
- Single upload limit: 32 KiB.

## PC Tool

```powershell
python tools/lua_wifi_upload.py --host 192.168.1.102 --path 1:/tmp/lua/test.lua --force test.lua
python tools/lua_wifi_upload.py --host 192.168.1.102 --path 1:/lua/main.lua --force --run --timeout-ms 5000 main.lua
```

The tool calculates CRC32, follows the firmware chunk prompts, and can send
`LUA:RUN` after upload.

## Debug Variables

Useful GDB variables:

```text
g_aiwb2_lua_service_ready
g_aiwb2_lua_service_loop_running
g_aiwb2_lua_service_active_link_id
g_aiwb2_lua_service_ip_info
g_aiwb2_lua_service_last_cmd
g_aiwb2_lua_service_last_response
g_aiwb2_lua_service_last_at_error
g_aiwb2_lua_service_rx_count
g_aiwb2_lua_service_tx_count
g_aiwb2_lua_service_upload_count
g_aiwb2_lua_service_upload_error_count
g_aiwb2_lua_service_rx_overflow_count
g_aiwb2_lua_service_uart_error_count
g_aiwb2_transport_rx_bytes
g_aiwb2_transport_rx_overflow_count
g_aiwb2_transport_uart_error_count
g_aiwb2_transport_dma_event_count
```

`STATUS` returns a compact service summary. The full `AT+CIFSR` text is kept in
`g_aiwb2_lua_service_ip_info`.

## Verification

- Build Debug and Release.
- With `AIWB2_LUA_SERVICE=1`, confirm `g_aiwb2_lua_service_ready == 1` and
  `g_aiwb2_lua_service_ip_info` contains the STA IP.
- Connect to TCP port `5000`; `PING` should return `OK PONG`.
- Upload and run 1 KiB, 8 KiB, and 32 KiB `.lua` files.
- Confirm CRC error, invalid path, duplicate upload, overwrite without `force`,
  and upload/run while busy all return explicit errors.
- Confirm USART1 shell Lua commands remain usable.
