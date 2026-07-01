# ESP8266 TCP Control Demo

This demo validates the WiFi control path before adding MQTT. It runs an
ESP8266 AT-command TCP server and accepts simple line-based commands that update
the existing OSC/AWG/LCR UI data model.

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
OK
```

Then test from the PC:

```powershell
python scripts\wifi_tcp_demo_client.py --host 192.168.1.102 --timeout 6 demo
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

The PC script accepts either interactive input or one-shot commands:

```powershell
python scripts\wifi_tcp_demo_client.py --host <board-ip>
python scripts\wifi_tcp_demo_client.py --host <board-ip> PING STATUS "AWG:CH1:FREQ=2000"
```

`demo` in interactive mode sends a sample sequence.

## Debug Variables

Watch or read these variables when the TCP path misbehaves:

```text
g_esp8266_tcp_control_ready
g_esp8266_tcp_control_loop_running
g_esp8266_tcp_control_mode
g_esp8266_tcp_control_rx_count
g_esp8266_tcp_control_tx_count
g_esp8266_tcp_control_bad_cmd_count
g_esp8266_tcp_control_parse_error_count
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
g_esp8266_tcp_control_ip_info
```

Useful interpretation:

- `ready=1` and `loop_running=1`: ESP8266 setup completed and the TCP loop is alive.
- `rx_count` not increasing: the ESP8266 is not reporting `+IPD` frames to firmware.
- `rx_count` increasing but `tx_count` not increasing: command parsing/send path failed.
- `cwjap_status != 0`: STA join failed; check SSID/password and 2.4 GHz availability.
- `cifsr_status == 0`: read `g_esp8266_tcp_control_ip_info` to get the board IP.

## Lessons From Bring-Up

- Prefer STA mode for Codex/PC-side testing. Directly joining `OSC_AWG_LCR` can break the
  development machine's internet connection and Codex workflow.
- Windows routes may lie. A successful `Test-NetConnection 192.168.4.1:5000` can still go
  through a tunnel adapter instead of the board AP. Confirm `InterfaceAlias` and
  `SourceAddress`.
- ESP8266 AT TCP server is sensitive to rapid connection churn. The firmware treats one
  command as one TCP transaction and closes the link after sending the response.
- The PC script defaults to a 2-second delay between multiple commands. This lets the
  ESP8266 emit `SEND OK` / `CLOSED` status text before the next transaction.
- This demo is for low-rate control and status only. Do not use it for oscilloscope
  waveform streaming; that should be a separate data channel.
