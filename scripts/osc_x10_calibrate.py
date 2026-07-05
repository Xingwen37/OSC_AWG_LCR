#!/usr/bin/env python3
"""Collect and fit OSC x10 voltage calibration data.

The script controls a Siglent SDG1032X through VISA and reads MCU-side OSC
measurement values through arm-none-eabi-gdb/OpenOCD. It does not patch
firmware constants; copy the printed gain/offset into
User_UI/common/osc_voltage_map.c after reviewing the CSV.
"""

from __future__ import annotations

import argparse
import csv
import re
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

import numpy as np
import pyvisa


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_ELF = ROOT / "Appli" / "build" / "Debug" / "AWG_OSC_Appli.elf"
DEFAULT_GDB = Path(r"D:\ST\STM32CubeCLT_1.21.0\GNU-tools-for-STM32\bin\arm-none-eabi-gdb.exe")
SIGLENT_USB_PREFIX = "USB0::0xF4EC::0x1103"

UI_BACKEND_DOMAIN_OSC = 1
UI_CH_1 = 0
UI_CH_2 = 1

CMD_OSC_SET_INPUT_RANGE = 13
CMD_OSC_SET_MEAS_TYPES = 15
CMD_OSC_SINGLE = 16
CMD_OSC_AUTO = 17

OSC_MEAS_BTN_V_MIN = 1
OSC_MEAS_BTN_V_MAX = 2
OSC_MEAS_BTN_V_PP = 4
OSC_MEAS_MASK_MIN_MAX_VPP = (1 << 1) | (1 << 2) | (1 << 4)

CURRENT_X10_GAIN = 1.03171417
CURRENT_X10_OFFSET = -0.15217781
CURRENT_X10_GAIN_CH2 = 1.02805504
CURRENT_X10_OFFSET_CH2 = -0.08995481


@dataclass
class Measurement:
    vpp_set: float
    offset_set: float
    ch: int
    expected_min: float
    expected_max: float
    expected_vpp: float
    measured_min: float
    measured_max: float
    measured_vpp: float


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", type=Path, default=DEFAULT_ELF)
    parser.add_argument("--gdb", type=Path, default=DEFAULT_GDB)
    parser.add_argument("--gdb-target", default="localhost:3333")
    parser.add_argument("--siglent-resource", default="")
    parser.add_argument("--frequency", type=float, default=25_000.0)
    parser.add_argument("--vpp", type=float, nargs="*", default=[2.0, 4.0, 6.0, 7.0, 8.0, 9.0])
    parser.add_argument("--offset", type=float, nargs="*", default=[0.0, 1.0, -1.0])
    parser.add_argument("--settle-s", type=float, default=0.25)
    parser.add_argument("--auto-wait-s", type=float, default=3.0)
    parser.add_argument("--single-wait-s", type=float, default=1.0)
    parser.add_argument("--poll-s", type=float, default=0.25)
    parser.add_argument("--retries", type=int, default=3)
    parser.add_argument("--out", type=Path, default=ROOT / "build" / "osc_x10_calibration.csv")
    parser.add_argument("--dry-run", action="store_true")
    return parser.parse_args()


def find_siglent_resource(resource: str) -> str:
    rm = pyvisa.ResourceManager()
    if resource:
        return resource
    for item in rm.list_resources():
        if item.startswith(SIGLENT_USB_PREFIX):
            return item
    raise RuntimeError("Siglent SDG1032X VISA resource not found")


def open_siglent(resource: str):
    rm = pyvisa.ResourceManager()
    inst = rm.open_resource(resource)
    inst.timeout = 2000
    idn = inst.query("*IDN?").strip()
    if "SDG" not in idn and "Siglent" not in idn:
        raise RuntimeError(f"Unexpected instrument for Siglent resource: {idn}")
    print(f"Siglent: {idn}")
    return inst


def set_siglent_sine(inst, frequency: float, vpp: float, offset: float) -> None:
    for ch in (1, 2):
        inst.write(f"C{ch}:BSWV WVTP,SINE,FRQ,{frequency},AMP,{vpp},OFST,{offset}")
        inst.write(f"C{ch}:OUTP ON")


def run_gdb(args: argparse.Namespace, commands: list[str], timeout: float = 10.0) -> str:
    cmd = [
        str(args.gdb),
        "-q",
        "-nx",
        str(args.elf),
        "-ex",
        f"target remote {args.gdb_target}",
    ]
    for command in commands:
        if command == "detach":
            cmd.extend(["-ex", "monitor resume"])
        cmd.extend(["-ex", command])
    proc = subprocess.run(cmd, cwd=ROOT, text=True, capture_output=True, timeout=timeout)
    if proc.returncode != 0:
        raise RuntimeError(f"gdb failed\nSTDOUT:\n{proc.stdout}\nSTDERR:\n{proc.stderr}")
    return proc.stdout + proc.stderr


def gdb_call_async(args: argparse.Namespace, expr: str, wait_s: float) -> None:
    run_gdb(args, [f"call {expr}", "detach", "quit"], timeout=10.0)
    time.sleep(wait_s)


def gdb_call_float(args: argparse.Namespace, expr: str) -> float:
    out = run_gdb(args, [f"call {expr}", "detach", "quit"], timeout=10.0)
    matches = re.findall(r"\$\d+\s+=\s+([-+0-9.eE]+)", out)
    if not matches:
        matches = re.findall(r"=\s+([-+0-9.eE]+)", out)
    if not matches:
        raise RuntimeError(f"Unable to parse gdb float output for {expr}:\n{out}")
    return float(matches[-1])


def gdb_print_float(args: argparse.Namespace, expr: str) -> float:
    out = run_gdb(args, [f"p {expr}", "detach", "quit"], timeout=10.0)
    matches = re.findall(r"\$\d+\s+=\s+([-+0-9.eE]+)", out)
    if not matches:
        matches = re.findall(r"=\s+([-+0-9.eE]+)", out)
    if not matches:
        raise RuntimeError(f"Unable to parse gdb float output for {expr}:\n{out}")
    return float(matches[-1])


def gdb_print_int(args: argparse.Namespace, expr: str) -> int:
    out = run_gdb(args, [f"p {expr}", "detach", "quit"], timeout=10.0)
    matches = re.findall(r"\$\d+\s+=\s+([-+0-9]+)", out)
    if not matches:
        matches = re.findall(r"=\s+([-+0-9]+)", out)
    if not matches:
        enum_match = re.findall(r"\$\d+\s+=\s+[A-Za-z_][A-Za-z0-9_]*", out)
        if enum_match:
            return -1
        raise RuntimeError(f"Unable to parse gdb integer output for {expr}:\n{out}")
    return int(matches[-1])


def submit_backend(args: argparse.Namespace, cmd_type: int, ch: int, value_f32: float,
                   value_i32: int, value_u32: int, wait_s: float) -> None:
    expr = (
        f"ui_backend_cmd_submit_value({UI_BACKEND_DOMAIN_OSC}, {cmd_type}, "
        f"{ch}, 0, {value_f32}, {value_i32}, {value_u32})"
    )
    gdb_call_async(args, expr, wait_s)


def wait_wave_version_after(args: argparse.Namespace, previous: int, timeout_s: float) -> int:
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        time.sleep(args.poll_s)
        current = gdb_print_int(args, "s_wave_version")
        if current != previous:
            return current
    status = gdb_print_int(args, "s_state.acq_status")
    pending = gdb_print_int(args, "ui_backend_cmd_pending_count()")
    raise RuntimeError(
        f"Waveform did not refresh within {timeout_s:.1f}s "
        f"(previous version {previous}, acq_status {status}, pending {pending})"
    )


def prepare_mcu_for_x10_measure(args: argparse.Namespace) -> None:
    for ch in (UI_CH_1, UI_CH_2):
        submit_backend(args, CMD_OSC_SET_INPUT_RANGE, ch, 10.0, 10, 10, 0.2)
        submit_backend(args, CMD_OSC_SET_MEAS_TYPES, ch, 0.0,
                       OSC_MEAS_MASK_MIN_MAX_VPP, OSC_MEAS_MASK_MIN_MAX_VPP, 0.1)
        gdb_call_async(args, f"osc_data_set_meas_types({ch}, {OSC_MEAS_MASK_MIN_MAX_VPP})", 0.1)


def acquire_once(args: argparse.Namespace) -> None:
    wave_version = gdb_print_int(args, "s_wave_version")
    submit_backend(args, CMD_OSC_AUTO, UI_CH_1, 0.0, 0, 0, 0.05)
    wave_version = wait_wave_version_after(args, wave_version, args.auto_wait_s)
    for ch in (UI_CH_1, UI_CH_2):
        submit_backend(args, CMD_OSC_SET_INPUT_RANGE, ch, 10.0, 10, 10, 0.2)
    submit_backend(args, CMD_OSC_SINGLE, UI_CH_1, 0.0, 0, 0, 0.05)
    wait_wave_version_after(args, wave_version, args.single_wait_s)
    gdb_call_async(args, "osc_measure_calc_update_if_needed()", 0.1)


def clear_backend_queue(args: argparse.Namespace) -> None:
    gdb_call_async(args, "ui_backend_cmd_init()", 0.2)


def read_measurements(args: argparse.Namespace, vpp: float, offset: float) -> list[Measurement]:
    expected_min = offset - vpp * 0.5
    expected_max = offset + vpp * 0.5
    rows: list[Measurement] = []
    for ch in (UI_CH_1, UI_CH_2):
        measured_min = gdb_print_float(args, f"g_osc_measure_debug_value[{ch}][{OSC_MEAS_BTN_V_MIN}]")
        measured_max = gdb_print_float(args, f"g_osc_measure_debug_value[{ch}][{OSC_MEAS_BTN_V_MAX}]")
        measured_vpp = gdb_print_float(args, f"g_osc_measure_debug_value[{ch}][{OSC_MEAS_BTN_V_PP}]")
        rows.append(Measurement(
            vpp_set=vpp,
            offset_set=offset,
            ch=ch + 1,
            expected_min=expected_min,
            expected_max=expected_max,
            expected_vpp=vpp,
            measured_min=measured_min,
            measured_max=measured_max,
            measured_vpp=measured_vpp,
        ))
    return rows


def write_csv(path: Path, rows: list[Measurement]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow([
            "vpp_set", "offset_set", "channel",
            "expected_min", "expected_max", "expected_vpp",
            "measured_min", "measured_max", "measured_vpp",
        ])
        for row in rows:
            writer.writerow([
                row.vpp_set, row.offset_set, row.ch,
                row.expected_min, row.expected_max, row.expected_vpp,
                row.measured_min, row.measured_max, row.measured_vpp,
            ])


def fit_channel(rows: list[Measurement], channel: int) -> tuple[float, float, float, float]:
    x: list[float] = []
    y: list[float] = []
    for row in rows:
        if row.ch != channel:
            continue
        x.extend([row.measured_min, row.measured_max])
        y.extend([row.expected_min, row.expected_max])
    if len(x) < 2:
        raise RuntimeError(f"Not enough rows for CH{channel}")
    correction_gain, correction_offset = np.polyfit(np.array(x), np.array(y), 1)
    current_gain = CURRENT_X10_GAIN_CH2 if channel == 2 else CURRENT_X10_GAIN
    current_offset = CURRENT_X10_OFFSET_CH2 if channel == 2 else CURRENT_X10_OFFSET
    firmware_gain = float(correction_gain * current_gain)
    firmware_offset = float(correction_gain * current_offset + correction_offset)
    return float(correction_gain), float(correction_offset), firmware_gain, firmware_offset


def print_fit(rows: list[Measurement]) -> None:
    for ch in (1, 2):
        corr_gain, corr_offset, fw_gain, fw_offset = fit_channel(rows, ch)
        print(f"CH{ch} correction: expected = {corr_gain:.8f} * measured + {corr_offset:.8f}")
        print(f"CH{ch} firmware:   gain={fw_gain:.8f}, offset={fw_offset:.8f}")
    print("Copy firmware gain/offset into User_UI/common/osc_voltage_map.c after reviewing residuals.")


def main() -> int:
    args = parse_args()
    if not args.elf.exists():
        raise FileNotFoundError(args.elf)
    if not args.gdb.exists():
        raise FileNotFoundError(args.gdb)

    rows: list[Measurement] = []
    resource = find_siglent_resource(args.siglent_resource)
    inst = None if args.dry_run else open_siglent(resource)
    try:
        if not args.dry_run:
            prepare_mcu_for_x10_measure(args)
        test_points = [(vpp, 0.0) for vpp in args.vpp]
        test_points.extend((4.0, offset) for offset in args.offset if offset != 0.0)
        for vpp, offset in test_points:
            print(f"Test point: {vpp:.3f} Vpp, {offset:+.3f} V offset", flush=True)
            if not args.dry_run:
                point_rows: list[Measurement] | None = None
                last_error: Exception | None = None
                for attempt in range(1, max(args.retries, 1) + 1):
                    try:
                        clear_backend_queue(args)
                        set_siglent_sine(inst, args.frequency, vpp, offset)
                        time.sleep(args.settle_s)
                        acquire_once(args)
                        point_rows = read_measurements(args, vpp, offset)
                        break
                    except Exception as exc:
                        last_error = exc
                        print(f"  attempt {attempt} failed: {exc}", flush=True)
                        clear_backend_queue(args)
                if point_rows is None:
                    raise RuntimeError(f"Test point {vpp} Vpp {offset:+} V failed") from last_error
                rows.extend(point_rows)
                write_csv(args.out, rows)
        if rows:
            write_csv(args.out, rows)
            print(f"Wrote {args.out}")
            print_fit(rows)
        else:
            print("Dry run complete; no data collected.")
    finally:
        if inst is not None:
            inst.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
