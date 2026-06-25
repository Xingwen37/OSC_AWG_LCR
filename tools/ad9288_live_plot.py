#!/usr/bin/env python3
"""Live plot AD9288 capture samples exposed by the MCU debugger.

The MCU firmware refreshes g_ad9288_capture_samples[] every 500 ms. This tool
polls the same debug variables through STM32_Programmer_CLI and redraws the
latest 4096-sample waveform.
"""

from __future__ import annotations

import argparse
import queue
import re
import subprocess
import sys
import threading
import time
from dataclasses import dataclass
from pathlib import Path


SAMPLES_ADDR = 0x340BDCA0
STATUS_ADDR = 0x340BF764
SAMPLES_SIZE = 0x1000
STATUS_SIZE = 0x44


@dataclass
class CaptureStats:
    count: int
    seq: int
    fw_min: int
    fw_max: int
    fw_mean: int
    fw_range: int
    fw_zero_crossings: int
    pass_count: int
    fail_count: int
    last_result: int
    last_error: int
    last_status: int
    last_id: int
    last_hal_status: int
    last_word_index: int
    flat_run_max: int
    saturation_count: int
    min_value: int
    max_value: int
    mean_value: float
    range_value: int
    zero_crossings: int
    saturation_calc: int
    flat_run_calc: int


def run_cli(args: list[str], timeout: float) -> str:
    completed = subprocess.run(
        ["STM32_Programmer_CLI", *args],
        check=False,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        timeout=timeout,
    )
    if completed.returncode != 0:
        raise RuntimeError(completed.stdout.strip())
    return completed.stdout


def parse_hex_dump(text: str, byte_count: int) -> bytes:
    values: list[int] = []
    for line in text.splitlines():
        if re.match(r"^0x[0-9A-Fa-f]+\s*:", line):
            _, rest = line.split(":", 1)
            for item in re.findall(r"\b[0-9A-Fa-f]{2}(?:[0-9A-Fa-f]{6})?\b", rest):
                if len(item) == 2:
                    values.append(int(item, 16))
                elif len(item) == 8:
                    values.extend(int(item[i : i + 2], 16) for i in (6, 4, 2, 0))
    data = bytes(values[:byte_count])
    if len(data) != byte_count:
        raise RuntimeError(f"Expected {byte_count} bytes, got {len(data)} bytes")
    return data


def u32_words_le(data: bytes) -> list[int]:
    return [int.from_bytes(data[i : i + 4], "little", signed=False) for i in range(0, len(data), 4)]


def s32(value: int) -> int:
    return value - 0x100000000 if value & 0x80000000 else value


def compute_stats(samples: list[int], words: list[int]) -> CaptureStats:
    signed = [value - 256 if value >= 128 else value for value in samples]
    zero_crossings = sum(
        1 for a, b in zip(signed, signed[1:]) if (a < 0 <= b) or (a >= 0 > b)
    )
    saturation_calc = sum(1 for value in signed if value in (-128, 127))
    flat = flat_run_calc = 1
    for a, b in zip(signed, signed[1:]):
        if a == b:
            flat += 1
        else:
            flat_run_calc = max(flat_run_calc, flat)
            flat = 1
    flat_run_calc = max(flat_run_calc, flat)

    return CaptureStats(
        count=words[0],
        seq=words[1],
        fw_min=s32(words[2]),
        fw_max=s32(words[3]),
        fw_mean=s32(words[4]),
        fw_range=words[5],
        fw_zero_crossings=words[6],
        pass_count=words[7],
        fail_count=words[8],
        last_result=words[9],
        last_error=words[10],
        last_status=words[11],
        last_id=words[12],
        last_hal_status=words[13],
        last_word_index=words[14],
        flat_run_max=words[15],
        saturation_count=words[16],
        min_value=min(signed),
        max_value=max(signed),
        mean_value=sum(signed) / len(signed),
        range_value=max(signed) - min(signed),
        zero_crossings=zero_crossings,
        saturation_calc=saturation_calc,
        flat_run_calc=flat_run_calc,
    )


def read_capture(connect: str, timeout: float) -> tuple[list[int], CaptureStats]:
    status_text = run_cli(
        ["-c", *connect.split(), "-r32", f"0x{STATUS_ADDR:08X}", f"0x{STATUS_SIZE:X}"],
        timeout,
    )
    samples_text = run_cli(
        ["-c", *connect.split(), "-r8", f"0x{SAMPLES_ADDR:08X}", f"0x{SAMPLES_SIZE:X}"],
        timeout,
    )
    status_words = u32_words_le(parse_hex_dump(status_text, STATUS_SIZE))
    samples = list(parse_hex_dump(samples_text, SAMPLES_SIZE))
    return samples, compute_stats(samples, status_words)


def write_outputs(out_dir: Path, samples: list[int], stats: CaptureStats) -> None:
    out_dir.mkdir(parents=True, exist_ok=True)
    signed = [value - 256 if value >= 128 else value for value in samples]
    (out_dir / "ad9288_latest_samples.csv").write_text(
        "index,raw_hex,signed\n"
        + "\n".join(f"{i},{value:02X},{signed[i]}" for i, value in enumerate(samples))
        + "\n",
        encoding="utf-8",
    )
    (out_dir / "ad9288_latest_summary.txt").write_text(
        "\n".join(
            [
                f"count: {stats.count}",
                f"seq: {stats.seq}",
                f"last_result: {stats.last_result}",
                f"last_error: {stats.last_error}",
                f"pass_count: {stats.pass_count}",
                f"fail_count: {stats.fail_count}",
                f"min: {stats.min_value}",
                f"max: {stats.max_value}",
                f"range: {stats.range_value}",
                f"mean: {stats.mean_value:.3f}",
                f"zero_crossings: {stats.zero_crossings}",
                f"saturation_count: {stats.saturation_calc}",
                f"flat_run_max: {stats.flat_run_calc}",
            ]
        )
        + "\n",
        encoding="utf-8",
    )


def format_title(stats: CaptureStats) -> str:
    result = "PASS" if stats.last_result else "FAIL"
    return (
        f"AD9288 live capture | seq={stats.seq} {result} err={stats.last_error} "
        f"pass={stats.pass_count} fail={stats.fail_count}"
    )


def format_overlay(stats: CaptureStats) -> str:
    return (
        f"count={stats.count} min={stats.min_value} max={stats.max_value} "
        f"range={stats.range_value} mean={stats.mean_value:.2f}\n"
        f"zero_cross={stats.zero_crossings} sat={stats.saturation_calc} "
        f"flat_max={stats.flat_run_calc}"
    )


class LivePlotApp:
    def __init__(self, args: argparse.Namespace) -> None:
        import tkinter as tk
        from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
        from matplotlib.figure import Figure

        self.args = args
        self.tk = tk
        self.queue: queue.Queue[tuple[str, object, object]] = queue.Queue()
        self.stop_event = threading.Event()
        self.worker: threading.Thread | None = None
        self.running = False

        self.root = tk.Tk()
        self.root.title("AD9288 Live Capture")
        self.root.geometry("1180x680")
        self.root.protocol("WM_DELETE_WINDOW", self.close)

        toolbar = tk.Frame(self.root, padx=10, pady=8)
        toolbar.pack(side=tk.TOP, fill=tk.X)

        self.start_button = tk.Button(toolbar, text="Start", width=10, command=self.start)
        self.start_button.pack(side=tk.LEFT)
        self.stop_button = tk.Button(toolbar, text="Stop", width=10, command=self.stop, state=tk.DISABLED)
        self.stop_button.pack(side=tk.LEFT, padx=(6, 12))

        tk.Label(toolbar, text="Interval(s)").pack(side=tk.LEFT)
        self.interval_var = tk.StringVar(value=f"{args.interval:.2f}")
        tk.Entry(toolbar, textvariable=self.interval_var, width=8).pack(side=tk.LEFT, padx=(5, 14))

        self.status_var = tk.StringVar(value="Idle")
        tk.Label(toolbar, textvariable=self.status_var, anchor="w").pack(side=tk.LEFT, fill=tk.X, expand=True)

        stats_frame = tk.Frame(self.root, padx=10, pady=4)
        stats_frame.pack(side=tk.TOP, fill=tk.X)
        self.stats_var = tk.StringVar(value="No capture yet")
        tk.Label(stats_frame, textvariable=self.stats_var, anchor="w", justify=tk.LEFT).pack(side=tk.LEFT, fill=tk.X)

        self.fig = Figure(figsize=(11.5, 5.4), dpi=100)
        self.ax = self.fig.add_subplot(111)
        (self.line,) = self.ax.plot([], [], lw=0.8, color="#1769aa")
        self.ax.axhline(0, color="#444", lw=0.8, alpha=0.75)
        self.ax.set_xlabel("Sample index")
        self.ax.set_ylabel("ADC code (int8)")
        self.ax.set_ylim(-132, 132)
        self.ax.set_xlim(0, SAMPLES_SIZE - 1)
        self.ax.grid(True, color="#d0d0d0", linewidth=0.5, alpha=0.7)
        self.ax.set_title("AD9288 live capture")
        self.fig.tight_layout()

        self.canvas = FigureCanvasTkAgg(self.fig, master=self.root)
        self.canvas.get_tk_widget().pack(side=tk.TOP, fill=tk.BOTH, expand=True)

    def start(self) -> None:
        if self.running:
            return
        self.stop_event.clear()
        self.running = True
        self.start_button.config(state=self.tk.DISABLED)
        self.stop_button.config(state=self.tk.NORMAL)
        self.status_var.set("Reading...")
        self.worker = threading.Thread(target=self.worker_loop, daemon=True)
        self.worker.start()

    def stop(self) -> None:
        self.stop_event.set()
        self.running = False
        self.start_button.config(state=self.tk.NORMAL)
        self.stop_button.config(state=self.tk.DISABLED)
        self.status_var.set("Stopped")

    def close(self) -> None:
        self.stop_event.set()
        self.root.destroy()

    def worker_loop(self) -> None:
        while not self.stop_event.is_set():
            try:
                samples, stats = read_capture(self.args.connect, self.args.timeout)
                write_outputs(self.args.out_dir, samples, stats)
                self.queue.put(("capture", samples, stats))
            except Exception as exc:
                self.queue.put(("error", str(exc), None))
            interval = self.current_interval()
            self.stop_event.wait(interval)

    def current_interval(self) -> float:
        try:
            return max(float(self.interval_var.get()), 0.1)
        except ValueError:
            return max(self.args.interval, 0.1)

    def poll_queue(self) -> None:
        while True:
            try:
                kind, payload, stats_obj = self.queue.get_nowait()
            except queue.Empty:
                break
            if kind == "capture":
                samples = payload
                stats = stats_obj
                assert isinstance(samples, list)
                assert isinstance(stats, CaptureStats)
                signed = [value - 256 if value >= 128 else value for value in samples]
                self.line.set_data(range(len(signed)), signed)
                self.ax.set_title(format_title(stats))
                self.stats_var.set(format_overlay(stats).replace("\n", "    "))
                self.status_var.set(
                    f"Updated seq={stats.seq} result={stats.last_result} err={stats.last_error}"
                )
                self.fig.savefig(self.args.out_dir / "ad9288_live_latest.png")
                self.canvas.draw_idle()
            else:
                self.status_var.set(f"Read failed: {payload}")
        self.root.after(100, self.poll_queue)

    def run(self) -> int:
        self.root.after(100, self.poll_queue)
        self.start()
        self.root.mainloop()
        return 0


def run_once(args: argparse.Namespace) -> int:
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    samples, stats = read_capture(args.connect, args.timeout)
    signed = [value - 256 if value >= 128 else value for value in samples]
    write_outputs(args.out_dir, samples, stats)

    fig, ax = plt.subplots(figsize=(14, 5), dpi=120)
    ax.plot(range(len(signed)), signed, lw=0.8, color="#1769aa")
    ax.axhline(0, color="#444", lw=0.8, alpha=0.75)
    ax.set_title(format_title(stats))
    ax.set_xlabel("Sample index")
    ax.set_ylabel("ADC code (int8)")
    ax.set_ylim(-132, 132)
    ax.set_xlim(0, SAMPLES_SIZE - 1)
    ax.grid(True, color="#d0d0d0", linewidth=0.5, alpha=0.7)
    ax.text(
        0.01,
        0.97,
        format_overlay(stats),
        transform=ax.transAxes,
        va="top",
        ha="left",
        fontsize=9,
        bbox=dict(facecolor="white", edgecolor="#aaa", alpha=0.85),
    )
    fig.tight_layout()
    fig.savefig(args.out_dir / "ad9288_live_latest.png")
    print(
        f"seq={stats.seq} result={stats.last_result} err={stats.last_error} "
        f"range={stats.range_value} zero={stats.zero_crossings} sat={stats.saturation_calc}",
        flush=True,
    )
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Live plot MCU-read AD9288 capture buffer.")
    parser.add_argument("--interval", type=float, default=0.7, help="Refresh interval in seconds.")
    parser.add_argument("--timeout", type=float, default=8.0, help="STM32_Programmer_CLI timeout.")
    parser.add_argument(
        "--connect",
        default="port=SWD mode=HOTPLUG",
        help="Connection arguments after STM32_Programmer_CLI -c.",
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=Path("Appli/build/Debug/ad9288_capture"),
        help="Directory for latest PNG, CSV, and summary files.",
    )
    parser.add_argument("--once", action="store_true", help="Capture once, save files, and exit.")
    args = parser.parse_args()

    if args.once:
        return run_once(args)
    return LivePlotApp(args).run()


if __name__ == "__main__":
    raise SystemExit(main())
