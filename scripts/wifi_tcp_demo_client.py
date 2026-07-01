#!/usr/bin/env python3
"""Small TCP client for the ESP8266 TCP control demo."""

from __future__ import annotations

import argparse
import socket
import sys
import time


DEFAULT_COMMANDS = (
    "PING",
    "STATUS",
    "OSC:RUN=1",
    "OSC:CH1:SCALE=0.5",
    "OSC:TIME:SCALE=0.001",
    "AWG:CH1:FREQ=1000",
    "AWG:CH1:VPP=2.5",
    "LCR:EN=1",
)


class DemoClient:
    def __init__(self, host: str, port: int, timeout: float) -> None:
        self.host = host
        self.port = port
        self.timeout = timeout
        self.sock: socket.socket | None = None

    def connect(self) -> None:
        if self.sock is not None:
            return
        self.sock = socket.create_connection((self.host, self.port), timeout=self.timeout)
        self.sock.settimeout(self.timeout)

    def close(self) -> None:
        if self.sock is not None:
            self.sock.close()
            self.sock = None

    def send_command(self, command: str) -> str:
        self.connect()
        assert self.sock is not None
        line = command.rstrip("\r\n") + "\n"
        self.sock.sendall(line.encode("ascii"))
        data = bytearray()
        while not data.endswith(b"\n"):
            chunk = self.sock.recv(256)
            if not chunk:
                self.close()
                break
            data.extend(chunk)
        return data.decode("ascii", errors="replace").rstrip("\r\n")


def send_command_once(host: str, port: int, command: str, timeout: float) -> str:
    line = command.rstrip("\r\n") + "\n"
    with socket.create_connection((host, port), timeout=timeout) as sock:
        sock.settimeout(timeout)
        sock.sendall(line.encode("ascii"))
        data = bytearray()
        while not data.endswith(b"\n"):
            chunk = sock.recv(256)
            if not chunk:
                break
            data.extend(chunk)
    return data.decode("ascii", errors="replace").rstrip("\r\n")


def run_interactive(host: str, port: int, timeout: float, delay: float) -> int:
    print(f"Target: {host}:{port}")
    print("Enter commands, 'demo' for a sample sequence, or 'quit' to exit.")
    while True:
        try:
            command = input("> ").strip()
        except (EOFError, KeyboardInterrupt):
            print()
            return 0

        if not command:
            continue
        if command.lower() in {"quit", "exit"}:
            return 0
        if command.lower() == "demo":
            commands = DEFAULT_COMMANDS
        else:
            commands = (command,)

        for item in commands:
            try:
                response = send_command_once(host, port, item, timeout)
            except TimeoutError:
                print(f"{item} -> ERROR timeout")
                continue
            except OSError as exc:
                print(f"{item} -> ERROR {exc}")
                continue
            print(f"{item} -> {response}")
            if len(commands) > 1 and delay > 0:
                time.sleep(delay)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="192.168.4.1", help="ESP8266 TCP server IP")
    parser.add_argument("--port", type=int, default=5000, help="TCP server port")
    parser.add_argument("--timeout", type=float, default=5.0, help="socket timeout in seconds")
    parser.add_argument("--delay", type=float, default=2.0,
                        help="delay between multiple commands in seconds")
    parser.add_argument("commands", nargs="*", help="commands to send; omit for interactive mode")
    args = parser.parse_args(argv)

    if not args.commands:
        return run_interactive(args.host, args.port, args.timeout, args.delay)

    status = 0
    for command in args.commands:
        try:
            response = send_command_once(args.host, args.port, command, args.timeout)
        except TimeoutError:
            print(f"{command} -> ERROR timeout")
            status = 1
            continue
        except OSError as exc:
            print(f"{command} -> ERROR {exc}")
            status = 1
            continue
        print(f"{command} -> {response}")
        if len(args.commands) > 1 and args.delay > 0:
            time.sleep(args.delay)
    return status


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
