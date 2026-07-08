from __future__ import annotations

import json
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Any


APP_DIR = Path(__file__).resolve().parents[1]
REPO_ROOT = APP_DIR.parent
CONFIG_PATH = APP_DIR / "config.json"


@dataclass
class LuaConsoleConfig:
    host: str = "192.168.1.114"
    port: int = 5000
    script_workspace: str = "../docs/lua_examples"
    target_root: str = "1:/tmp/lua"
    timeout_ms: int = 5000
    command_timeout_s: float = 10.0
    last_script: str = ""

    @property
    def workspace_path(self) -> Path:
        path = Path(self.script_workspace)
        if not path.is_absolute():
            path = (APP_DIR / path).resolve()
        return path


def _coerce_config(data: dict[str, Any]) -> LuaConsoleConfig:
    defaults = asdict(LuaConsoleConfig())
    merged = defaults | {k: v for k, v in data.items() if k in defaults}
    merged["port"] = int(merged["port"])
    merged["timeout_ms"] = int(merged["timeout_ms"])
    merged["command_timeout_s"] = float(merged["command_timeout_s"])
    return LuaConsoleConfig(**merged)


def load_config() -> LuaConsoleConfig:
    if not CONFIG_PATH.exists():
        config = LuaConsoleConfig()
        save_config(config)
        return config

    try:
        with CONFIG_PATH.open("r", encoding="utf-8") as f:
            return _coerce_config(json.load(f))
    except (OSError, json.JSONDecodeError, TypeError, ValueError):
        return LuaConsoleConfig()


def save_config(config: LuaConsoleConfig) -> None:
    CONFIG_PATH.parent.mkdir(parents=True, exist_ok=True)
    with CONFIG_PATH.open("w", encoding="utf-8") as f:
        json.dump(asdict(config), f, indent=2)
        f.write("\n")


def target_path_for(config: LuaConsoleConfig, script_path: Path) -> str:
    return f"{config.target_root.rstrip('/')}/{script_path.name}"
