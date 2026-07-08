# Lua Runtime

鏈枃妗ｅ浐鍖?MCU Lua runtime 鐨勫綋鍓嶈兘鍔涖€佽祫婧愯竟鐣屻€乁SART1/WiFi 杩愮淮鍏ュ彛鍜屼华鍣ㄨ嚜鍔ㄥ寲 API銆傚疄鐜颁唬鐮佷綅浜?`Appli/LuaEngine/`锛屽畼鏂?Lua 婧愮爜浣嶄簬 `vendor/lua-5.4.8/`銆?
## 褰撳墠鐘舵€?
- Lua 鐗堟湰锛歀ua.org 瀹樻柟 Lua 5.4.8銆?- 杩愯妯″瀷锛歀ua service 鏄暱鏈?ThreadX 鏈嶅姟绾跨▼锛涙瘡娆?run 鍒涘缓鏂扮殑 Lua state锛岃繍琛岀粨鏉熼攢姣併€?- 鑴氭湰鏉ユ簮锛氶粯璁?`1:/lua/main.lua`锛涙敮鎸?USART1 鎴?AIWB2 WiFi TCP 涓婁紶鍒?`1:/lua` / `1:/tmp/lua` 鍚庨€夋嫨杩愯锛涗繚鐣欏唴缃?selftest銆?- 瀹夊叏搴擄細鍙墜鍔ㄦ敞鍐?base/table/string/coroutine 鍜岄」鐩?binding锛涗笉璋冪敤 `luaL_openlibs()`銆?- 绂佹搴擄細涓嶅紑鏀?Lua `io`銆乣os`銆乣package`銆乣debug`銆?- 璋冨害杈圭晫锛歀ua 鍙湪 Lua 绾跨▼杩愯锛屼笉鍦?ISR銆丏MA callback銆丩VGL timer 涓墽琛屻€?- 鏃堕棿灞傦細TIM4 鏄?Lua runtime 涓撶敤 1 ms timebase锛屽綋鍓?APB1 100 MHz 涓嬮厤缃负 `PSC=99`銆乣ARR=999`銆?- 璧勬簮锛歀ua heap 128 KiB锛孡ua thread stack 8 KiB锛孡ua shell stack 4 KiB銆?
## USART1 Shell

USART1 鏄?CH340 璋冭瘯鍙ｏ紝shell 鍙皟鐢?Lua service C API锛屼笉鎵ц浠绘剰 Lua 浠ｇ爜銆?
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

璺緞瑙勫垯锛?- 鑴氭湰鏍圭洰褰曞浐瀹氫负 `1:/lua` 鍜?`1:/tmp/lua`銆?- 鐩稿璺緞榛樿鏄犲皠鍒?`1:/lua`銆?- 鎷掔粷 `..`銆佸弽鏂滄潬銆佹帶鍒跺瓧绗︺€侀潪鐧藉悕鍗曟牴鐩綍鍜岄潪 `.lua` 涓婁紶/鍒犻櫎鐩爣銆?- `lua put` 浣跨敤 size + CRC32 + 鍒嗗潡 ACK锛涘厛鍐?`<target>.part`锛屾牎楠屾垚鍔熷悗 rename銆?- 鍗曡剼鏈笂浼犱笂闄?32 KiB锛涢粯璁ゆ嫆缁濊鐩栵紝甯?`force` 鎵嶈鐩栥€?
## AIWB2 WiFi Lua Service

WiFi Lua service 鏄?USART1 shell 涔嬪鐨勮繙绋嬭繍缁村叆鍙ｏ紝浣跨敤 AIWB2銆乁SART2 RX DMA銆丄T parser 鍜?TCP server transport銆傚畠涓嶅仛 HTTP銆佷笉鍋?Lua REPL銆佷笉鎵ц TCP 鍗虫椂 Lua 浠ｇ爜锛涗笂浼犺剼鏈繀椤昏惤鐩樸€丆RC32 鏍￠獙骞堕€氳繃鐧藉悕鍗曡矾寰勬鏌ュ悗锛屾墠鑳界敤 `LUA:RUN` 閫夋嫨杩愯銆?
鍚敤鏂瑰紡锛?
```powershell
cmake --preset Debug -DAIWB2_LUA_SERVICE=1 -DAIWB2_TCP_TEST_MODE=2 -DAIWB2_TCP_TEST_STA_SSID="<ssid>" -DAIWB2_TCP_TEST_STA_PASSWORD="<password>"
cmake --build --preset Debug
```

TCP 绔彛榛樿 `5000`锛岄鐗堥粯璁?STA 妯″紡锛屽嚟鎹粛鐢?CMake 缂栬瘧鏈熷彉閲忔彁渚涖€傚熀纭€鍛戒护鍖呮嫭锛?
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

PC 涓婁紶宸ュ叿锛?
```powershell
python tools/lua_wifi_upload.py --host 192.168.1.102 --path 1:/tmp/lua/test.lua --force test.lua
python tools/lua_wifi_upload.py --host 192.168.1.102 --path 1:/lua/main.lua --force --run --timeout-ms 5000 main.lua
```

WiFi 涓?USART1 shell 鍏辩敤 Lua service 鐘舵€佷徊瑁併€侺ua 姝ｅ湪 `LOADING`/`RUNNING` 鎴栧凡鏈変笂浼犱細璇濇椂锛屾柊鐨勪笂浼?杩愯璇锋眰杩斿洖 busy銆傚畬鏁村崗璁拰 GDB 鍙橀噺瑙?`docs/WIFI_LUA_SERVICE.md`銆?
## Lua 鍩虹 API

- `print(...)`锛氳緭鍑哄埌 USART1锛屽苟鍐欏叆 Lua log ring銆?- `mcu.sleep_ms(ms)`锛氶樆濉?Lua 绾跨▼锛屼笉闃诲 GUI/backend 绾跨▼銆?- `mcu.ticks()`锛氳繑鍥?runtime tick銆?- `led.set(index, bool)`銆乣led.toggle(index)`锛氭帶鍒?LED0/LED1銆?- `script.roots()`銆乣script.list(path)`銆乣script.set_default(path)`銆乣script.run_next(path, timeout_ms)`锛氬彈闄愯剼鏈鐞?API銆?
閫氶亾瑙勫垯锛?- 鏂拌剼鏈帹鑽愪娇鐢ㄥ瓧绗︿覆锛歚"ch1"`銆乣"ch2"`銆?- 鏁板瓧閫氶亾鍙寜浠櫒闈㈡澘涔犳儻鏀寔 `1`銆乣2`銆?- 鏃х殑 `0/1` 閫氶亾鍏煎閫昏緫宸茬粡鍒犻櫎銆?
## 浠櫒 API

鎵€鏈夋帶鍒跺懡浠ら粯璁ゆ彁浜ゅ嵆杩斿洖 `{ ok, seq, result }`锛屼笉闃诲绛夊緟纭欢瀹屾垚銆傞渶瑕侀棴鐜椂锛岃皟鐢ㄥ搴旀ā鍧楃殑 `status(seq)` 鎴?`wait(seq, timeout_ms)`銆?
缁熶竴鐘舵€佽繑鍥炲瓧娈碉細
- `ok`锛氬彧鏈?ACKED 鏃朵负 true銆?- `seq`锛氬懡浠ゅ簭鍙枫€?- `state`锛歚"pending"`銆乣"acked"`銆乣"rejected"`銆乣"timeout"` 绛夈€?- `result`銆乣backend_code`銆乣actual_value`銆乣updated_ms`銆?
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

`awg.configure()` 閫愰」鎻愪氦锛岃繑鍥炵粨鏋滄暟缁勶紱宸叉彁浜ら」涓嶅洖婊氥€?
### OSC

```lua
osc.run(true)
osc.stop()
osc.single()
osc.auto("ch1")                  -- 闈㈡澘 Auto 鍔ㄤ綔锛屼笉绛夊悓 trigger auto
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

`osc.measure()` 璇诲彇 `ui_backend_data` 褰撳墠缂撳瓨鍊硷紝涓嶇洿鎺ョ瓑寰呴噰闆嗗畬鎴愩€傛湰闃舵涓嶅紑鏀?OSC 娉㈠舰鏁扮粍璇诲彇銆?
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

LCR backend 绗竴鐗堜笉鐩存帴璁块棶 HAL/BSP锛涙帶鍒跺懡浠ゆ洿鏂?`ui_backend_data` 缂撳瓨骞?ACK銆俙lcr.open_cal()` / `lcr.short_cal()` 鍦ㄧ‖浠舵牎鍑嗘祦绋嬫帴鍏ュ墠杩斿洖 rejected/unsupported锛屼笉浼鎴愬姛銆?
`lcr.write_result()` 鏄寮忚兘鍔涳紝琛ㄧず Lua 鍙互浣滀负 LCR 娴嬮噺缁撴灉鐢熶骇鑰呫€傚瓧娈电櫧鍚嶅崟涓?`primary`銆乣primary_value`銆乣q`銆乣d`銆乣esr`銆乣z`銆乣theta`锛沗primary_value` 蹇呭～锛岃緟鍔╁瓧娈电己鐪佹椂娌跨敤褰撳墠缂撳瓨鍊笺€?
## 绀轰緥鑴氭湰

浠撳簱鍐呯ず渚嬩綅浜?`docs/lua_examples/`锛?
```text
awg_50k_5v_sine.lua
awg_configure_both.lua
osc_single_measure.lua
osc_auto_setup.lua
lcr_configure_read.lua
lcr_write_result_demo.lua
```

涓婁紶骞惰繍琛岀ず渚嬶細

```powershell
python tools/lua_uart_upload.py --port COM3 --path 1:/tmp/lua/osc_single_measure.lua --force --run --timeout-ms 5000 docs/lua_examples/osc_single_measure.lua
```

## 鍙娴嬫€?
- GDB 鍙橀噺锛歚g_lua_status`銆乣g_lua_run_count`銆乣g_lua_last_error[]`銆乣g_lua_last_output[]`銆乣g_lua_heap_used/free/max_used`銆?- Shell 鐘舵€侊細`lua status`銆乣lua heap`銆乣lua history`銆?- 鏃ュ織 ring锛歚print()` 鍚屾椂杈撳嚭 USART1 鍜?Lua log ring锛涘彲鐢?`lua log tail [n]`銆乣lua log clear`銆乣lua log stats` 鏌ョ湅銆?- 杩愯鍘嗗彶锛氭渶杩?8 娆?run/selftest锛屽寘鍚簭鍙枫€佽剼鏈矾寰勩€佹渶缁堢姸鎬併€佸紑濮嬫椂闂淬€佽€楁椂銆乭eap max 鍜岄敊璇憳瑕併€?
## 楠岃瘉娓呭崟

- Debug/Release 鏋勫缓閫氳繃銆?- 鏈€缁?ELF 涓嶉摼鎺?`luaopen_io`銆乣luaopen_os`銆乣luaopen_package`銆乣luaopen_debug` 鎴?`luaL_openlibs`銆?- `lua selftest` 瑕嗙洊 `awg.configure()`銆乣osc.configure()`銆乣osc.single/status/wait`銆乣osc.auto()`銆乣lcr.configure()`銆乣lcr.write_result()`銆乣lcr.read()`銆?- 涓插彛涓婁紶骞惰繍琛?AWG/OSC/LCR 绀轰緥鑴氭湰锛岀‘璁ゅ懡浠?seq 鍙?status/wait锛岄敊璇矾寰勮繑鍥炲彲璇婚敊璇〃銆?- Lua timeout/stop 鑳戒腑鏂瓑寰呭瀷 API锛孏UI銆丩ED銆乥ackend 绾跨▼缁х画杩愯銆?
## 闈炵洰鏍?
- 涓嶅仛 USART1 Lua REPL銆?- 涓嶅紑鏀?Lua 浠绘剰鏂囦欢 IO銆?- 涓嶅紑鏀?Lua `io/os/package/debug`銆?- 涓嶅厑璁?Lua 鐩存帴璁块棶 HAL/BSP/瀵勫瓨鍣ㄣ€?- 涓嶆妸 SD NAND 鍏ㄧ洏鏆撮湶缁?shell 鏂囦欢鍛戒护鎴?Lua 鑴氭湰銆?
