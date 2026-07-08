from __future__ import annotations

from pathlib import Path

try:
    from ..wifi_client import LuaConsoleError, UploadResult, WifiLuaClient
except ImportError:
    from wifi_client import LuaConsoleError, UploadResult, WifiLuaClient

from .config import LuaConsoleConfig
from .scripts import ScriptInfo, script_info


def make_client(config: LuaConsoleConfig) -> WifiLuaClient:
    return WifiLuaClient(config.host, config.port, config.command_timeout_s)


def test_connection(config: LuaConsoleConfig) -> tuple[str, str]:
    with make_client(config) as client:
        return client.ping(), client.status()


def lua_status(config: LuaConsoleConfig) -> str:
    with make_client(config) as client:
        return client.lua_status()


def lua_history(config: LuaConsoleConfig) -> str:
    with make_client(config) as client:
        return client.lua_history()


def lua_log_tail(config: LuaConsoleConfig, n: int = 2048) -> str:
    with make_client(config) as client:
        return client.lua_log_tail(n)


def upload_script(config: LuaConsoleConfig, script_path: Path, force: bool = True) -> tuple[ScriptInfo, UploadResult]:
    info = script_info(config, script_path)
    with make_client(config) as client:
        result = client.upload(info.path, info.target_path, force=force)
    return info, result


def run_script(config: LuaConsoleConfig, target_path: str) -> str:
    with make_client(config) as client:
        return client.run(target_path, config.timeout_ms)


def upload_and_run_script(config: LuaConsoleConfig, script_path: Path, force: bool = True) -> tuple[ScriptInfo, UploadResult, str]:
    info, upload = upload_script(config, script_path, force=force)
    run = run_script(config, info.target_path)
    return info, upload, run
