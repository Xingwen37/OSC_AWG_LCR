# ESP8266 TCP Control Demo

This demo validates the WiFi control path before adding MQTT. It runs an
ESP8266 AT-command TCP server and accepts simple line-based commands that update
the existing OSC/AWG/LCR UI data model.

The current implementation uses a long-lived TCP connection, USART2 RX DMA
ReceiveToIdle into a ring buffer, and an AT parser that separates AT status
lines from `+IPD` TCP payload frames.

## Build Modes

Enable the demo explicitly; it is off by default:

```powershell
cmake --preset Debug `
  -DESP8266_TCP_CONTROL_DEMO=1 `
  -DESP8266_TCP_SERVER_TEST=0
cmake --build --preset Debug
```

`ESP8266_TCP_CONTROL_DEMO` and the older `ESP8266_TCP_SERVER_TEST` are mutually
exclusive.

CubeMX keeps the USART2 startup rate at `115200`. `ESP8266_UART_BAUDRATE` is the
runtime target rate, not the startup rate:

```powershell
cmake --preset Debug `
  -DESP8266_TCP_CONTROL_DEMO=1 `
  -DESP8266_UART_BAUDRATE=460800
```

At startup the service first tries AT communication at `115200`. If that fails,
it also tries the configured runtime target rate, which handles an ESP8266 that
was left at `460800` by a previous RAM-run session. Once synchronized, it sends
`AT+UART_CUR=460800,8,1,0,0` when needed, reconfigures STM32 USART2, and verifies
`AT` again at the target rate. `UART_CUR` is intentionally non-persistent. If
verification fails, the service resets the ESP8266 and restores the startup
rate. `STATUS` reports the active rate as `BAUD=<rate>`.

Do not set the CubeMX USART2 startup rate to `460800`; doing so prevents the
initial handshake with an ESP8266 that powers up at `115200`.

Verified at `460800` with interrupt RX:

- 500 PING at 20 Hz: 500/500, mean 29.6 ms, p95 102.0 ms.
- 500 PING with a 50 Hz target: 500/500 in 12.19 s, about 41 commands/s,
  mean 24.3 ms, p95 40.7 ms.
- 1000 PING at 20 Hz: complete, with `BAD=0 PARSE=0 OF=0 QFULL=0` afterward.

Verified at `460800` with RX DMA ReceiveToIdle:

- Functional command sequence passed: `PING`, `STATUS`, OSC scale/time, AWG
  frequency/Vpp, and LCR enable.
- 500 PING at 20 Hz: 500/500, mean 47.9 ms, p95 111.5 ms.
- 500 PING with a 50 Hz target: 500/500, mean 58.7 ms, p95 146.8 ms.
- Final `STATUS`: `RX=1011 TX=1011 BAD=0 PARSE=0 OF=0 QFULL=0`, `DMA=3868`.

### Recommended: STA Mode

Use STA mode when the PC/Codex machine must stay on the normal LAN:

```powershell
cmake --preset Debug `
  -DESP8266_TCP_CONTROL_DEMO=1 `
  -DESP8266_TCP_SERVER_TEST=0 `
  -DESP8266_TCP_TEST_MODE=2 `
  -DESP8266_TCP_TEST_STA_SSID="<ssid>" `
  -DESP8266_TCP_TEST_STA_PASSWORD="<password>"
cmake --build --preset Debug
```

Run the Debug ELF from RAM, then read `g_esp8266_tcp_control_ip_info` or use the
router client list to find the board IP. A successful `AT+CIFSR` capture looks
like:

```text
+CIFSR:STAIP,"192.168.1.102"
+CIFSR:STAMAC,"44:17:93:02:18:c0"
```

Then test from the PC:

```powershell
python scripts\wifi_tcp_demo_client.py --host 192.168.1.102 demo
```

### SoftAP Mode

SoftAP remains useful for phone/manual testing, but it requires the PC to join
the ESP8266 AP:

```text
SSID: OSC_AWG_LCR
Password: 12345678
Default host: 192.168.4.1
Port: 5000
```

```powershell
python scripts\wifi_tcp_demo_client.py --host 192.168.4.1
```

## Commands

Each command is ASCII text ending with `\n`:

```text
PING
STATUS
OSC:RUN=0
OSC:RUN=1
OSC:CH1:SCALE=0.5
OSC:TIME:SCALE=0.001
AWG:CH1:FREQ=1000
AWG:CH1:VPP=2.5
LCR:EN=0
LCR:EN=1
```

The PC script defaults to one long TCP connection:

```powershell
python scripts\wifi_tcp_demo_client.py --host <board-ip>
python scripts\wifi_tcp_demo_client.py --host <board-ip> PING STATUS "AWG:CH1:FREQ=2000"
python scripts\wifi_tcp_demo_client.py --host <board-ip> demo
```

Use `--once-per-command` only when intentionally testing the old short-connection
behavior.

## Load Test

Basic 20 Hz long-connection test:

```powershell
python scripts\wifi_tcp_demo_client.py --host <board-ip> --count 1000 --rate 20 --load-command PING
```

Mixed manual smoke test:

```powershell
python scripts\wifi_tcp_demo_client.py --host <board-ip> PING STATUS "OSC:RUN=1" "AWG:CH1:FREQ=1000"
```

Expected stable result:

- no socket timeout
- `STATUS` shows increasing `RX` and `TX`
- `BAD=0`, unless invalid commands were intentionally sent
- `PARSE=0`, `OF=0`, `QFULL=0`

## Debug Variables

Watch or read these variables when the TCP path misbehaves:

```text
g_esp8266_tcp_control_ready
g_esp8266_tcp_control_loop_running
g_esp8266_tcp_control_mode
g_esp8266_tcp_control_connection_state
g_esp8266_tcp_control_active_link_id
g_esp8266_tcp_control_rx_count
g_esp8266_tcp_control_tx_count
g_esp8266_tcp_control_bad_cmd_count
g_esp8266_tcp_control_parse_error_count
g_esp8266_tcp_control_rx_overflow_count
g_esp8266_tcp_control_tx_queue_full_count
g_esp8266_tcp_control_uart_error_count
g_esp8266_tcp_control_latency_last_ms
g_esp8266_tcp_control_latency_max_ms
g_esp8266_tcp_control_init_status
g_esp8266_tcp_control_at_status
g_esp8266_tcp_control_cwmode_status
g_esp8266_tcp_control_cwjap_status
g_esp8266_tcp_control_cipmux_status
g_esp8266_tcp_control_cipserver_status
g_esp8266_tcp_control_cifsr_status
g_esp8266_tcp_control_last_send_status
g_esp8266_tcp_control_last_cmd
g_esp8266_tcp_control_last_response
g_esp8266_tcp_control_last_at_error
g_esp8266_tcp_control_ip_info
g_esp8266_transport_rx_bytes
g_esp8266_transport_rx_overflow_count
g_esp8266_transport_uart_error_count
g_esp8266_transport_dma_event_count
g_esp8266_transport_dma_last_position
g_esp8266_transport_dma_last_event
```

Useful interpretation:

- `ready=1` and `loop_running=1`: ESP8266 setup completed and the TCP loop is alive.
- `active_link_id >= 0`: a TCP client is connected.
- `rx_count` increasing but `tx_count` not increasing: command parsing/send path failed.
- `rx_overflow_count > 0`: USART2 RX ring is too small or the WiFi thread is starved.
- `tx_queue_full_count > 0`: commands arrived faster than `AT+CIPSEND` could drain.
- `last_at_error`: last AT-side error line or send failure marker.
- `cwjap_status != 0`: STA join failed; check SSID/password and 2.4 GHz availability.
- `cifsr_status == 0`: read `g_esp8266_tcp_control_ip_info` to get the board IP.
- `dma_event_count` increasing with `rx_bytes` increasing: USART2 DMA RX is alive.
- `dma_last_event=2`: latest notification was UART IDLE, the expected common case
  for AT text and TCP command lines.

## Lessons From Bring-Up

- Prefer STA mode for Codex/PC-side testing. Directly joining `OSC_AWG_LCR` can break the
  development machine's internet connection and Codex workflow.
- Windows routes may lie. A successful `Test-NetConnection 192.168.4.1:5000` can still go
  through a tunnel adapter instead of the board AP. Confirm `InterfaceAlias` and
  `SourceAddress`.
- The previous short-connection demo exposed two real problems: ESP8266 AT servers dislike
  rapid connection churn, and blocking byte reads make AT status text compete with TCP
  payload parsing.
- The long-connection implementation accepts partial lines and sticky packets. The client can
  send consecutive commands without adding artificial delay.
- For RX DMA ReceiveToIdle, do not blindly discard an `IDLE` callback at
  `position == buffer_size`. On STM32N6 this can be the only notification for a
  full circular DMA buffer; only suppress it when a preceding TC callback for the
  same buffer end was actually processed.
- Clear USART RX FIFO and PE/FE/NE/ORE/IDLE/RTO flags before starting DMA RX and
  after UART errors. ESP8266 boot output or a stale baud-rate mismatch can leave
  USART2 in an error state before the AT parser starts.
- Runtime baud synchronization matters for RAM-run development. The MCU starts
  from CubeMX's `115200`, but an ESP8266 can be left at the previous target rate
  until it is reset or reconfigured; retrying `AT` at `ESP8266_UART_BAUDRATE`
  avoids a false startup failure.
- This demo is for low-rate and medium-rate control/status only. Do not use it for oscilloscope
  waveform streaming; that should be a separate data channel.
