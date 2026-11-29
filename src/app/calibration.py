"""BNO055 calibration UI and calibration-file persistence helpers."""

from __future__ import annotations

import datetime as _datetime
import json
import os
import tempfile
from pathlib import Path
from typing import Any

from PyQt6.QtCore import Qt, pyqtSignal
from PyQt6.QtGui import QFont
from PyQt6.QtWidgets import (
    QDialog,
    QFileDialog,
    QGridLayout,
    QGroupBox,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QProgressBar,
    QPushButton,
    QTextEdit,
    QVBoxLayout,
)


CALIBRATION_FORMAT_VERSION = 1
CALIBRATION_OFFSET_COUNT = 11


def _normalise_offsets(offsets: str | list[int] | tuple[int, ...]) -> list[int]:
    """Return exactly eleven integer BNO055 offset values."""
    if isinstance(offsets, str):
        values = [part.strip() for part in offsets.split(",")]
    else:
        values = list(offsets)

    if len(values) != CALIBRATION_OFFSET_COUNT:
        raise ValueError("A BNO055 calibration must contain 11 offsets")

    try:
        return [int(value) for value in values]
    except (TypeError, ValueError) as exc:
        raise ValueError("BNO055 calibration offsets must be integers") from exc


def save_calibration_file(
    path: str,
    offsets: str | list[int] | tuple[int, ...],
    status: tuple[int, int, int, int] | None = None,
) -> None:
    """Write a validated calibration file atomically."""
    normalised = _normalise_offsets(offsets)
    target = Path(path).expanduser()
    if target.suffix.lower() != ".json":
        target = target.with_suffix(".json")
    target.parent.mkdir(parents=True, exist_ok=True)

    record: dict[str, Any] = {
        "format_version": CALIBRATION_FORMAT_VERSION,
        "sensor": "Adafruit BNO055",
        "saved_at": _datetime.datetime.now().astimezone().isoformat(),
        "offsets": normalised,
    }
    if status is not None:
        record["calibration_status"] = {
            "system": int(status[0]),
            "gyro": int(status[1]),
            "accelerometer": int(status[2]),
            "magnetometer": int(status[3]),
        }

    temporary_path: str | None = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w",
            encoding="utf-8",
            dir=target.parent,
            prefix=f".{target.stem}.",
            suffix=".tmp",
            delete=False,
        ) as handle:
            json.dump(record, handle, indent=2)
            handle.write("\n")
            temporary_path = handle.name
        os.replace(temporary_path, target)
    finally:
        if temporary_path and os.path.exists(temporary_path):
            os.unlink(temporary_path)


def load_calibration_file(path: str) -> dict[str, Any]:
    """Read and validate a BNO055 calibration file.

    The old ``{"offsets": "1,2,..."}`` format is accepted so existing
    calibration files remain usable.
    """
    target = Path(path).expanduser()
    with target.open("r", encoding="utf-8") as handle:
        record = json.load(handle)

    if not isinstance(record, dict):
        raise ValueError("Calibration file must contain a JSON object")
    if record.get("format_version", CALIBRATION_FORMAT_VERSION) != CALIBRATION_FORMAT_VERSION:
        raise ValueError("Unsupported calibration file version")

    offsets = _normalise_offsets(record.get("offsets", ""))
    record["offsets"] = offsets
    return record


class StaticCalibrationDialog(QDialog):
    """Live BNO055 calibration monitor with explicit file and lock states."""

    save_requested = pyqtSignal(str)
    load_requested = pyqtSignal(str)

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setWindowTitle("BNO055 IMU Calibration")
        self.setMinimumSize(700, 640)
        self.resize(700, 640)

        self._calibration_status = (0, 0, 0, 0)
        self._calibration_locked = False
        self._operation: str | None = None
        self._operation_path: str | None = None

        main_layout = QVBoxLayout(self)

        header = QLabel(
            "<h2>BNO055 calibration</h2>"
            "The BNO055 performs calibration in firmware. Keep the device still "
            "for the gyro, rotate it through the magnetometer figure-eight, and "
            "follow the sensor status until all four values reach 3/3."
        )
        header.setWordWrap(True)
        main_layout.addWidget(header)

        self.lbl_state = QLabel("Waiting for calibration status from the BNO055")
        self.lbl_state.setWordWrap(True)
        self.lbl_state.setStyleSheet(
            "padding: 8px; border: 1px solid #999; border-radius: 4px;"
        )
        main_layout.addWidget(self.lbl_state)

        file_group = QGroupBox("Calibration file")
        file_layout = QHBoxLayout(file_group)
        file_layout.addWidget(QLabel("Path:"))
        self.path_edit = QLineEdit()
        self.path_edit.setPlaceholderText("Choose a JSON calibration file")
        self.path_edit.setReadOnly(True)
        file_layout.addWidget(self.path_edit, 1)
        main_layout.addWidget(file_group)

        grid = QGridLayout()
        grid.setColumnStretch(1, 1)
        main_layout.addLayout(grid)

        def create_sensor_row(row: int, name: str, instructions: str):
            lbl_name = QLabel(f"<b>{name}</b>")
            lbl_name.setMinimumWidth(150)
            lbl_inst = QLabel(instructions)
            lbl_inst.setWordWrap(True)
            lbl_inst.setStyleSheet("color: #555;")

            pbar = QProgressBar()
            pbar.setRange(0, 3)
            pbar.setValue(0)
            pbar.setFormat("%v / 3")
            pbar.setFixedWidth(100)

            grid.addWidget(lbl_name, row, 0, Qt.AlignmentFlag.AlignTop)
            grid.addWidget(lbl_inst, row, 1, Qt.AlignmentFlag.AlignTop)
            grid.addWidget(pbar, row, 2, Qt.AlignmentFlag.AlignTop)
            return pbar

        self.pb_gyro = create_sensor_row(
            0,
            "Gyroscope",
            "Leave the device completely still on a flat surface for a few seconds.",
        )
        self.pb_mag = create_sensor_row(
            1,
            "Magnetometer",
            "Wave the device in a slow figure-eight away from ferrous objects.",
        )
        self.pb_accel = create_sensor_row(
            2,
            "Accelerometer (automatic)",
            "No separate accelerometer workflow is used by this application. "
            "The BNO055 still reports this value, and the Adafruit driver requires "
            "all four values at 3 before it will export offsets.",
        )
        self.pb_sys = create_sensor_row(
            3,
            "System",
            "The BNO055 fusion system reports 3 when its calibration is complete.",
        )

        log_group = QGroupBox("Calibration activity")
        log_layout = QVBoxLayout(log_group)
        self.log_text = QTextEdit()
        self.log_text.setReadOnly(True)
        self.log_text.setMaximumHeight(130)
        self.log_text.setFont(QFont("Consolas", 8))
        self.log_text.setStyleSheet("background-color: #1a1a2e; color: #ddd;")
        log_layout.addWidget(self.log_text)
        main_layout.addWidget(log_group)

        button_layout = QHBoxLayout()
        self.btn_load = QPushButton("Load calibration...")
        self.btn_load.clicked.connect(self._choose_load_file)
        self.btn_save = QPushButton("Save calibration...")
        self.btn_save.clicked.connect(self._choose_save_file)
        self.btn_unlock = QPushButton("Unlock to recalibrate")
        self.btn_unlock.clicked.connect(self.unlock_calibration)
        self.btn_unlock.setEnabled(False)
        button_layout.addWidget(self.btn_load)
        button_layout.addWidget(self.btn_save)
        button_layout.addWidget(self.btn_unlock)
        main_layout.addLayout(button_layout)

        self.btn_close = QPushButton("Close")
        self.btn_close.setMinimumHeight(36)
        self.btn_close.clicked.connect(self.accept)
        main_layout.addWidget(self.btn_close)

    @property
    def calibration_status(self) -> tuple[int, int, int, int]:
        return self._calibration_status

    @property
    def is_fully_calibrated(self) -> bool:
        return self._calibration_status == (3, 3, 3, 3)

    @property
    def pending_save_path(self) -> str | None:
        return self._operation_path if self._operation == "save" else None

    def _log(self, message: str) -> None:
        self.log_text.append(message)
        scrollbar = self.log_text.verticalScrollBar()
        scrollbar.setValue(scrollbar.maximum())

    def _update_bar(self, pbar: QProgressBar, value: int) -> None:
        value = max(0, min(3, int(value)))
        pbar.setValue(value)
        colour = "#4CAF50" if value == 3 else "#FF9800" if value else "#f44336"
        pbar.setStyleSheet(f"QProgressBar::chunk {{ background-color: {colour}; }}")

    def _refresh_controls(self) -> None:
        busy = self._operation is not None
        self.btn_load.setEnabled(not busy)
        self.btn_save.setEnabled(
            self.is_fully_calibrated and not self._calibration_locked and not busy
        )
        self.btn_unlock.setEnabled(self._calibration_locked and not busy)

    def _choose_save_file(self) -> None:
        path, _ = QFileDialog.getSaveFileName(
            self,
            "Save BNO055 calibration",
            self.path_edit.text() or "bno055_calibration.json",
            "Calibration files (*.json);;All files (*.*)",
        )
        if path:
            if not path.lower().endswith(".json"):
                path += ".json"
            self.path_edit.setText(path)
            self.save_requested.emit(path)

    def _choose_load_file(self) -> None:
        path, _ = QFileDialog.getOpenFileName(
            self,
            "Load BNO055 calibration",
            self.path_edit.text() or "",
            "Calibration files (*.json);;All files (*.*)",
        )
        if path:
            self.path_edit.setText(path)
            self.load_requested.emit(path)

    def update_calib(self, sys_cal: int, gyro: int, accel: int, mag: int) -> None:
        """Store and display every status packet, even while the dialog is hidden."""
        self._calibration_status = tuple(
            max(0, min(3, int(value))) for value in (sys_cal, gyro, accel, mag)
        )
        self._update_bar(self.pb_sys, sys_cal)
        self._update_bar(self.pb_gyro, gyro)
        self._update_bar(self.pb_accel, accel)
        self._update_bar(self.pb_mag, mag)

        if self._calibration_locked:
            return
        if self.is_fully_calibrated:
            self.lbl_state.setText(
                "<b>Ready:</b> BNO055 calibration is complete. "
                "Choose Save calibration... to store it."
            )
            self.lbl_state.setStyleSheet(
                "padding: 8px; border: 2px solid #4CAF50; border-radius: 4px;"
            )
        else:
            self.lbl_state.setText(
                "Calibrating... keep following the instructions until every "
                "sensor reaches 3/3."
            )
            self.lbl_state.setStyleSheet(
                "padding: 8px; border: 1px solid #999; border-radius: 4px;"
            )
        self._refresh_controls()

    def begin_save(self, path: str) -> None:
        self._operation = "save"
        self._operation_path = path
        self.lbl_state.setText("Waiting for the BNO055 to export its calibration offsets...")
        self._log(f"Save requested: {path}")
        self._refresh_controls()

    def begin_load(self, path: str) -> None:
        self._operation = "load"
        self._operation_path = path
        self.lbl_state.setText("Sending the selected calibration to the BNO055...")
        self._log(f"Load requested: {path}")
        self._refresh_controls()

    def show_offsets_saved(self, offsets_str: str) -> None:
        try:
            parts = _normalise_offsets(offsets_str)
        except ValueError:
            self._log(f"Save failed: invalid offsets received: {offsets_str}")
            return
        self._log("Offsets received from the BNO055 and written to the selected file.")
        self._log(f"  Accel: {parts[0:3]} | Gyro: {parts[3:6]} | Mag: {parts[6:9]}")
        self._log(f"  Radius: accel={parts[9]}, mag={parts[10]}")

    def show_offsets_loaded(self, offsets_str: str) -> None:
        try:
            parts = _normalise_offsets(offsets_str)
        except ValueError:
            self._log(f"Load failed: invalid offsets in file: {offsets_str}")
            return
        self._log("Validated offsets sent to the BNO055:")
        self._log(f"  Accel: {parts[0:3]} | Gyro: {parts[3:6]} | Mag: {parts[6:9]}")
        self._log(f"  Radius: accel={parts[9]}, mag={parts[10]}")

    def show_save_success(self) -> None:
        path = self._operation_path or "selected file"
        self._calibration_locked = True
        self._operation = None
        self._operation_path = None
        self.lbl_state.setText(f"<b>Saved and locked:</b> {path}")
        self.lbl_state.setStyleSheet(
            "padding: 8px; border: 2px solid #4CAF50; border-radius: 4px;"
        )
        self._log("Calibration saved successfully. Calibration is now locked.")
        self._refresh_controls()

    def show_loaded_status(self) -> None:
        path = self._operation_path or "selected file"
        self._calibration_locked = True
        self._operation = None
        self._operation_path = None
        self.lbl_state.setText(f"<b>Loaded and locked:</b> {path}")
        self.lbl_state.setStyleSheet(
            "padding: 8px; border: 2px solid #2196F3; border-radius: 4px;"
        )
        self._log("Firmware confirmed: calibration offsets applied and locked.")
        self._refresh_controls()

    def show_no_saved_calibration(self, message: str = "No saved calibration found") -> None:
        self._operation = None
        self._operation_path = None
        self.lbl_state.setText(f"<b>Load failed:</b> {message}")
        self._log(f"Load failed: {message}")
        self._refresh_controls()

    def show_file_error(self, message: str) -> None:
        self._operation = None
        self._operation_path = None
        self.lbl_state.setText(f"<b>File error:</b> {message}")
        self._log(f"File error: {message}")
        self._refresh_controls()

    def show_save_failed(self) -> None:
        self._operation = None
        self._operation_path = None
        self.lbl_state.setText(
            "<b>Save failed:</b> the BNO055 did not report all required "
            "calibration values at 3/3."
        )
        self._log("Save failed: all BNO055 calibration values must be 3/3.")
        self._refresh_controls()

    def show_firmware_save_confirmed(self) -> None:
        self._log("Firmware confirmed that the calibration was saved.")

    def unlock_calibration(self) -> None:
        self._calibration_locked = False
        self.lbl_state.setText("Calibration unlocked. The BNO055 may be recalibrated.")
        self.lbl_state.setStyleSheet(
            "padding: 8px; border: 1px solid #999; border-radius: 4px;"
        )
        self._log("Calibration unlocked by the operator.")
        self._refresh_controls()
