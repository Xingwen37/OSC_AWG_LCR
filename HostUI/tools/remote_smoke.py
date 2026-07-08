#!/usr/bin/env python3
"""Remote-device connectivity smoke test for HostUI (stdlib only).

Talks to the instrument's Ai-WB2 WiFi Lua service (default 192.168.1.105:5000,
same channel and default as LuaConsole/config.json): PING, STATUS, and one
`lcr.read()` round-trip via LUA:RUN. This is the wire that HostUI's remote/
layer (currently stubbed) will ride on.

Usage:
    python remote_smoke.py [--host 192.168.1.105] [--port 5000]

--- HostUI remote-path TODO list (see HostUI/remote/ and README) -----------
[ ] remote_link.c   : TCP connect / heartbeat / reconnect state machine
[ ] remote_backend.c: CONTROL  — ui_backend_cmd -> Lua line via LUA:RUN
                      (osc.* / awg.* / lcr.* — full table in the .c file)
[ ] remote_backend.c: READBACK — poll lcr.read / osc.measure / *.status /
                      STATUS into the local data layer
[ ] LOCAL/REMOTE mode switch + link-loss fallback
[ ] OSC waveform samples: gap on BOTH ends — the MCU Lua bindings export no
    waveform-dump function; needs a new MCU binding (or a binary side
    channel) before HostUI can display real waveforms.
-----------------------------------------------------------------------------
"""

import argparse
import socket
import sys

DEFAULT_HOST = "192.168.1.105"   # matches LuaConsole/config.json default
DEFAULT_PORT = 5000


def send_line(sock: socket.socket, line: str, timeout: float = 5.0) -> str:
    sock.settimeout(timeout)
    sock.sendall((line + "\n").encode("ascii"))
    buf = b""
    while not buf.endswith(b"\n"):
        chunk = sock.recv(1024)
        if not chunk:
            break
        buf += chunk
    return buf.decode("ascii", errors="replace").strip()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--host", default=DEFAULT_HOST)
    parser.add_argument("--port", type=int, default=DEFAULT_PORT)
    args = parser.parse_args()

    print(f"connecting to {args.host}:{args.port} ...")
    try:
        sock = socket.create_connection((args.host, args.port), timeout=5.0)
    except OSError as exc:
        print(f"FAIL: cannot connect: {exc}", file=sys.stderr)
        print("(is the device powered, on WiFi, and the Lua service running?)",
              file=sys.stderr)
        return 1

    ok = True
    with sock:
        for name, line in (
            ("PING", "PING"),
            ("STATUS", "STATUS"),
            ("lcr.read()", "LUA:RUN lcr.read()"),
        ):
            try:
                response = send_line(sock, line)
                print(f"{name:12} -> {response}")
            except OSError as exc:
                print(f"{name:12} -> FAIL: {exc}", file=sys.stderr)
                ok = False

    print("smoke test", "PASSED" if ok else "FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
