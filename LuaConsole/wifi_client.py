from __future__ import annotations

import re
import socket
import time
import zlib
from dataclasses import dataclass
from pathlib import Path


READY_RE = re.compile(r"READY\s+chunk=(\d+)\s+size=(\d+)")
NEXT_RE = re.compile(r"NEXT\s+offset=(\d+)\s+chunk=(\d+)")


class LuaConsoleError(RuntimeError):
    pass


@dataclass(frozen=True)
class UploadResult:
    target_path: str
    size: int
    crc32: int
    response: str


class WifiLuaClient:
    def __init__(self, host: str, port: int = 5000, timeout_s: float = 10.0):
        self.host = host
        self.port = port
        self.timeout_s = timeout_s
        self.sock: socket.socket | None = None
        self.rx = bytearray()

    def __enter__(self) -> "WifiLuaClient":
        self.connect()
        return self

    def __exit__(self, *_exc: object) -> None:
        self.close()

    def connect(self) -> None:
        if self.sock is not None:
            return
        self.sock = socket.create_connection((self.host, self.port), timeout=self.timeout_s)
        self.sock.settimeout(self.timeout_s)

    def close(self) -> None:
        if self.sock is not None:
            self.sock.close()
            self.sock = None
        self.rx.clear()

    def send_line(self, line: str) -> None:
        self.connect()
        assert self.sock is not None
        self.sock.sendall((line.rstrip("\r\n") + "\n").encode("ascii"))

    def send_raw(self, data: bytes) -> None:
        self.connect()
        assert self.sock is not None
        self.sock.sendall(data)

    def read_line(self, timeout_s: float | None = None) -> str:
        self.connect()
        assert self.sock is not None
        deadline = time.monotonic() + (self.timeout_s if timeout_s is None else timeout_s)
        while time.monotonic() < deadline:
            nl = self.rx.find(b"\n")
            if nl >= 0:
                raw = self.rx[:nl + 1]
                del self.rx[:nl + 1]
                return raw.decode("utf-8", errors="replace").strip()
            try:
                chunk = self.sock.recv(512)
            except socket.timeout:
                continue
            if not chunk:
                raise LuaConsoleError("connection closed by target")
            self.rx.extend(chunk)
        raise LuaConsoleError("timed out waiting for target response")

    def command(self, line: str, timeout_s: float | None = None) -> str:
        self.send_line(line)
        return self.read_line(timeout_s)

    def read_multiline_command(self, line: str, timeout_s: float | None = None) -> str:
        self.send_line(line)
        return self.read_available(timeout_s)

    def read_available(self, timeout_s: float | None = None) -> str:
        self.connect()
        assert self.sock is not None
        deadline = time.monotonic() + (self.timeout_s if timeout_s is None else timeout_s)
        idle_deadline: float | None = None
        data = bytearray()
        old_timeout = self.sock.gettimeout()
        self.sock.settimeout(0.1)
        try:
            while time.monotonic() < deadline:
                if idle_deadline is not None and time.monotonic() >= idle_deadline:
                    break
                try:
                    chunk = self.sock.recv(4096)
                except socket.timeout:
                    continue
                if not chunk:
                    break
                data.extend(chunk)
                idle_deadline = time.monotonic() + 0.25
        finally:
            self.sock.settimeout(old_timeout)
        return data.decode("utf-8", errors="replace").strip()

    def ping(self) -> str:
        response = self.command("PING")
        if not response.startswith("OK"):
            raise LuaConsoleError(response)
        return response

    def status(self) -> str:
        response = self.command("STATUS")
        if not response.startswith("OK"):
            raise LuaConsoleError(response)
        return response

    def lua_status(self) -> str:
        response = self.command("LUA:STATUS")
        if not response.startswith("OK"):
            raise LuaConsoleError(response)
        return response

    def lua_history(self) -> str:
        return self.read_multiline_command("LUA:HISTORY")

    def lua_log_tail(self, n: int = 2048) -> str:
        return self.read_multiline_command(f"LUA:LOG TAIL {n}")

    def run(self, target_path: str, timeout_ms: int = 0) -> str:
        line = f"LUA:RUN {target_path}"
        if timeout_ms:
            line += f" timeout={timeout_ms}"
        response = self.command(line)
        if not response.startswith("OK"):
            raise LuaConsoleError(response)
        return response

    def upload(self, local_path: Path, target_path: str, force: bool = True) -> UploadResult:
        payload = local_path.read_bytes()
        crc = zlib.crc32(payload) & 0xFFFFFFFF
        line = f"LUA:PUT {target_path} size={len(payload)} crc=0x{crc:08x}"
        if force:
            line += " force"

        self.send_line(line)
        ready = self.read_line()
        if ready.startswith("ERR"):
            raise LuaConsoleError(ready)
        match = READY_RE.search(ready)
        if not match:
            raise LuaConsoleError(f"unexpected upload response: {ready}")

        chunk_size = int(match.group(1))
        target_size = int(match.group(2))
        if target_size != len(payload):
            raise LuaConsoleError(f"target reported size {target_size}, expected {len(payload)}")

        offset = 0
        while offset < len(payload):
            end = min(offset + chunk_size, len(payload))
            self.send_raw(payload[offset:end])
            offset = end
            if offset < len(payload):
                next_line = self.read_line()
                if next_line.startswith("ERR"):
                    raise LuaConsoleError(next_line)
                match = NEXT_RE.search(next_line)
                if not match:
                    raise LuaConsoleError(f"unexpected chunk response: {next_line}")
                next_offset = int(match.group(1))
                chunk_size = int(match.group(2))
                if next_offset != offset:
                    raise LuaConsoleError(f"target requested offset {next_offset}, expected {offset}")

        while True:
            response = self.read_line()
            if response.startswith("OK "):
                return UploadResult(target_path, len(payload), crc, response)
            if response.startswith("ERR"):
                raise LuaConsoleError(response)
