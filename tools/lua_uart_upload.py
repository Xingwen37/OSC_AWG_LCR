#!/usr/bin/env python3
import argparse
import re
import sys
import time
import zlib

try:
    import serial
except ImportError as exc:
    raise SystemExit("pyserial is required: pip install pyserial") from exc


READY_RE = re.compile(r"READY\s+chunk=(\d+)\s+size=(\d+)")
NEXT_RE = re.compile(r"NEXT\s+offset=(\d+)\s+chunk=(\d+)")


def read_line(port, timeout_s):
    deadline = time.monotonic() + timeout_s
    data = bytearray()
    while time.monotonic() < deadline:
        ch = port.read(1)
        if not ch:
            continue
        data += ch
        if ch == b"\n":
            return data.decode("utf-8", errors="replace").strip()
    raise TimeoutError("timed out waiting for target")


def wait_match(port, regex, timeout_s, echo):
    while True:
        line = read_line(port, timeout_s)
        if echo and line:
            print(line)
        match = regex.search(line)
        if match:
            return match, line
        if "failed" in line.lower() or "refused" in line.lower() or "error" in line.lower():
            raise RuntimeError(line)


def main():
    parser = argparse.ArgumentParser(description="Upload a Lua script through the USART1 Lua shell.")
    parser.add_argument("file", help="Local Lua file to upload")
    parser.add_argument("--port", required=True, help="Serial port, e.g. COM3")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--path", required=True, help="Target path, e.g. 1:/tmp/lua/test.lua")
    parser.add_argument("--force", action="store_true", help="Overwrite target if it already exists")
    parser.add_argument("--run", action="store_true", help="Run the uploaded script after upload")
    parser.add_argument("--timeout-ms", type=int, default=0, help="Lua run timeout when --run is used")
    parser.add_argument("--echo", action="store_true", help="Print shell handshake lines")
    args = parser.parse_args()

    with open(args.file, "rb") as f:
        payload = f.read()

    crc = zlib.crc32(payload) & 0xFFFFFFFF
    command = f"lua put {args.path} size={len(payload)} crc=0x{crc:08x}"
    if args.force:
        command += " force"
    command += "\r\n"

    with serial.Serial(args.port, args.baud, timeout=0.1, write_timeout=3) as port:
        port.reset_input_buffer()
        port.write(command.encode("ascii"))
        match, _ = wait_match(port, READY_RE, 10, args.echo)
        chunk = int(match.group(1))
        size = int(match.group(2))
        if size != len(payload):
            raise RuntimeError(f"target reported size {size}, expected {len(payload)}")

        offset = 0
        while offset < len(payload):
            end = min(offset + chunk, len(payload))
            port.write(payload[offset:end])
            port.flush()
            offset = end
            if offset < len(payload):
                match, _ = wait_match(port, NEXT_RE, 10, args.echo)
                next_offset = int(match.group(1))
                chunk = int(match.group(2))
                if next_offset != offset:
                    raise RuntimeError(f"target requested offset {next_offset}, expected {offset}")

        while True:
            line = read_line(port, 10)
            if args.echo and line:
                print(line)
            if line.startswith("OK "):
                print(line)
                break
            if "failed" in line.lower() or "error" in line.lower() or "refused" in line.lower():
                raise RuntimeError(line)

        if args.run:
            run_cmd = f"lua run {args.path}"
            if args.timeout_ms:
                run_cmd += f" timeout={args.timeout_ms}"
            port.write((run_cmd + "\r\n").encode("ascii"))
            print(f"sent: {run_cmd}")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"lua_uart_upload: {exc}", file=sys.stderr)
        raise SystemExit(1)
