#!/usr/bin/env python3
"""Local debug-injection client for AWG_OSC HostUI (stdlib only).

Talks the line protocol served by HostUI on 127.0.0.1:5001
(see HostUI/control/control_server.h). This manipulates the LOCAL mock
backend's LCR display values — it does not touch the remote device
(for that, see remote_smoke.py / the stubbed HostUI/remote/ layer).

Examples:
    python sim_ctl.py ping
    python sim_ctl.py set --primary 100e-9 --q 12.5
    python sim_ctl.py set --esr 0.5
    python sim_ctl.py drift on
    python sim_ctl.py get
    python sim_ctl.py raw "LCR:SET theta=-45"
"""

import argparse
import socket
import sys

DEFAULT_HOST = "127.0.0.1"
DEFAULT_PORT = 5001

LCR_FIELDS = ("primary", "q", "d", "esr", "z", "theta")


def send_line(host: str, port: int, line: str, timeout: float = 3.0) -> str:
    with socket.create_connection((host, port), timeout=timeout) as sock:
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
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("ping", help="connectivity check")
    sub.add_parser("get", help="read currently displayed LCR values")

    p_set = sub.add_parser("set", help="inject LCR readings (freezes drift)")
    for field in LCR_FIELDS:
        p_set.add_argument(f"--{field}", type=float, default=None,
                           help=f"{field} in SI base units")

    p_drift = sub.add_parser("drift", help="toggle drift around the baseline")
    p_drift.add_argument("state", choices=["on", "off"])

    p_raw = sub.add_parser("raw", help="send a raw protocol line")
    p_raw.add_argument("line")

    args = parser.parse_args()

    if args.cmd == "ping":
        line = "PING"
    elif args.cmd == "get":
        line = "LCR:GET"
    elif args.cmd == "drift":
        line = f"LCR:DRIFT {args.state.upper()}"
    elif args.cmd == "raw":
        line = args.line
    else:  # set
        pairs = [f"{f}={getattr(args, f):.9g}" for f in LCR_FIELDS
                 if getattr(args, f) is not None]
        if not pairs:
            parser.error("set: give at least one of " +
                         ", ".join(f"--{f}" for f in LCR_FIELDS))
        line = "LCR:SET " + " ".join(pairs)

    try:
        response = send_line(args.host, args.port, line)
    except OSError as exc:
        print(f"connection failed ({args.host}:{args.port}): {exc}",
              file=sys.stderr)
        return 1

    print(response)
    return 0 if not response.startswith("ERR") else 2


if __name__ == "__main__":
    sys.exit(main())
