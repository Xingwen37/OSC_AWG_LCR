from __future__ import annotations

import argparse
import os
import socket
import sys
import traceback
from pathlib import Path
from typing import Callable

if os.name == "nt":
    for dll_dir in [
        Path(sys.prefix) / "Library" / "bin",
        Path(sys.prefix) / "Lib" / "site-packages" / "PySide6",
    ]:
        if dll_dir.exists():
            os.add_dll_directory(str(dll_dir))

try:
    from PySide6.QtCore import QObject, QRunnable, Qt, QThreadPool, Signal, Slot
    from PySide6.QtGui import QFont
    from PySide6.QtWidgets import (
        QApplication,
        QCheckBox,
        QComboBox,
        QDoubleSpinBox,
        QFileDialog,
        QFormLayout,
        QGridLayout,
        QGroupBox,
        QHBoxLayout,
        QLabel,
        QLineEdit,
        QListWidget,
        QListWidgetItem,
        QMainWindow,
        QMessageBox,
        QPushButton,
        QPlainTextEdit,
        QSplitter,
        QStatusBar,
        QTabWidget,
        QTextEdit,
        QVBoxLayout,
        QWidget,
    )
except ModuleNotFoundError as exc:
    raise SystemExit(
        "PySide6 is required for the GUI. Install it with:\n"
        "  pip install -r LuaConsole/requirements.txt"
    ) from exc

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from core.config import LuaConsoleConfig, load_config, save_config, target_path_for
    from core.scripts import list_scripts, script_info, validate_lua_script
    from core.service import lua_history, lua_log_tail, lua_status, run_script, test_connection, upload_script
else:
    from .core.config import LuaConsoleConfig, load_config, save_config, target_path_for
    from .core.scripts import list_scripts, script_info, validate_lua_script
    from .core.service import lua_history, lua_log_tail, lua_status, run_script, test_connection, upload_script

if __package__ in (None, ""):
    from core.instruments import (
        AwgChannelConfig,
        LcrConfig,
        OscChannelConfig,
        OscConfig,
        generate_awg_script,
        generate_lcr_script,
        generate_osc_script,
        write_generated_script,
    )
else:
    from .core.instruments import (
        AwgChannelConfig,
        LcrConfig,
        OscChannelConfig,
        OscConfig,
        generate_awg_script,
        generate_lcr_script,
        generate_osc_script,
        write_generated_script,
    )


class WorkerSignals(QObject):
    done = Signal(str, object)
    failed = Signal(str, str, str)


class Worker(QRunnable):
    def __init__(self, name: str, fn: Callable[[], object]):
        super().__init__()
        self.name = name
        self.fn = fn
        self.signals = WorkerSignals()

    @Slot()
    def run(self) -> None:
        try:
            self.signals.done.emit(self.name, self.fn())
        except ConnectionRefusedError as exc:
            self.signals.failed.emit(
                self.name,
                "Connection refused. The board is reachable, but no WiFi Lua TCP service is listening.\n\n"
                "Check that the MCU is running firmware built with AIWB2_LUA_SERVICE=1, "
                "the IP/port are correct, and the board has joined WiFi.",
                traceback.format_exc(),
            )
        except (TimeoutError, socket.timeout) as exc:
            self.signals.failed.emit(
                self.name,
                "Connection timed out. Check the board IP, WiFi connection, and TCP port.",
                traceback.format_exc(),
            )
        except OSError as exc:
            self.signals.failed.emit(
                self.name,
                f"Network error: {exc}",
                traceback.format_exc(),
            )
        except Exception as exc:
            self.signals.failed.emit(
                self.name,
                f"{type(exc).__name__}: {exc}\n\nSee the Status diagnostics tab for details.",
                traceback.format_exc(),
            )


class LuaConsoleWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.config = load_config()
        self.selected_script: Path | None = None
        self.current_text = ""
        self.last_target_path = ""
        self.thread_pool = QThreadPool.globalInstance()

        self.setWindowTitle("LuaConsole")
        self.resize(1180, 760)
        self._build_ui()
        self._load_scripts()
        self._select_initial_script()
        self._refresh_target_info()

    def _build_ui(self) -> None:
        root = QWidget()
        layout = QVBoxLayout(root)
        layout.addWidget(self._build_connection_bar())
        layout.addWidget(self._build_splitter(), 1)
        self.setCentralWidget(root)
        self.setStatusBar(QStatusBar())
        self._set_status("Ready")

    def _build_connection_bar(self) -> QWidget:
        group = QGroupBox("Connection")
        layout = QGridLayout(group)

        self.host_edit = QLineEdit(self.config.host)
        self.port_edit = QLineEdit(str(self.config.port))
        self.timeout_edit = QLineEdit(str(self.config.timeout_ms))
        self.workspace_edit = QLineEdit(self.config.script_workspace)
        self.target_root_edit = QLineEdit(self.config.target_root)

        btn_test = QPushButton("Connect/Test")
        btn_status = QPushButton("Lua Status")
        btn_save = QPushButton("Save Config")
        btn_test.clicked.connect(self.test_connection)
        btn_status.clicked.connect(self.refresh_lua_status)
        btn_save.clicked.connect(self.save_settings)

        layout.addWidget(QLabel("Host"), 0, 0)
        layout.addWidget(self.host_edit, 0, 1)
        layout.addWidget(QLabel("Port"), 0, 2)
        layout.addWidget(self.port_edit, 0, 3)
        layout.addWidget(QLabel("Lua timeout ms"), 0, 4)
        layout.addWidget(self.timeout_edit, 0, 5)
        layout.addWidget(btn_test, 0, 6)
        layout.addWidget(btn_status, 0, 7)
        layout.addWidget(btn_save, 0, 8)
        layout.addWidget(QLabel("Workspace"), 1, 0)
        layout.addWidget(self.workspace_edit, 1, 1, 1, 4)
        layout.addWidget(QLabel("Target root"), 1, 5)
        layout.addWidget(self.target_root_edit, 1, 6, 1, 3)
        return group

    def _build_splitter(self) -> QSplitter:
        splitter = QSplitter(Qt.Horizontal)
        splitter.addWidget(self._build_script_panel())
        splitter.addWidget(self._build_editor_panel())
        splitter.addWidget(self._build_diagnostics_panel())
        splitter.setSizes([260, 520, 400])
        return splitter

    def _build_script_panel(self) -> QWidget:
        panel = QWidget()
        layout = QVBoxLayout(panel)
        layout.addWidget(QLabel("Scripts"))
        self.script_list = QListWidget()
        self.script_list.currentItemChanged.connect(self._script_item_changed)
        layout.addWidget(self.script_list, 1)

        buttons = QHBoxLayout()
        btn_refresh = QPushButton("Refresh")
        btn_open = QPushButton("Open File")
        btn_refresh.clicked.connect(self._load_scripts)
        btn_open.clicked.connect(self.open_script_file)
        buttons.addWidget(btn_refresh)
        buttons.addWidget(btn_open)
        layout.addLayout(buttons)
        return panel

    def _build_editor_panel(self) -> QWidget:
        panel = QWidget()
        layout = QVBoxLayout(panel)
        self.editor_title = QLabel("No script selected")
        layout.addWidget(self.editor_title)

        self.editor = QPlainTextEdit()
        self.editor.setFont(QFont("Consolas", 10))
        self.editor.textChanged.connect(self._editor_changed)
        layout.addWidget(self.editor, 1)

        self.target_label = QLabel("")
        layout.addWidget(self.target_label)

        buttons = QHBoxLayout()
        self.btn_save_script = QPushButton("Save")
        self.btn_upload = QPushButton("Upload")
        self.btn_run = QPushButton("Run")
        self.btn_upload_run = QPushButton("Upload + Run")
        self.btn_save_script.clicked.connect(self.save_script)
        self.btn_upload.clicked.connect(self.upload_script)
        self.btn_run.clicked.connect(self.run_selected_script)
        self.btn_upload_run.clicked.connect(self.upload_and_run_script)
        for button in [self.btn_save_script, self.btn_upload, self.btn_run, self.btn_upload_run]:
            buttons.addWidget(button)
        layout.addLayout(buttons)
        return panel

    def _build_diagnostics_panel(self) -> QWidget:
        panel = QWidget()
        layout = QVBoxLayout(panel)
        tabs = QTabWidget()
        self.right_tabs = tabs

        self.status_text = QTextEdit()
        self.status_text.setReadOnly(True)
        self.log_text = QTextEdit()
        self.log_text.setReadOnly(True)
        self.history_text = QTextEdit()
        self.history_text.setReadOnly(True)

        tabs.addTab(self.status_text, "Status")
        tabs.addTab(self.log_text, "Log Tail")
        tabs.addTab(self.history_text, "History")
        tabs.addTab(self._build_instruments_panel(), "Instruments")
        layout.addWidget(tabs, 1)

        buttons = QHBoxLayout()
        btn_refresh_log = QPushButton("Refresh Log")
        btn_refresh_history = QPushButton("Refresh History")
        btn_refresh_log.clicked.connect(self.refresh_log)
        btn_refresh_history.clicked.connect(self.refresh_history)
        buttons.addWidget(btn_refresh_log)
        buttons.addWidget(btn_refresh_history)
        layout.addLayout(buttons)
        return panel

    def _spin(self, value: float, minimum: float, maximum: float, decimals: int = 6) -> QDoubleSpinBox:
        spin = QDoubleSpinBox()
        spin.setDecimals(decimals)
        spin.setRange(minimum, maximum)
        spin.setValue(value)
        spin.setKeyboardTracking(False)
        return spin

    def _combo(self, values: list[str], current: str | None = None) -> QComboBox:
        combo = QComboBox()
        combo.addItems(values)
        if current in values:
            combo.setCurrentText(current)
        return combo

    def _build_instruments_panel(self) -> QWidget:
        tabs = QTabWidget()
        self.instrument_tabs = tabs
        tabs.addTab(self._build_awg_panel(), "AWG")
        tabs.addTab(self._build_osc_panel(), "OSC")
        tabs.addTab(self._build_lcr_panel(), "LCR")
        return tabs

    def _instrument_buttons(self, generator: Callable[[], Path], applier: Callable[[], None]) -> QHBoxLayout:
        layout = QHBoxLayout()
        btn_generate = QPushButton("Generate Script")
        btn_apply = QPushButton("Apply")
        btn_upload_run = QPushButton("Upload + Run")
        btn_refresh_log = QPushButton("Refresh Log")
        btn_generate.clicked.connect(lambda: self._generate_instrument_script(generator))
        btn_apply.clicked.connect(applier)
        btn_upload_run.clicked.connect(applier)
        btn_refresh_log.clicked.connect(self.refresh_log)
        for button in [btn_generate, btn_apply, btn_upload_run, btn_refresh_log]:
            layout.addWidget(button)
        return layout

    def _build_awg_panel(self) -> QWidget:
        panel = QWidget()
        layout = QVBoxLayout(panel)
        self.awg_widgets: dict[str, dict[str, object]] = {}
        for channel, defaults in [("ch1", (25000.0, 5.0, 0.0, "square", True)),
                                  ("ch2", (25000.0, 5.0, 0.0, "square", True))]:
            group = QGroupBox(channel.upper())
            form = QFormLayout(group)
            freq = self._spin(defaults[0], 1.0, 50000000.0, 3)
            vpp = self._spin(defaults[1], 0.0, 50.0, 3)
            offset = self._spin(defaults[2], -50.0, 50.0, 3)
            wave = self._combo(["sine", "square", "triangle", "pulse", "noise"], defaults[3])
            output = QCheckBox("Output enabled")
            output.setChecked(defaults[4])
            form.addRow("Frequency Hz", freq)
            form.addRow("Vpp", vpp)
            form.addRow("Offset V", offset)
            form.addRow("Wave", wave)
            form.addRow(output)
            self.awg_widgets[channel] = {
                "freq": freq,
                "vpp": vpp,
                "offset": offset,
                "wave": wave,
                "output": output,
            }
            layout.addWidget(group)
        layout.addLayout(self._instrument_buttons(self.generate_awg_apply_script, self.apply_awg))
        layout.addStretch(1)
        return panel

    def _build_osc_panel(self) -> QWidget:
        panel = QWidget()
        layout = QVBoxLayout(panel)

        general = QGroupBox("Acquisition / Time / Trigger")
        form = QFormLayout(general)
        self.osc_action = self._combo(["none", "run", "stop", "single", "auto", "clear", "default"], "single")
        self.osc_auto_channel = self._combo(["ch1", "ch2"], "ch1")
        self.osc_time_scale = self._spin(0.001, 0.000001, 10.0, 9)
        self.osc_time_offset = self._spin(0.0, -10.0, 10.0, 6)
        self.osc_acquire = self._combo(["normal", "peak", "average"], "normal")
        self.osc_trigger_mode = self._combo(["auto", "normal", "single"], "auto")
        self.osc_trigger_source = self._combo(["ch1", "ch2"], "ch1")
        self.osc_trigger_slope = self._combo(["rising", "falling"], "rising")
        self.osc_trigger_level_ch = self._combo(["ch1", "ch2"], "ch1")
        self.osc_trigger_level = self._spin(0.0, -50.0, 50.0, 3)
        for label, widget in [
            ("Action", self.osc_action),
            ("Auto channel", self.osc_auto_channel),
            ("Time scale s", self.osc_time_scale),
            ("Time offset s", self.osc_time_offset),
            ("Acquire mode", self.osc_acquire),
            ("Trigger mode", self.osc_trigger_mode),
            ("Trigger source", self.osc_trigger_source),
            ("Trigger slope", self.osc_trigger_slope),
            ("Trigger level ch", self.osc_trigger_level_ch),
            ("Trigger level V", self.osc_trigger_level),
        ]:
            form.addRow(label, widget)
        layout.addWidget(general)

        self.osc_channel_widgets: dict[str, dict[str, object]] = {}
        channels_box = QWidget()
        channels_layout = QHBoxLayout(channels_box)
        for channel in ["ch1", "ch2"]:
            group = QGroupBox(channel.upper())
            cform = QFormLayout(group)
            enabled = QCheckBox("Channel enabled")
            enabled.setChecked(True)
            waveform = QCheckBox("Waveform visible")
            waveform.setChecked(True)
            vscale = self._spin(1.0, 0.001, 100.0, 6)
            voffset = self._spin(0.0, -100.0, 100.0, 3)
            coupling = self._combo(["dc", "ac", "gnd"], "dc")
            probe = self._combo(["1", "10"], "1")
            cform.addRow(enabled)
            cform.addRow(waveform)
            cform.addRow("V/div", vscale)
            cform.addRow("V offset", voffset)
            cform.addRow("Coupling", coupling)
            cform.addRow("Probe", probe)
            self.osc_channel_widgets[channel] = {
                "enabled": enabled,
                "waveform": waveform,
                "vscale": vscale,
                "voffset": voffset,
                "coupling": coupling,
                "probe": probe,
            }
            channels_layout.addWidget(group)
        layout.addWidget(channels_box)

        measures = QGroupBox("Measure")
        measures_layout = QHBoxLayout(measures)
        measures_layout.addWidget(QLabel("Channel"))
        self.osc_measure_channel = self._combo(["ch1", "ch2"], "ch1")
        measures_layout.addWidget(self.osc_measure_channel)
        self.osc_measure_widgets: dict[str, QCheckBox] = {}
        for name in ["freq", "min", "max", "avg", "vpp", "up_time", "down_time", "duty"]:
            checkbox = QCheckBox(name)
            checkbox.setChecked(name in {"freq", "vpp"})
            self.osc_measure_widgets[name] = checkbox
            measures_layout.addWidget(checkbox)
        layout.addWidget(measures)
        layout.addLayout(self._instrument_buttons(self.generate_osc_apply_script, self.apply_osc))
        layout.addStretch(1)
        return panel

    def _build_lcr_panel(self) -> QWidget:
        panel = QWidget()
        layout = QVBoxLayout(panel)
        config = QGroupBox("LCR Control")
        form = QFormLayout(config)
        self.lcr_action = self._combo(["none", "default", "open_cal", "short_cal"], "none")
        self.lcr_enabled = QCheckBox("Enabled")
        self.lcr_enabled.setChecked(True)
        self.lcr_freq = self._spin(1000.0, 0.001, 10000000.0, 3)
        self.lcr_level = self._spin(1.0, 0.001, 50.0, 3)
        self.lcr_primary = self._combo(["l", "c", "r", "z"], "r")
        self.lcr_equiv = self._combo(["series", "parallel"], "series")
        self.lcr_range = self._combo(["auto", "manual"], "auto")
        self.lcr_condition = self._combo(["auto", "manual"], "manual")
        self.lcr_read = QCheckBox("Read after apply")
        self.lcr_read.setChecked(True)
        for label, widget in [
            ("Action (cal may reject)", self.lcr_action),
            ("Enabled", self.lcr_enabled),
            ("Freq Hz", self.lcr_freq),
            ("Level Vrms", self.lcr_level),
            ("Primary", self.lcr_primary),
            ("Equivalent", self.lcr_equiv),
            ("Range", self.lcr_range),
            ("Condition", self.lcr_condition),
            ("Read", self.lcr_read),
        ]:
            form.addRow(label, widget)
        layout.addWidget(config)

        write = QGroupBox("write_result")
        wform = QFormLayout(write)
        self.lcr_write_result = QCheckBox("Write result values")
        self.lcr_write_result.setChecked(False)
        self.lcr_result_spins: dict[str, QDoubleSpinBox] = {}
        wform.addRow(self.lcr_write_result)
        for name in ["primary_value", "q", "d", "esr", "z", "theta"]:
            spin = self._spin(22.0, -1000000000.0, 1000000000.0, 6)
            self.lcr_result_spins[name] = spin
            wform.addRow(name, spin)
        layout.addWidget(write)
        layout.addLayout(self._instrument_buttons(self.generate_lcr_apply_script, self.apply_lcr))
        layout.addStretch(1)
        return panel

    def _load_scripts(self) -> None:
        self.save_settings(silent=True)
        self.script_list.clear()
        for script in list_scripts(self.config):
            item = QListWidgetItem(script.name)
            item.setData(Qt.UserRole, str(script))
            self.script_list.addItem(item)

    def _select_initial_script(self) -> None:
        if self.config.last_script:
            last = Path(self.config.last_script)
            for row in range(self.script_list.count()):
                item = self.script_list.item(row)
                if Path(item.data(Qt.UserRole)) == last:
                    self.script_list.setCurrentRow(row)
                    return
            if last.exists():
                self.load_script(last)
                return
        if self.script_list.count() > 0:
            self.script_list.setCurrentRow(0)

    def _script_item_changed(self, item: QListWidgetItem | None) -> None:
        if item is None:
            return
        if self._maybe_save_or_continue():
            self.load_script(Path(item.data(Qt.UserRole)))

    def _editor_changed(self) -> None:
        if self.selected_script is None:
            return
        dirty = self.editor.toPlainText() != self.current_text
        suffix = " *" if dirty else ""
        self.editor_title.setText(f"{self.selected_script.name}{suffix}")
        self._refresh_target_info()

    def _maybe_save_or_continue(self) -> bool:
        if self.selected_script is None:
            return True
        if self.editor.toPlainText() == self.current_text:
            return True
        answer = QMessageBox.question(
            self,
            "Unsaved script",
            "The current script has unsaved changes. Save before switching?",
            QMessageBox.Save | QMessageBox.Discard | QMessageBox.Cancel,
            QMessageBox.Save,
        )
        if answer == QMessageBox.Cancel:
            return False
        if answer == QMessageBox.Save:
            self.save_script()
        return True

    def load_script(self, path: Path) -> None:
        try:
            path = validate_lua_script(path)
            text = path.read_text(encoding="utf-8")
        except Exception as exc:
            self._show_error(str(exc))
            return
        self.selected_script = path
        self.current_text = text
        self.editor.blockSignals(True)
        self.editor.setPlainText(text)
        self.editor.blockSignals(False)
        self.editor_title.setText(path.name)
        self.config.last_script = str(path)
        save_config(self.config)
        self._refresh_target_info()

    def open_script_file(self) -> None:
        path, _ = QFileDialog.getOpenFileName(
            self,
            "Open Lua script",
            str(self.config.workspace_path),
            "Lua scripts (*.lua)",
        )
        if path:
            self.load_script(Path(path))

    def save_script(self) -> None:
        if self.selected_script is None:
            self._show_error("No script selected")
            return
        try:
            self.selected_script.write_text(self.editor.toPlainText(), encoding="utf-8")
            self.current_text = self.editor.toPlainText()
            self.config.last_script = str(self.selected_script)
            save_config(self.config)
            self._set_status(f"Saved {self.selected_script.name}")
            self._refresh_target_info()
        except Exception as exc:
            self._show_error(str(exc))

    def save_settings(self, silent: bool = False) -> None:
        try:
            self.config.host = self.host_edit.text().strip() or self.config.host
            self.config.port = int(self.port_edit.text().strip() or self.config.port)
            self.config.timeout_ms = int(self.timeout_edit.text().strip() or self.config.timeout_ms)
            self.config.script_workspace = self.workspace_edit.text().strip() or self.config.script_workspace
            self.config.target_root = self.target_root_edit.text().strip() or self.config.target_root
            save_config(self.config)
            if not silent:
                self._set_status("Config saved")
        except Exception as exc:
            self._show_error(str(exc))

    def _refresh_target_info(self) -> None:
        if self.selected_script is None:
            self.target_label.setText("Target: (none)")
            return
        try:
            info = script_info(self.config, self.selected_script)
            self.target_label.setText(
                f"Target: {info.target_path}    Size: {info.size}    CRC32: 0x{info.crc32:08x}"
            )
        except Exception as exc:
            self.target_label.setText(f"Target: {target_path_for(self.config, self.selected_script)}    {exc}")

    def _ensure_saved_script(self) -> Path | None:
        if self.selected_script is None:
            self._show_error("No script selected")
            return None
        if self.editor.toPlainText() != self.current_text:
            self._show_error("Save the script before uploading or running.")
            return None
        try:
            return validate_lua_script(self.selected_script)
        except Exception as exc:
            self._show_error(str(exc))
            return None

    def test_connection(self) -> None:
        self.save_settings(silent=True)
        self._run_task("Connect/Test", lambda: test_connection(self.config))

    def refresh_lua_status(self) -> None:
        self.save_settings(silent=True)
        self._run_task("Lua Status", lambda: lua_status(self.config))

    def refresh_log(self) -> None:
        self.save_settings(silent=True)
        self._run_task("Lua Log Tail", lambda: lua_log_tail(self.config, 2048))

    def refresh_history(self) -> None:
        self.save_settings(silent=True)
        self._run_task("Lua History", lambda: lua_history(self.config))

    def _generate_instrument_script(self, generator: Callable[[], Path]) -> None:
        try:
            path = generator()
            self.load_script(path)
            self._set_status(f"Generated {path.name}")
        except Exception as exc:
            self._show_error(str(exc))

    def _run_generated_script(self, path: Path, name: str) -> None:
        self.save_settings(silent=True)

        def task() -> tuple[object, object]:
            info, upload_result = upload_script(self.config, path, force=True)
            run_result = run_script(self.config, info.target_path)
            return upload_result, run_result

        self._run_task(name, task)

    def generate_awg_apply_script(self) -> Path:
        channels: list[AwgChannelConfig] = []
        for channel, widgets in self.awg_widgets.items():
            channels.append(AwgChannelConfig(
                channel=channel,
                freq=widgets["freq"].value(),
                vpp=widgets["vpp"].value(),
                offset=widgets["offset"].value(),
                wave=widgets["wave"].currentText(),
                output=widgets["output"].isChecked(),
            ))
        return write_generated_script("awg_apply.lua", generate_awg_script(channels))

    def apply_awg(self) -> None:
        try:
            path = self.generate_awg_apply_script()
            self.load_script(path)
            self._run_generated_script(path, "AWG Apply")
        except Exception as exc:
            self._show_error(str(exc))

    def generate_osc_apply_script(self) -> Path:
        channels: list[OscChannelConfig] = []
        for channel, widgets in self.osc_channel_widgets.items():
            channels.append(OscChannelConfig(
                channel=channel,
                enabled=widgets["enabled"].isChecked(),
                waveform=widgets["waveform"].isChecked(),
                vscale=widgets["vscale"].value(),
                voffset=widgets["voffset"].value(),
                coupling=widgets["coupling"].currentText(),
                probe=int(widgets["probe"].currentText()),
            ))
        measures = [name for name, checkbox in self.osc_measure_widgets.items()
                    if checkbox.isChecked()]
        cfg = OscConfig(
            action=self.osc_action.currentText(),
            auto_channel=self.osc_auto_channel.currentText(),
            time_scale=self.osc_time_scale.value(),
            time_offset=self.osc_time_offset.value(),
            acquire_mode=self.osc_acquire.currentText(),
            trigger_mode=self.osc_trigger_mode.currentText(),
            trigger_source=self.osc_trigger_source.currentText(),
            trigger_slope=self.osc_trigger_slope.currentText(),
            trigger_level_channel=self.osc_trigger_level_ch.currentText(),
            trigger_level=self.osc_trigger_level.value(),
            channels=channels,
            measure_channel=self.osc_measure_channel.currentText(),
            measures=measures,
        )
        return write_generated_script("osc_apply.lua", generate_osc_script(cfg))

    def apply_osc(self) -> None:
        try:
            path = self.generate_osc_apply_script()
            self.load_script(path)
            self._run_generated_script(path, "OSC Apply")
        except Exception as exc:
            self._show_error(str(exc))

    def generate_lcr_apply_script(self) -> Path:
        result_values = {name: spin.value() for name, spin in self.lcr_result_spins.items()}
        cfg = LcrConfig(
            action=self.lcr_action.currentText(),
            enabled=self.lcr_enabled.isChecked(),
            freq=self.lcr_freq.value(),
            level=self.lcr_level.value(),
            primary=self.lcr_primary.currentText(),
            equiv=self.lcr_equiv.currentText(),
            range_mode=self.lcr_range.currentText(),
            condition=self.lcr_condition.currentText(),
            read=self.lcr_read.isChecked(),
            write_result=self.lcr_write_result.isChecked(),
            result_values=result_values,
        )
        return write_generated_script("lcr_apply.lua", generate_lcr_script(cfg))

    def apply_lcr(self) -> None:
        try:
            path = self.generate_lcr_apply_script()
            self.load_script(path)
            self._run_generated_script(path, "LCR Apply")
        except Exception as exc:
            self._show_error(str(exc))

    def upload_script(self) -> None:
        self.save_settings(silent=True)
        script = self._ensure_saved_script()
        if script is None:
            return
        info = script_info(self.config, script)
        if QMessageBox.question(
            self,
            "Upload script",
            f"Upload {script.name} to {info.target_path}?\n\n"
            f"size={info.size} crc=0x{info.crc32:08x}\nExisting target will be overwritten.",
            QMessageBox.Yes | QMessageBox.No,
            QMessageBox.No,
        ) != QMessageBox.Yes:
            return
        self._run_task("Upload", lambda: upload_script(self.config, script, force=True))

    def run_selected_script(self) -> None:
        self.save_settings(silent=True)
        script = self._ensure_saved_script()
        if script is None:
            return
        target = self.last_target_path or target_path_for(self.config, script)
        if QMessageBox.question(
            self,
            "Run script",
            f"Run {target} with timeout={self.config.timeout_ms} ms?",
            QMessageBox.Yes | QMessageBox.No,
            QMessageBox.No,
        ) != QMessageBox.Yes:
            return
        self._run_task("Run", lambda: run_script(self.config, target))

    def upload_and_run_script(self) -> None:
        self.save_settings(silent=True)
        script = self._ensure_saved_script()
        if script is None:
            return
        info = script_info(self.config, script)
        if QMessageBox.question(
            self,
            "Upload and run script",
            f"Upload {script.name} to {info.target_path}, then run it?",
            QMessageBox.Yes | QMessageBox.No,
            QMessageBox.No,
        ) != QMessageBox.Yes:
            return

        def task() -> tuple[object, object]:
            uploaded_info, upload_result = upload_script(self.config, script, force=True)
            run_result = run_script(self.config, uploaded_info.target_path)
            return upload_result, run_result

        self._run_task("Upload + Run", task)

    def _run_task(self, name: str, fn: Callable[[], object]) -> None:
        self._set_busy(True, name)
        worker = Worker(name, fn)
        worker.signals.done.connect(self._task_done)
        worker.signals.failed.connect(self._task_failed)
        self.thread_pool.start(worker)

    def _set_busy(self, busy: bool, name: str = "") -> None:
        for button in [self.btn_save_script, self.btn_upload, self.btn_run, self.btn_upload_run]:
            button.setEnabled(not busy)
        self._set_status(f"{name}..." if busy else "Ready")

    @Slot(str, object)
    def _task_done(self, name: str, result: object) -> None:
        self._set_busy(False)
        self._set_status(f"{name} OK")
        if name == "Connect/Test":
            ping, status = result
            self.status_text.setPlainText(f"{ping}\n{status}")
        elif name == "Lua Status":
            self.status_text.setPlainText(str(result))
        elif name == "Lua Log Tail":
            self.log_text.setPlainText(str(result))
        elif name == "Lua History":
            self.history_text.setPlainText(str(result))
        elif name == "Upload":
            info, upload = result
            self.last_target_path = info.target_path
            self.status_text.setPlainText(upload.response)
        elif name == "Run":
            self.status_text.setPlainText(str(result))
        elif name == "Upload + Run":
            upload, run = result
            self.last_target_path = upload.target_path
            self.status_text.setPlainText(f"{upload.response}\n{run}")
        elif name in {"AWG Apply", "OSC Apply", "LCR Apply"}:
            upload, run = result
            self.last_target_path = upload.target_path
            self.status_text.setPlainText(f"{upload.response}\n{run}")
            self.refresh_log()

    @Slot(str, str, str)
    def _task_failed(self, name: str, message: str, details: str) -> None:
        self._set_busy(False)
        self._set_status(f"{name} failed")
        self.status_text.setPlainText(details)
        if hasattr(self, "right_tabs"):
            self.right_tabs.setCurrentWidget(self.status_text)
        self._show_error(message)

    def _show_error(self, message: str) -> None:
        QMessageBox.critical(self, "LuaConsole", message)

    def _set_status(self, message: str) -> None:
        if self.statusBar():
            self.statusBar().showMessage(message)


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Qt GUI console for the MCU WiFi Lua service.")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    parse_args(sys.argv[1:] if argv is None else argv)
    app = QApplication(sys.argv)
    window = LuaConsoleWindow()
    window.show()
    return app.exec()


if __name__ == "__main__":
    raise SystemExit(main())
