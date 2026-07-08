from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
from typing import Any


GENERATED_DIR = Path(__file__).resolve().parents[1] / "generated"


def lua_string(value: str) -> str:
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


def lua_bool(value: bool) -> str:
    return "true" if value else "false"


def fmt_number(value: float) -> str:
    text = f"{value:.12g}"
    return text if text else "0"


def write_generated_script(filename: str, content: str) -> Path:
    GENERATED_DIR.mkdir(parents=True, exist_ok=True)
    path = GENERATED_DIR / filename
    path.write_text(content.rstrip() + "\n", encoding="utf-8")
    return path


def submit_helper() -> list[str]:
    return [
        "local function submit(label, r)",
        "  if not r then error(label .. ' returned nil') end",
        "  if not r.ok then error(label .. ' failed: ' .. tostring(r.result or r.error or 'unknown')) end",
        "  print(label, 'ok', r.ok, 'seq', r.seq or 0, 'result', r.result or 0)",
        "end",
        "",
    ]


@dataclass(frozen=True)
class AwgChannelConfig:
    channel: str
    freq: float
    vpp: float
    offset: float
    wave: str
    output: bool


def generate_awg_script(channels: list[AwgChannelConfig]) -> str:
    lines = submit_helper()
    lines.append("print('GUI AWG apply begin')")
    for cfg in channels:
        ch = lua_string(cfg.channel)
        prefix = cfg.channel
        lines.extend([
            f"submit('{prefix}.freq', awg.set_freq({ch}, {fmt_number(cfg.freq)}))",
            f"submit('{prefix}.vpp', awg.set_vpp({ch}, {fmt_number(cfg.vpp)}))",
            f"submit('{prefix}.offset', awg.set_offset({ch}, {fmt_number(cfg.offset)}))",
            f"submit('{prefix}.wave', awg.set_wave({ch}, {lua_string(cfg.wave)}))",
            f"submit('{prefix}.output', awg.output({ch}, {lua_bool(cfg.output)}))",
        ])
    lines.append("print('GUI AWG apply done')")
    return "\n".join(lines)


@dataclass(frozen=True)
class OscChannelConfig:
    channel: str
    enabled: bool
    waveform: bool
    vscale: float
    voffset: float
    coupling: str
    probe: int


@dataclass(frozen=True)
class OscConfig:
    action: str
    auto_channel: str
    time_scale: float
    time_offset: float
    acquire_mode: str
    trigger_mode: str
    trigger_source: str
    trigger_slope: str
    trigger_level_channel: str
    trigger_level: float
    channels: list[OscChannelConfig]
    measure_channel: str
    measures: list[str]


def generate_osc_script(cfg: OscConfig) -> str:
    lines = submit_helper()
    lines.append("print('GUI OSC apply begin')")
    if cfg.action == "run":
        lines.append("submit('osc.run', osc.run(true))")
    elif cfg.action == "stop":
        lines.append("submit('osc.stop', osc.stop())")
    elif cfg.action == "single":
        lines.append("submit('osc.single', osc.single())")
    elif cfg.action == "auto":
        lines.append(f"submit('osc.auto', osc.auto({lua_string(cfg.auto_channel)}))")
    elif cfg.action == "clear":
        lines.append("submit('osc.clear', osc.clear())")
    elif cfg.action == "default":
        lines.append("submit('osc.default', osc.default())")

    lines.extend([
        f"submit('osc.time_scale', osc.set_time_scale({fmt_number(cfg.time_scale)}))",
        f"submit('osc.time_offset', osc.set_time_offset({fmt_number(cfg.time_offset)}))",
        f"submit('osc.acquire_mode', osc.set_acquire_mode({lua_string(cfg.acquire_mode)}))",
        f"submit('osc.trigger_mode', osc.set_trigger_mode({lua_string(cfg.trigger_mode)}))",
        f"submit('osc.trigger_source', osc.set_trigger_source({lua_string(cfg.trigger_source)}))",
        f"submit('osc.trigger_slope', osc.set_trigger_slope({lua_string(cfg.trigger_slope)}))",
        "submit('osc.trigger_level', "
        f"osc.set_trigger_level({lua_string(cfg.trigger_level_channel)}, {fmt_number(cfg.trigger_level)}))",
    ])
    for ch in cfg.channels:
        name = ch.channel
        qch = lua_string(ch.channel)
        lines.extend([
            f"submit('{name}.channel', osc.channel({qch}, {lua_bool(ch.enabled)}))",
            f"submit('{name}.waveform', osc.waveform({qch}, {lua_bool(ch.waveform)}))",
            f"submit('{name}.vscale', osc.set_vscale({qch}, {fmt_number(ch.vscale)}))",
            f"submit('{name}.voffset', osc.set_voffset({qch}, {fmt_number(ch.voffset)}))",
            f"submit('{name}.coupling', osc.set_coupling({qch}, {lua_string(ch.coupling)}))",
            f"submit('{name}.probe', osc.set_probe({qch}, {ch.probe}))",
        ])
    measure_channel = lua_string(cfg.measure_channel)
    for measure in cfg.measures:
        lines.extend([
            f"local m_{measure} = osc.measure({measure_channel}, {lua_string(measure)})",
            f"print('osc.measure.{measure}', m_{measure}.ok, m_{measure}.value or m_{measure}.error or 0)",
        ])
    lines.append("print('GUI OSC apply done')")
    return "\n".join(lines)


@dataclass(frozen=True)
class LcrConfig:
    action: str
    enabled: bool
    freq: float
    level: float
    primary: str
    equiv: str
    range_mode: str
    condition: str
    read: bool
    write_result: bool
    result_values: dict[str, float]


def generate_lcr_script(cfg: LcrConfig) -> str:
    lines = submit_helper()
    lines.append("print('GUI LCR apply begin')")
    if cfg.action == "default":
        lines.append("submit('lcr.default', lcr.default())")
    elif cfg.action == "open_cal":
        lines.append("submit('lcr.open_cal', lcr.open_cal())")
    elif cfg.action == "short_cal":
        lines.append("submit('lcr.short_cal', lcr.short_cal())")

    lines.extend([
        f"submit('lcr.enable', lcr.enable({lua_bool(cfg.enabled)}))",
        f"submit('lcr.freq', lcr.set_freq({fmt_number(cfg.freq)}))",
        f"submit('lcr.level', lcr.set_level({fmt_number(cfg.level)}))",
        f"submit('lcr.primary', lcr.set_primary({lua_string(cfg.primary)}))",
        f"submit('lcr.equiv', lcr.set_equiv({lua_string(cfg.equiv)}))",
        f"submit('lcr.range', lcr.set_range({lua_string(cfg.range_mode)}))",
        f"submit('lcr.condition', lcr.set_condition({lua_string(cfg.condition)}))",
    ])
    if cfg.write_result:
        fields = [
            f"  primary = {lua_string(cfg.primary)},",
            f"  primary_value = {fmt_number(cfg.result_values['primary_value'])},",
            f"  q = {fmt_number(cfg.result_values['q'])},",
            f"  d = {fmt_number(cfg.result_values['d'])},",
            f"  esr = {fmt_number(cfg.result_values['esr'])},",
            f"  z = {fmt_number(cfg.result_values['z'])},",
            f"  theta = {fmt_number(cfg.result_values['theta'])},",
        ]
        lines.extend([
            "local wr = lcr.write_result({",
            *fields,
            "})",
            "print('lcr.write_result', wr.ok, wr.primary, wr.primary_value)",
        ])
    if cfg.read:
        lines.extend([
            "local lr = lcr.read()",
            "print('lcr.read', lr.ok, lr.primary, lr.primary_value, lr.q, lr.d, lr.esr, lr.z, lr.theta)",
        ])
    lines.append("print('GUI LCR apply done')")
    return "\n".join(lines)
