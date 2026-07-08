#!/usr/bin/env python3
"""Fake AWG_OSC instrument for HostUI end-to-end testing (stdlib only).

Implements the device side of the Ai-WB2 line protocol subset HostUI uses
(see BSP/AiWB2/aiwb2_rc.c and docs/WIFI_LUA_SERVICE.md):

    PING                    -> OK PONG
    STATUS                  -> OK READY=1 ...
    RC:CMD k=v ...          -> OK CMD seq=<n> state=acked actual=<f> code=0
                               (state is tracked so RC:GET reflects commands)
    RC:GET LCR/OSC/OSCCH/MEAS/AWG/INFO -> snapshot lines with drifting
                               fake measurements

Usage:
    python fake_device.py [--port 5000] [--verbose]

Then:  AWG_OSC_HostUI.exe --remote 127.0.0.1:5000
"""

import argparse
import math
import socket
import threading
import time

# ui_backend_cmd_type_t values (User_UI/bridge/ui_backend_cmd.h)
CMD_OSC_SET_RUNNING = 1
CMD_OSC_SET_TRIGGER_MODE = 2
CMD_OSC_SET_TRIGGER_SOURCE = 3
CMD_OSC_SET_TRIGGER_SLOPE = 4
CMD_OSC_SET_TRIGGER_LEVEL = 5
CMD_OSC_SET_TIME_SCALE = 6
CMD_OSC_SET_TIME_OFFSET = 7
CMD_OSC_SET_VOLTAGE_SCALE = 8
CMD_OSC_SET_VOLTAGE_OFFSET = 9
CMD_OSC_SET_CHANNEL_ENABLED = 10
CMD_OSC_SET_WAVEFORM_ENABLED = 11
CMD_OSC_SET_COUPLING = 12
CMD_OSC_SET_INPUT_RANGE = 13
CMD_AWG_SET_PARAM = 20
CMD_AWG_SET_WAVE_TYPE = 21
CMD_AWG_SET_CHANNEL_ENABLED = 22
CMD_LCR_SET_PRIMARY = 23
CMD_LCR_SET_TEST_FREQ = 24
CMD_LCR_SET_TEST_LEVEL = 25
CMD_LCR_SET_EQUIV = 26
CMD_LCR_SET_CONDITION_MODE = 27
CMD_LCR_SET_RANGE_MODE = 28
CMD_LCR_SET_ENABLED = 29

AWG_PARAM_FREQ, AWG_PARAM_VPP, AWG_PARAM_OFFSET = 0, 1, 2


class FakeDevice:
    """Instrument state mutated by RC:CMD, reported by RC:GET."""

    def __init__(self):
        self.lock = threading.Lock()
        self.seq = 0
        self.start = time.monotonic()
        self.osc = dict(run=0, acq=0, tscale=1e-5, toffset=0.0,
                        tmode=0, tsrc=0, tslope=0)
        self.oscch = [dict(en=1, wave=1, vscale=0.5, voffset=0.0,
                           coup=0, x10=0, tlevel=0.0) for _ in range(2)]
        self.awg = [dict(freq=10000.0, vpp=1.0, offset=0.0, wave=0, en=1)
                    for _ in range(2)]
        self.lcr = dict(primary=1, freq=1000.0, level=1.0,
                        en=1, eq=0, rng=0, cond=0)
        # LCR measurement readings (display units), overwritten by RC:LCRSET.
        self.lcr_meas = dict(value=68.0, q=9.5, d=0.105,
                             esr=2.4, z=234.0, theta=-84.2)

    def wobble(self, scale=1.0):
        t = time.monotonic() - self.start
        return scale * math.sin(t * 0.7)

    def apply_cmd(self, kv):
        d = int(kv.get("d", 0))
        t = int(kv.get("t", 0))
        ch = int(kv.get("ch", 0)) % 2
        p = int(kv.get("p", 0))
        f = float(kv.get("f", 0.0))
        u = int(kv.get("u", 0))
        actual = f

        with self.lock:
            if d == 2:  # AWG
                if t == CMD_AWG_SET_PARAM:
                    key = {AWG_PARAM_FREQ: "freq", AWG_PARAM_VPP: "vpp",
                           AWG_PARAM_OFFSET: "offset"}.get(p)
                    if key:
                        if key == "freq":
                            actual = float(round(f))
                        self.awg[ch][key] = actual
                elif t == CMD_AWG_SET_WAVE_TYPE:
                    self.awg[ch]["wave"] = u
                elif t == CMD_AWG_SET_CHANNEL_ENABLED:
                    self.awg[ch]["en"] = 1 if u else 0
            elif d == 1:  # OSC
                if t == CMD_OSC_SET_RUNNING:
                    self.osc["run"] = 1 if u else 0
                    self.osc["acq"] = 1 if u else 0
                elif t == CMD_OSC_SET_TIME_SCALE:
                    self.osc["tscale"] = f
                elif t == CMD_OSC_SET_TIME_OFFSET:
                    self.osc["toffset"] = f
                elif t == CMD_OSC_SET_TRIGGER_MODE:
                    self.osc["tmode"] = u
                elif t == CMD_OSC_SET_TRIGGER_SOURCE:
                    self.osc["tsrc"] = u
                elif t == CMD_OSC_SET_TRIGGER_SLOPE:
                    self.osc["tslope"] = u
                elif t == CMD_OSC_SET_TRIGGER_LEVEL:
                    self.oscch[ch]["tlevel"] = f
                elif t == CMD_OSC_SET_VOLTAGE_SCALE:
                    self.oscch[ch]["vscale"] = f
                elif t == CMD_OSC_SET_VOLTAGE_OFFSET:
                    self.oscch[ch]["voffset"] = f
                elif t == CMD_OSC_SET_CHANNEL_ENABLED:
                    self.oscch[ch]["en"] = 1 if u else 0
                elif t == CMD_OSC_SET_WAVEFORM_ENABLED:
                    self.oscch[ch]["wave"] = 1 if u else 0
                elif t == CMD_OSC_SET_COUPLING:
                    self.oscch[ch]["coup"] = u
                elif t == CMD_OSC_SET_INPUT_RANGE:
                    self.oscch[ch]["x10"] = 1 if u == 10 else 0
            elif d == 3:  # LCR
                if t == CMD_LCR_SET_PRIMARY:
                    self.lcr["primary"] = u
                elif t == CMD_LCR_SET_TEST_FREQ:
                    self.lcr["freq"] = f
                elif t == CMD_LCR_SET_TEST_LEVEL:
                    self.lcr["level"] = f
                elif t == CMD_LCR_SET_EQUIV:
                    self.lcr["eq"] = u
                elif t == CMD_LCR_SET_CONDITION_MODE:
                    self.lcr["cond"] = u
                elif t == CMD_LCR_SET_RANGE_MODE:
                    self.lcr["rng"] = u
                elif t == CMD_LCR_SET_ENABLED:
                    self.lcr["en"] = 1 if u else 0

            self.seq += 1
            return self.seq, actual

    def set_lcr_meas(self, kv):
        """RC:LCRSET: overwrite stored LCR readings (display units)."""
        with self.lock:
            for host_key, dev_key in (("primary", "value"), ("q", "q"),
                                      ("d", "d"), ("esr", "esr"),
                                      ("z", "z"), ("theta", "theta")):
                if host_key in kv:
                    self.lcr_meas[dev_key] = float(kv[host_key])

    def get_line(self, what):
        with self.lock:
            if what == "LCR":
                # Return exactly the last written readings so host-driven
                # drift is visible verbatim (real MCU serves its data layer).
                return ("OK LCR ver=1 primary={primary} value={value:.6g} "
                        "q={q:.6g} d={d:.6g} esr={esr:.6g} z={z:.6g} "
                        "theta={theta:.6g} freq={freq:.6g} level={level:.6g} "
                        "en={en} eq={eq} rng={rng} cond={cond}").format(
                    **self.lcr_meas, **self.lcr)
            w = self.wobble()
            if what == "OSC":
                return ("OK OSC run={run} acq={acq} tscale={tscale:.6g} "
                        "toffset={toffset:.6g} tmode={tmode} tsrc={tsrc} "
                        "tslope={tslope}").format(**self.osc)
            if what.startswith("OSCCH "):
                ch = int(what.split()[1]) - 1
                c = self.oscch[ch % 2]
                return ("OK OSCCH ch={n} en={en} wave={wave} "
                        "vscale={vscale:.6g} voffset={voffset:.6g} "
                        "coup={coup} x10={x10} tlevel={tlevel:.6g}").format(
                    n=(ch % 2) + 1, **c)
            if what.startswith("MEAS "):
                ch = int(what.split()[1]) - 1
                base = 1000.0 * (ch + 1)
                return ("OK MEAS ch={n} freq={f:.6g} min={mn:.6g} "
                        "max={mx:.6g} avg={av:.6g} vpp={vpp:.6g} "
                        "up={up:.6g} down={dn:.6g} duty={du:.6g}").format(
                    n=(ch % 2) + 1, f=base + 5 * w, mn=-1.2 + 0.01 * w,
                    mx=1.2 + 0.01 * w, av=0.01 * w, vpp=2.4 + 0.02 * w,
                    up=0.0005, dn=0.0005, du=50.0 + w)
            if what.startswith("AWG "):
                ch = int(what.split()[1]) - 1
                a = self.awg[ch % 2]
                return ("OK AWG ch={n} freq={freq:.6g} vpp={vpp:.6g} "
                        "offset={offset:.6g} wave={wave} en={en}").format(
                    n=(ch % 2) + 1, **a)
            if what == "INFO":
                return "OK INFO fpga=0x46414B45 ver=0x46414B45 status=2 clk=250000000"
            return "ERR GET code=-3"


def parse_kv(text):
    kv = {}
    for tok in text.split():
        if "=" in tok:
            k, v = tok.split("=", 1)
            kv[k] = v
    return kv


def handle_line(dev, line, verbose):
    if verbose:
        print(f"<- {line}")
    if line == "PING":
        resp = "OK PONG"
    elif line == "STATUS":
        resp = "OK READY=1 MODE=1 CONN=1 BAUD=115200 RX=0 TX=0 FAKE=1"
    elif line.startswith("RC:CMD "):
        seq, actual = dev.apply_cmd(parse_kv(line[7:]))
        resp = f"OK CMD seq={seq} state=acked actual={actual:.9g} code=0"
    elif line.startswith("RC:GET "):
        resp = dev.get_line(line[7:])
    elif line.startswith("RC:LCRSET "):
        dev.set_lcr_meas(parse_kv(line[10:]))
        resp = "OK LCRSET"
    else:
        resp = "ERR BAD_CMD"
    if verbose:
        print(f"-> {resp}")
    return resp


def serve(port, verbose):
    dev = FakeDevice()
    listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(("0.0.0.0", port))
    listener.listen(1)
    print(f"fake device listening on :{port} (Ctrl+C to stop)")

    while True:
        conn, addr = listener.accept()
        print(f"client connected: {addr}")
        buf = b""
        try:
            with conn:
                while True:
                    chunk = conn.recv(1024)
                    if not chunk:
                        break
                    buf += chunk
                    while b"\n" in buf:
                        raw, buf = buf.split(b"\n", 1)
                        line = raw.decode("ascii", "replace").strip()
                        if not line:
                            continue
                        resp = handle_line(dev, line, verbose)
                        conn.sendall((resp + "\n").encode("ascii"))
        except OSError as exc:
            print(f"client error: {exc}")
        print("client disconnected")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--port", type=int, default=5000)
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()
    try:
        serve(args.port, args.verbose)
    except KeyboardInterrupt:
        print("\nstopped")


if __name__ == "__main__":
    main()
