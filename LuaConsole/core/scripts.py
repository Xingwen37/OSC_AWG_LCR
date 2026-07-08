from __future__ import annotations

import zlib
from dataclasses import dataclass
from pathlib import Path

from .config import LuaConsoleConfig, target_path_for


@dataclass(frozen=True)
class ScriptInfo:
    path: Path
    target_path: str
    size: int
    crc32: int


def list_scripts(config: LuaConsoleConfig) -> list[Path]:
    workspace = config.workspace_path
    if not workspace.exists():
        return []
    return sorted(workspace.glob("*.lua"), key=lambda p: p.name.lower())


def resolve_script(config: LuaConsoleConfig, value: str) -> Path:
    path = Path(value)
    if not path.is_absolute():
        path = (config.workspace_path / path).resolve()
    return path


def validate_lua_script(path: Path) -> Path:
    if not path.exists():
        raise FileNotFoundError(f"script does not exist: {path}")
    if path.suffix.lower() != ".lua":
        raise ValueError("selected file must have .lua suffix")
    return path.resolve()


def script_info(config: LuaConsoleConfig, script_path: Path) -> ScriptInfo:
    path = validate_lua_script(script_path)
    payload = path.read_bytes()
    return ScriptInfo(
        path=path,
        target_path=target_path_for(config, path),
        size=len(payload),
        crc32=zlib.crc32(payload) & 0xFFFFFFFF,
    )
