from __future__ import annotations

import argparse
import os
import shlex
import subprocess
import sys
from pathlib import Path

from prompt_toolkit import prompt
from prompt_toolkit.completion import PathCompleter, WordCompleter
from prompt_toolkit.shortcuts import confirm
from rich.console import Console
from rich.panel import Panel
from rich.table import Table
from rich.text import Text

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from core.config import LuaConsoleConfig, load_config, save_config, target_path_for
    from core.scripts import list_scripts, script_info, validate_lua_script
    from core.service import lua_history, lua_log_tail, lua_status, run_script, test_connection, upload_script
    from wifi_client import LuaConsoleError
else:
    from .core.config import LuaConsoleConfig, load_config, save_config, target_path_for
    from .core.scripts import list_scripts, script_info, validate_lua_script
    from .core.service import lua_history, lua_log_tail, lua_status, run_script, test_connection, upload_script
    from .wifi_client import LuaConsoleError


console = Console()


def confirm_no_default(message: str) -> bool:
    return confirm(message, suffix=" (y/n) ")


class AppState:
    def __init__(self, config: LuaConsoleConfig):
        self.config = config
        self.selected_script: Path | None = self._initial_script()
        self.last_target_path = ""
        self.last_status = ""

    def _initial_script(self) -> Path | None:
        if self.config.last_script:
            path = Path(self.config.last_script)
            if path.exists():
                return path.resolve()
        scripts = list_scripts(self.config)
        return scripts[0] if scripts else None


def render_header(state: AppState) -> None:
    config = state.config
    selected = str(state.selected_script) if state.selected_script else "(none)"
    target = target_path_for(config, state.selected_script) if state.selected_script else "(none)"
    lines = [
        f"Target: [bold]{config.host}:{config.port}[/bold]",
        f"Workspace: [bold]{config.workspace_path}[/bold]",
        f"Selected: [bold]{selected}[/bold]",
        f"MCU path: [bold]{target}[/bold]",
    ]
    if state.last_status:
        lines.append(f"Last: {state.last_status}")
    console.print(Panel("\n".join(lines), title="LuaConsole", border_style="cyan"))


def menu_choice() -> str:
    table = Table(show_header=False, box=None)
    table.add_column("Key", style="bold cyan", width=4)
    table.add_column("Action")
    for key, label in [
        ("1", "Connect/Test"),
        ("2", "Select Script"),
        ("3", "Edit Script"),
        ("4", "Upload Script"),
        ("5", "Run Selected Script"),
        ("6", "Lua Status"),
        ("7", "Lua Log Tail"),
        ("8", "Lua History"),
        ("9", "Settings"),
        ("q", "Quit"),
    ]:
        table.add_row(key, label)
    console.print(table)
    return prompt("Select> ", completer=WordCompleter(["1", "2", "3", "4", "5", "6", "7", "8", "9", "q"]))


def ensure_script(state: AppState) -> Path:
    if not state.selected_script:
        raise LuaConsoleError("no Lua script selected")
    return validate_lua_script(state.selected_script)


def action_test(state: AppState) -> None:
    ping, status = test_connection(state.config)
    state.last_status = status
    console.print(f"[green]{ping}[/green]")
    console.print(f"[green]{status}[/green]")


def action_select(state: AppState) -> None:
    scripts = list_scripts(state.config)
    if scripts:
        table = Table(title="Lua Scripts")
        table.add_column("#", justify="right", style="cyan")
        table.add_column("File")
        table.add_column("Bytes", justify="right")
        for idx, script in enumerate(scripts, 1):
            table.add_row(str(idx), script.name, str(script.stat().st_size))
        console.print(table)

    answer = prompt("Script number or path> ", completer=PathCompleter())
    answer = answer.strip()
    if not answer:
        return

    selected: Path
    if answer.isdigit() and 1 <= int(answer) <= len(scripts):
        selected = scripts[int(answer) - 1]
    else:
        selected = Path(answer)
        if not selected.is_absolute():
            selected = (state.config.workspace_path / selected).resolve()

    if selected.suffix.lower() != ".lua":
        raise LuaConsoleError("selected file must have .lua suffix")
    state.selected_script = selected.resolve()
    state.config.last_script = str(state.selected_script)
    save_config(state.config)
    console.print(f"[green]Selected {state.selected_script}[/green]")


def editor_command() -> str:
    lua_editor = os.environ.get("LUA_CONSOLE_EDITOR")
    if lua_editor:
        return lua_editor
    if os.name == "nt":
        return "notepad"
    env_editor = os.environ.get("EDITOR")
    if env_editor:
        return env_editor
    return "vi"


def action_edit(state: AppState) -> None:
    script = ensure_script(state)
    cmd = editor_command()
    console.print(f"Opening [bold]{script}[/bold] with [bold]{cmd}[/bold]...")
    argv = shlex.split(cmd, posix=(os.name != "nt"))
    subprocess.run([*argv, str(script)], check=False)


def upload_selected(state: AppState) -> str:
    script = ensure_script(state)
    info = script_info(state.config, script)
    console.print(
        f"Upload [bold]{script.name}[/bold] -> [bold]{info.target_path}[/bold]\n"
        f"size={info.size} crc=0x{info.crc32:08x} force=true"
    )
    if not confirm_no_default("Overwrite target if it exists?"):
        raise LuaConsoleError("upload cancelled")
    _, result = upload_script(state.config, script, force=True)
    state.last_target_path = info.target_path
    state.last_status = result.response
    console.print(f"[green]{result.response}[/green]")
    return info.target_path


def action_upload(state: AppState) -> None:
    target_path = upload_selected(state)
    if confirm_no_default("Run now?"):
        run_target(state, target_path)


def run_target(state: AppState, target_path: str) -> None:
    response = run_script(state.config, target_path)
    state.last_status = response
    console.print(f"[green]{response}[/green]")


def action_run(state: AppState) -> None:
    script = ensure_script(state)
    target_path = state.last_target_path or target_path_for(state.config, script)
    if not confirm_no_default(f"Run {target_path}?"):
        return
    run_target(state, target_path)


def action_lua_status(state: AppState) -> None:
    status = lua_status(state.config)
    state.last_status = status
    console.print(f"[green]{status}[/green]")


def action_lua_log(state: AppState) -> None:
    text = lua_log_tail(state.config, 2048)
    console.print(Panel(Text(text or "(empty)", no_wrap=False), title="Lua Log", border_style="green"))


def action_lua_history(state: AppState) -> None:
    text = lua_history(state.config)
    console.print(Panel(Text(text or "(empty)", no_wrap=False), title="Lua History", border_style="green"))


def action_settings(state: AppState) -> None:
    config = state.config
    host = prompt("Host> ", default=config.host).strip()
    port = prompt("Port> ", default=str(config.port)).strip()
    workspace = prompt("Script workspace> ", default=config.script_workspace, completer=PathCompleter()).strip()
    target_root = prompt("Target root> ", default=config.target_root).strip()
    timeout_ms = prompt("Lua timeout ms> ", default=str(config.timeout_ms)).strip()

    config.host = host or config.host
    config.port = int(port or config.port)
    config.script_workspace = workspace or config.script_workspace
    config.target_root = target_root or config.target_root
    config.timeout_ms = int(timeout_ms or config.timeout_ms)
    save_config(config)
    console.print("[green]Settings saved.[/green]")


def run_app() -> int:
    state = AppState(load_config())
    actions = {
        "1": action_test,
        "2": action_select,
        "3": action_edit,
        "4": action_upload,
        "5": action_run,
        "6": action_lua_status,
        "7": action_lua_log,
        "8": action_lua_history,
        "9": action_settings,
    }

    while True:
        console.clear()
        render_header(state)
        choice = menu_choice().strip().lower()
        if choice == "q":
            return 0
        action = actions.get(choice)
        if action is None:
            continue
        try:
            action(state)
        except Exception as exc:
            console.print(f"[red]{exc}[/red]")
        prompt("\nPress Enter to continue...")


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Interactive Lua script console for the MCU WiFi Lua service.")
    parser.add_argument("--config", action="store_true", help="Print the current config and exit")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(sys.argv[1:] if argv is None else argv)
    if args.config:
        config = load_config()
        console.print(config)
        return 0
    return run_app()


if __name__ == "__main__":
    raise SystemExit(main())
