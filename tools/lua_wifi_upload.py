#!/usr/bin/env python3
import argparse
import re
import socket
import sys
import time
import zlib


READY_RE = re.compile(r"READY\s+chunk=(\d+)\s+size=(\d+)")
NEXT_RE = re.compile(r"NEXT\s+offset=(\d+)\s+chunk=(\d+)")


class WifiLuaClient:
    def __init__(self, host, port, timeout):
        self.host = host
        self.port = port
        self.timeout = timeout
        self.sock = None
        self.rx = bytearray()

    def connect(self):
        if self.sock is not None:
            return
        self.sock = socket.create_connection((self.host, self.port), timeout=self.timeout)
        self.sock.settimeout(self.timeout)

    def close(self):
        if self.sock is not None:
            self.sock.close()
            self.sock = None

    def __enter__(self):
        self.connect()
        return self

    def __exit__(self, *_exc):
        self.close()

    def send_line(self, line):
        self.connect()
        self.sock.sendall((line.rstrip("\r\n") + "\n").encode("ascii"))

    def send_raw(self, data):
        self.connect()
        self.sock.sendall(data)

    def read_line(self, timeout):
        self.connect()
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            nl = self.rx.find(b"\n")
            if nl >= 0:
                line = self.rx[:nl + 1]
                del self.rx[:nl + 1]
                return line.decode("utf-8", errors="replace").strip()
            chunk = self.sock.recv(512)
            if not chunk:
                raise ConnectionError("connection closed")
            self.rx.extend(chunk)
        raise TimeoutError("timed out waiting for target")

    def wait_match(self, regex, timeout, echo):
        while True:
            line = self.read_line(timeout)
            if echo and line:
                print(line)
            match = regex.search(line)
            if match:
                return match, line
            if line.startswith("ERR"):
                raise RuntimeError(line)


def main():
    parser = argparse.ArgumentParser(description="Upload a Lua script through the ESP8266 WiFi Lua service.")
    parser.add_argument("file", help="Local Lua file to upload")
    parser.add_argument("--host", required=True, help="Board IP address")
    parser.add_argument("--port", type=int, default=5000)
    parser.add_argument("--timeout", type=float, default=10.0)
    parser.add_argument("--path", required=True, help="Target path, e.g. 1:/tmp/lua/test.lua")
    parser.add_argument("--force", action="store_true", help="Overwrite target if it already exists")
    parser.add_argument("--run", action="store_true", help="Run the uploaded script after upload")
    parser.add_argument("--timeout-ms", type=int, default=0, help="Lua run timeout when --run is used")
    parser.add_argument("--echo", action="store_true", help="Print service handshake lines")
    args = parser.parse_args()

    with open(args.file, "rb") as f:
        payload = f.read()

    crc = zlib.crc32(payload) & 0xFFFFFFFF
    command = f"LUA:PUT {args.path} size={len(payload)} crc=0x{crc:08x}"
    if args.force:
        command += " force"

    with WifiLuaClient(args.host, args.port, args.timeout) as client:
        client.send_line("PING")
        pong = client.read_line(args.timeout)
        if args.echo:
            print(pong)
        if not pong.startswith("OK"):
            raise RuntimeError(pong)

        client.send_line(command)
        match, _ = client.wait_match(READY_RE, args.timeout, args.echo)
        chunk = int(match.group(1))
        size = int(match.group(2))
        if size != len(payload):
            raise RuntimeError(f"target reported size {size}, expected {len(payload)}")

        offset = 0
        while offset < len(payload):
            end = min(offset + chunk, len(payload))
            client.send_raw(payload[offset:end])
            offset = end
            if offset < len(payload):
                match, _ = client.wait_match(NEXT_RE, args.timeout, args.echo)
                next_offset = int(match.group(1))
                chunk = int(match.group(2))
                if next_offset != offset:
                    raise RuntimeError(f"target requested offset {next_offset}, expected {offset}")

        while True:
            line = client.read_line(args.timeout)
            if args.echo and line:
                print(line)
            if line.startswith("OK "):
                print(line)
                break
            if line.startswith("ERR"):
                raise RuntimeError(line)

        if args.run:
            run_cmd = f"LUA:RUN {args.path}"
            if args.timeout_ms:
                run_cmd += f" timeout={args.timeout_ms}"
            client.send_line(run_cmd)
            line = client.read_line(args.timeout)
            print(line)
            if not line.startswith("OK"):
                raise RuntimeError(line)


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"lua_wifi_upload: {exc}", file=sys.stderr)
        raise SystemExit(1)
