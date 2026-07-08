# LuaConsole

LuaConsole is a PC-side console for the MCU Lua runtime. The primary interface is
a PySide6/Qt GUI; the terminal UI remains available as a lightweight fallback.
Both interfaces edit or select local Lua scripts, upload them through the
Ai-WB2-01S WiFi Lua service, and optionally run them on the board.

## Requirements

- Python 3.13 or newer from the current development environment.
- GUI: `PySide6`.
- TUI fallback: `prompt_toolkit` and `rich`.
- MCU firmware built with `AIWB2_LUA_SERVICE=1` and connected to WiFi.

The console uses the existing firmware protocol only. It does not implement a
Lua REPL, does not execute ad-hoc TCP Lua code, and does not bypass the MCU path
whitelist.

Install the GUI dependency:

```powershell
pip install -r LuaConsole/requirements.txt
```

If Anaconda Python reports `DLL load failed while importing QtCore`, use the
standalone Python install or a clean venv instead:

```powershell
C:/Users/ASUS/AppData/Local/Programs/Python/Python313/python.exe -m pip install -r LuaConsole/requirements.txt
C:/Users/ASUS/AppData/Local/Programs/Python/Python313/python.exe LuaConsole/gui_main.py
```

## Start GUI

```powershell
python LuaConsole/gui_main.py
```

On this Windows workstation, the recommended launcher is:

```powershell
LuaConsole\run_gui.bat
```

The GUI has three main areas:

- Connection/diagnostics controls for `PING`, `STATUS`, `LUA:STATUS`,
  `LUA:HISTORY`, and `LUA:LOG TAIL`.
- A script list sourced from `docs/lua_examples`.
- An internal Lua text editor with `Save`, `Upload`, `Run`, and
  `Upload + Run`.
- An `Instruments` tab with AWG, OSC, and LCR forms that generate Lua scripts
  under `LuaConsole/generated/`, upload them to `1:/tmp/lua`, and run them.

Network operations run in a Qt background worker so the window does not freeze
while uploading or waiting for the target.

## Start TUI Fallback

```powershell
python LuaConsole/main.py
```

The first run creates `LuaConsole/config.json` with these defaults:

```json
{
  "host": "192.168.1.114",
  "port": 5000,
  "script_workspace": "../docs/lua_examples",
  "target_root": "1:/tmp/lua",
  "timeout_ms": 5000,
  "command_timeout_s": 10.0,
  "last_script": ""
}
```

## Main Flow

1. Use `Connect/Test` to check `PING` and `STATUS`.
2. Choose a `.lua` file from `docs/lua_examples`.
3. Edit it in the built-in GUI editor or the TUI external editor.
4. Use `Upload Script` to send it to `1:/tmp/lua/<name>.lua`.
5. Confirm `Run now?` only when the script should execute on the instrument.
6. Use `Lua Status`, `Lua Log Tail`, and `Lua History` for diagnostics.

## Editor Selection

`Edit Script` uses the first available setting:

1. `LUA_CONSOLE_EDITOR`
2. `EDITOR`
3. `notepad` on Windows
4. `vi` on other platforms

The GUI editor always requires saving to a local `.lua` file before upload or
run. This keeps uploaded scripts auditable and versionable.

## Instruments Tab

The instrument controls do not add a new firmware protocol. They generate Lua
scripts that call the existing `awg`, `osc`, and `lcr` APIs, then use the normal
WiFi upload/run flow.

- AWG supports CH1/CH2 frequency, Vpp, offset, wave shape, and output enable.
- OSC supports run/stop/single/auto/clear/default, timebase, channels,
  waveforms, vertical settings, coupling, probe, acquire mode, trigger setup,
  and selected measurement log output.
- LCR supports enable, frequency, level, primary/equivalent/range/condition,
  default/open/short calibration commands, readback, and optional
  `write_result` values.

Generated scripts are ignored by Git except for `LuaConsole/generated/.gitignore`
because they are reproducible from the GUI form state.

## Protocol

Upload uses:

```text
LUA:PUT <path.lua> size=<bytes> crc=<hex> force
READY chunk=<n> size=<bytes>
NEXT offset=<bytes> chunk=<n>
OK path=... size=... crc=...
```

Run uses:

```text
LUA:RUN <path.lua> timeout=<ms>
```

The default target root is `1:/tmp/lua` so experiments do not overwrite
`1:/lua/main.lua`.
