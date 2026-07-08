# WiFi TCP Control Demo

The old standalone TCP control/echo demo build modes were retired during the
Ai-WB2-01S migration, and the legacy WiFi driver has been removed.

Use the maintained Ai-WB2-01S Lua operations service instead:

```powershell
cmake --preset Debug `
  -DAIWB2_LUA_SERVICE=1 `
  -DAIWB2_TCP_TEST_MODE=2 `
  -DAIWB2_TCP_TEST_STA_SSID="<ssid>" `
  -DAIWB2_TCP_TEST_STA_PASSWORD="<password>"
cmake --build --preset Debug
```

The active TCP service still listens on port `5000` and keeps the PC-facing
maintenance commands stable, including `PING`, `STATUS`, `LUA:PUT`, `LUA:RUN`,
`LUA:STOP`, and `LUA:LOG`.

For details, see `docs/WIFI_LUA_SERVICE.md`.
