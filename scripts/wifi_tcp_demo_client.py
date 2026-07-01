#!/usr/bin/env python3
"""TCP client and load tester for the ESP8266 TCP control demo."""

from __future__ import annotations

import argparse
import socket
import statistics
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

    def __enter__(self) -> DemoClient:
        self.connect()
        return self

    def __exit__(self, *_exc: object) -> None:
        self.close()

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
                raise ConnectionError("connection closed before response")
            data.extend(chunk)
        return data.decode("ascii", errors="replace").rstrip("\r\n")


def send_command_once(host: str, port: int, command: str, timeout: float) -> str:
    with DemoClient(host, port, timeout) as client:
        return client.send_command(command)


def send_sequence(client: DemoClient, commands: tuple[str, ...], delay: float) -> int:
    status = 0
    for command in commands:
        try:
            start = time.perf_counter()
            response = client.send_command(command)
            elapsed_ms = (time.perf_counter() - start) * 1000.0
        except (TimeoutError, OSError, ConnectionError) as exc:
            print(f"{command} -> ERROR {exc}")
            status = 1
            continue
        print(f"{command} -> {response} ({elapsed_ms:.1f} ms)")
        if len(commands) > 1 and delay > 0:
            time.sleep(delay)
    return status


def run_interactive(host: str, port: int, timeout: float, delay: float, once_per_command: bool) -> int:
    print(f"Target: {host}:{port}")
    print("Enter commands, 'demo' for a sample sequence, or 'quit' to exit.")
    client = DemoClient(host, port, timeout)
    try:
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

            if once_per_command:
                for item in commands:
                    with DemoClient(host, port, timeout) as one_shot:
                        send_sequence(one_shot, (item,), 0.0)
                    if len(commands) > 1 and delay > 0:
                        time.sleep(delay)
            else:
                status = send_sequence(client, commands, delay)
                if status != 0:
                    client.close()
    finally:
        client.close()


def run_load(host: str,
             port: int,
             timeout: float,
             command: str,
             count: int,
             rate: float) -> int:
    interval = 1.0 / rate if rate > 0 else 0.0
    latencies: list[float] = []
    errors = 0
    started = time.perf_counter()

    with DemoClient(host, port, timeout) as client:
        for index in range(count):
            target_time = started + (index * interval)
            sleep_for = target_time - time.perf_counter()
            if sleep_for > 0:
                time.sleep(sleep_for)

            try:
                before = time.perf_counter()
                response = client.send_command(command)
                elapsed_ms = (time.perf_counter() - before) * 1000.0
                latencies.append(elapsed_ms)
                if not (response.startswith("OK") or response.startswith("ERR")):
                    errors += 1
                    print(f"{index + 1}: unexpected response: {response}")
            except (TimeoutError, OSError, ConnectionError) as exc:
                errors += 1
                print(f"{index + 1}: ERROR {exc}")
                client.close()
                client.connect()

    total_s = time.perf_counter() - started
    ok = count - errors
    print(f"sent={count} ok={ok} errors={errors} elapsed={total_s:.2f}s")
    if latencies:
        p95 = statistics.quantiles(latencies, n=20)[18] if len(latencies) >= 20 else max(latencies)
        print(
            f"latency_ms min={min(latencies):.1f} "
            f"mean={statistics.mean(latencies):.1f} "
            f"p95={p95:.1f} max={max(latencies):.1f}"
        )
    return 0 if errors == 0 else 1


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="192.168.4.1", help="ESP8266 TCP server IP")
    parser.add_argument("--port", type=int, default=5000, help="TCP server port")
    parser.add_argument("--timeout", type=float, default=5.0, help="socket timeout in seconds")
    parser.add_argument("--delay", type=float, default=0.0,
                        help="delay between multiple commands in seconds")
    parser.add_argument("--once-per-command", action="store_true",
                        help="open a fresh TCP connection for each command")
    parser.add_argument("--count", type=int, default=0,
                        help="load-test count; 0 disables load test")
    parser.add_argument("--rate", type=float, default=20.0,
                        help="load-test target command rate in Hz")
    parser.add_argument("--load-command", default="PING",
                        help="command used by --count load test")
    parser.add_argument("commands", nargs="*", help="commands to send; omit for interactive mode")
    args = parser.parse_args(argv)

    if args.count > 0:
        return run_load(args.host, args.port, args.timeout,
                        args.load_command, args.count, args.rate)

    if not args.commands:
        return run_interactive(args.host, args.port, args.timeout,
                               args.delay, args.once_per_command)

    if args.commands == ["demo"]:
        commands = DEFAULT_COMMANDS
    else:
        commands = tuple(args.commands)

    if args.once_per_command:
        status = 0
        for command in commands:
            with DemoClient(args.host, args.port, args.timeout) as client:
                status |= send_sequence(client, (command,), 0.0)
            if len(commands) > 1 and args.delay > 0:
                time.sleep(args.delay)
        return status

    with DemoClient(args.host, args.port, args.timeout) as client:
        return send_sequence(client, commands, args.delay)


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
