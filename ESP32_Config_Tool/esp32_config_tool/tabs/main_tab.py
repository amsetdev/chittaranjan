"""Main Config tab - connection settings, modbus registers, file upload, transmission controls."""

import traceback
import pandas as pd

from PyQt5.QtWidgets import (
    QWidget, QLabel, QPushButton, QVBoxLayout, QHBoxLayout,
    QFileDialog, QSpinBox, QGroupBox, QGridLayout, QTableWidget,
    QTableWidgetItem, QMessageBox, QComboBox, QProgressBar, QHeaderView,
)
from PyQt5.QtCore import Qt, pyqtSignal
from serial.tools import list_ports


class MainConfigTab(QWidget):
    """Main configuration tab with connection, modbus, file upload, and transmission UI."""

    send_requested = pyqtSignal()
    send_single_requested = pyqtSignal()
    stop_requested = pyqtSignal()
    read_config_requested = pyqtSignal()
    file_loaded = pyqtSignal(list)

    def __init__(self, parent=None):
        super().__init__(parent)
        self._json_data = []
        self._build_ui()

    # ------------------------------------------------------------------
    # Properties
    # ------------------------------------------------------------------

    @property
    def com_port(self):
        text = self.com_port_dropdown.currentText()
        if text == "No ports found":
            return None
        return text.split(" - ")[0]

    @property
    def baudrate(self):
        return int(self.baudrate_combo.currentText())

    @property
    def slave_id(self):
        return self.slave_id_input.value()

    @property
    def packet_size(self):
        return self.packet_size_input.value()

    @property
    def coils(self):
        return self.num_coils_input.value()

    @property
    def alerts(self):
        return self.num_alerts_input.value()

    @property
    def holding_ints(self):
        return self.num_holding_ints.value()

    @property
    def holding_floats(self):
        return self.num_holding_floats.value()

    @property
    def holding_double_ints(self):
        return self.num_holding_double_ints.value()

    @property
    def input_ints(self):
        return self.num_input_ints.value()

    @property
    def input_floats(self):
        return self.num_input_floats.value()

    @property
    def input_double_ints(self):
        return self.num_input_double_ints.value()

    @property
    def json_data(self):
        return self._json_data

    # ------------------------------------------------------------------
    # Public slots
    # ------------------------------------------------------------------

    def set_sending(self, active):
        self.send_button.setEnabled(not active)
        self.stop_button.setEnabled(active)

    def set_status(self, text):
        self.response_label.setText(text)

    def update_progress(self, current, total, status):
        if total > 0:
            pct = int((current / total) * 100)
            self.progress_bar.setValue(pct)
            self.progress_bar.setFormat(f"{current}/{total} ({pct}%)")
            self.progress_label.setText(status)
            remaining = total - current
            self.packet_info_label.setText(
                f"Remaining: {remaining} packet{'s' if remaining != 1 else ''}"
            )
        else:
            self.progress_bar.setValue(0)
            self.progress_bar.setFormat("Ready")

    def load_config_values(self, config):
        self.slave_id_input.setValue(config.get("slave_id", 1))
        self.num_coils_input.setValue(config.get("coils", 0))
        self.num_alerts_input.setValue(config.get("alerts", 0))

        h = config.get("holdings", {})
        self.num_holding_ints.setValue(h.get("ints", 0))
        self.num_holding_floats.setValue(h.get("floats", 0))
        self.num_holding_double_ints.setValue(h.get("double_ints", 0))

        inp = config.get("inputs", {})
        self.num_input_ints.setValue(inp.get("ints", 0))
        self.num_input_floats.setValue(inp.get("floats", 0))
        self.num_input_double_ints.setValue(inp.get("double_ints", 0))

        self._json_data = config.get("data", [])
        self._populate_table(self._json_data)
        self.file_name_label.setText("Loaded from config file")

    # ------------------------------------------------------------------
    # UI construction
    # ------------------------------------------------------------------

    def _build_ui(self):
        layout = QVBoxLayout()
        layout.setSpacing(4)
        layout.setContentsMargins(4, 4, 4, 4)

        top_row = QHBoxLayout()
        top_row.setSpacing(4)
        top_row.addWidget(self._build_connection_group(), 1)
        top_row.addWidget(self._build_modbus_group(), 1)

        layout.addLayout(top_row)
        layout.addWidget(self._build_file_group(), 1)
        layout.addWidget(self._build_transmission_group())
        self.setLayout(layout)

    def _build_connection_group(self):
        group = QGroupBox("Connection")
        grid = QGridLayout()
        grid.setSpacing(3)
        grid.setContentsMargins(6, 14, 6, 4)

        grid.addWidget(QLabel("COM Port:"), 0, 0)
        self.com_port_dropdown = QComboBox()
        self.refresh_ports()
        grid.addWidget(self.com_port_dropdown, 0, 1)
        refresh_btn = QPushButton("Refresh")
        refresh_btn.setMaximumWidth(70)
        refresh_btn.clicked.connect(self.refresh_ports)
        grid.addWidget(refresh_btn, 0, 2)

        grid.addWidget(QLabel("Baud Rate:"), 1, 0)
        self.baudrate_combo = QComboBox()
        self.baudrate_combo.addItems(
            ["9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"]
        )
        self.baudrate_combo.setCurrentText("115200")
        grid.addWidget(self.baudrate_combo, 1, 1, 1, 2)

        grid.addWidget(QLabel("Slave ID:"), 2, 0)
        self.slave_id_input = QSpinBox()
        self.slave_id_input.setRange(1, 247)
        self.slave_id_input.setValue(1)
        grid.addWidget(self.slave_id_input, 2, 1, 1, 2)

        grid.addWidget(QLabel("Rec/Pkt:"), 3, 0)
        self.packet_size_input = QSpinBox()
        self.packet_size_input.setRange(1, 50)
        self.packet_size_input.setValue(10)
        self.packet_size_input.setToolTip("Number of data records per packet (1-50)")
        grid.addWidget(self.packet_size_input, 3, 1, 1, 2)

        grid.setColumnStretch(0, 0)
        grid.setColumnStretch(1, 1)
        grid.setColumnStretch(2, 0)
        group.setLayout(grid)
        return group

    def _build_modbus_group(self):
        group = QGroupBox("Modbus Registers")
        grid = QGridLayout()
        grid.setSpacing(3)
        grid.setContentsMargins(6, 14, 6, 4)

        grid.addWidget(QLabel("Coils:"), 0, 0)
        self.num_coils_input = QSpinBox()
        self.num_coils_input.setRange(0, 1500)
        grid.addWidget(self.num_coils_input, 0, 1)
        grid.addWidget(QLabel("Alerts:"), 0, 2)
        self.num_alerts_input = QSpinBox()
        self.num_alerts_input.setRange(0, 100)
        grid.addWidget(self.num_alerts_input, 0, 3)

        for col_offset, label_text in [(0, "-- Holding --"), (2, "-- Input --")]:
            hdr = QLabel(label_text)
            hdr.setAlignment(Qt.AlignCenter)
            hdr.setStyleSheet(
                "font-weight: bold; color: #4a6fa5; font-size: 8pt; padding: 0;"
            )
            grid.addWidget(hdr, 1, col_offset, 1, 2)

        grid.addWidget(QLabel("Ints:"), 2, 0)
        self.num_holding_ints = QSpinBox()
        self.num_holding_ints.setRange(0, 1500)
        grid.addWidget(self.num_holding_ints, 2, 1)

        grid.addWidget(QLabel("Floats:"), 3, 0)
        self.num_holding_floats = QSpinBox()
        self.num_holding_floats.setRange(0, 1500)
        grid.addWidget(self.num_holding_floats, 3, 1)

        grid.addWidget(QLabel("DblInt:"), 4, 0)
        self.num_holding_double_ints = QSpinBox()
        self.num_holding_double_ints.setRange(0, 1500)
        grid.addWidget(self.num_holding_double_ints, 4, 1)

        grid.addWidget(QLabel("Ints:"), 2, 2)
        self.num_input_ints = QSpinBox()
        self.num_input_ints.setRange(0, 1500)
        grid.addWidget(self.num_input_ints, 2, 3)

        grid.addWidget(QLabel("Floats:"), 3, 2)
        self.num_input_floats = QSpinBox()
        self.num_input_floats.setRange(0, 1500)
        grid.addWidget(self.num_input_floats, 3, 3)

        grid.addWidget(QLabel("DblInt:"), 4, 2)
        self.num_input_double_ints = QSpinBox()
        self.num_input_double_ints.setRange(0, 1500)
        grid.addWidget(self.num_input_double_ints, 4, 3)

        grid.setColumnStretch(0, 0)
        grid.setColumnStretch(1, 1)
        grid.setColumnStretch(2, 0)
        grid.setColumnStretch(3, 1)
        group.setLayout(grid)
        return group

    def _build_file_group(self):
        group = QGroupBox("Data File")
        layout = QVBoxLayout()
        layout.setSpacing(3)
        layout.setContentsMargins(6, 14, 6, 4)

        row = QHBoxLayout()
        row.setSpacing(6)
        self.upload_button = QPushButton("Upload Excel")
        self.upload_button.setMaximumWidth(120)
        self.upload_button.clicked.connect(self._on_upload)
        row.addWidget(self.upload_button)

        self.file_name_label = QLabel("No file selected")
        self.file_name_label.setStyleSheet(
            "color: #a0aec0; font-style: italic; font-size: 8pt;"
        )
        row.addWidget(self.file_name_label, 1)
        layout.addLayout(row)

        self.table = QTableWidget()
        self.table.setColumnCount(2)
        self.table.setHorizontalHeaderLabels(["Label", "Address"])
        self.table.setAlternatingRowColors(True)
        self.table.verticalHeader().setDefaultSectionSize(20)
        self.table.verticalHeader().setVisible(False)
        header = self.table.horizontalHeader()
        header.setSectionResizeMode(0, QHeaderView.Stretch)
        header.setSectionResizeMode(1, QHeaderView.Interactive)
        self.table.setColumnWidth(1, 100)
        layout.addWidget(self.table)

        group.setLayout(layout)
        return group

    def _build_transmission_group(self):
        group = QGroupBox("Transmission")
        layout = QVBoxLayout()
        layout.setSpacing(3)
        layout.setContentsMargins(6, 14, 6, 4)

        prog_row = QHBoxLayout()
        prog_row.setSpacing(6)
        self.progress_bar = QProgressBar()
        self.progress_bar.setRange(0, 100)
        self.progress_bar.setValue(0)
        self.progress_bar.setTextVisible(True)
        self.progress_bar.setFormat("Ready")
        prog_row.addWidget(self.progress_bar, 1)

        self.progress_label = QLabel("Ready")
        self.progress_label.setStyleSheet(
            "font-weight: bold; font-size: 8pt; color: #4a5568;"
        )
        self.progress_label.setMinimumWidth(100)
        prog_row.addWidget(self.progress_label)

        self.packet_info_label = QLabel("")
        self.packet_info_label.setStyleSheet("color: #a0aec0; font-size: 8pt;")
        self.packet_info_label.setMinimumWidth(120)
        prog_row.addWidget(self.packet_info_label)
        layout.addLayout(prog_row)

        btn_row = QHBoxLayout()
        btn_row.setSpacing(4)

        self.response_label = QLabel("Ready")
        self.response_label.setStyleSheet(
            "font-weight: bold; font-size: 8pt; color: #2d3748;"
            "background: #edf2f7; border-radius: 4px; padding: 3px 8px;"
        )
        btn_row.addWidget(self.response_label, 1)

        self.stop_button = QPushButton("Stop")
        self.stop_button.setObjectName("stopButton")
        self.stop_button.clicked.connect(self.stop_requested)
        self.stop_button.setEnabled(False)
        btn_row.addWidget(self.stop_button)

        self.read_button = QPushButton("Read Config")
        self.read_button.setObjectName("warningButton")
        self.read_button.clicked.connect(self.read_config_requested)
        btn_row.addWidget(self.read_button)

        self.single_json_button = QPushButton("Single JSON")
        self.single_json_button.clicked.connect(self.send_single_requested)
        self.single_json_button.setToolTip("Send all data as a single JSON (legacy)")
        btn_row.addWidget(self.single_json_button)

        self.send_button = QPushButton("Send Packets")
        self.send_button.setObjectName("sendButton")
        self.send_button.clicked.connect(self.send_requested)
        self.send_button.setToolTip("Send data as multiple packets with ACK verification")
        btn_row.addWidget(self.send_button)

        layout.addLayout(btn_row)
        group.setLayout(layout)
        return group

    # ------------------------------------------------------------------
    # Internal handlers
    # ------------------------------------------------------------------

    def refresh_ports(self):
        self.com_port_dropdown.clear()
        ports = list_ports.comports()
        for port in ports:
            self.com_port_dropdown.addItem(f"{port.device} - {port.description}")
        if not ports:
            self.com_port_dropdown.addItem("No ports found")

    def _on_upload(self):
        file_path, _ = QFileDialog.getOpenFileName(
            self,
            "Select Excel File",
            "",
            "Excel Files (*.xlsx *.xls);;CSV Files (*.csv);;All Files (*)",
        )
        if not file_path:
            self.file_name_label.setText("No file selected")
            return

        self.file_name_label.setText(f"File: {file_path.split('/')[-1]}")
        try:
            df = pd.read_csv(file_path) if file_path.endswith(".csv") else pd.read_excel(file_path)
            df.columns = df.columns.str.strip()

            # Identify Label and Address columns
            label_col = None
            addr_col = None
            for col in df.columns:
                cl = str(col).lower()
                if label_col is None and ("label" in cl or "name" in cl):
                    label_col = col
                elif addr_col is None and ("address" in cl or "addr" in cl):
                    addr_col = col

            # Fallback to first two columns if not identified
            if label_col is None:
                label_col = df.columns[0]
            if addr_col is None:
                addr_col = df.columns[1] if len(df.columns) > 1 else df.columns[0]

            # Keep only Label and Address
            df = df[[label_col, addr_col]].copy()
            df.columns = ["Label", "Address"]

            self._json_data = df.to_dict(orient="records")
            self._populate_table_from_df(df)
            self.file_loaded.emit(self._json_data)
            self.response_label.setText(
                f"Loaded {len(self._json_data)} records from {file_path.split('/')[-1]}"
            )

        except Exception:
            print(traceback.format_exc())
            QMessageBox.critical(
                self, "Error", f"Failed to read file:\n{traceback.format_exc()}"
            )

    def _populate_table_from_df(self, df):
        self.table.setRowCount(len(df))
        self.table.setColumnCount(2)
        self.table.setHorizontalHeaderLabels(["Label", "Address"])
        header = self.table.horizontalHeader()
        header.setSectionResizeMode(0, QHeaderView.Stretch)
        header.setSectionResizeMode(1, QHeaderView.Interactive)
        self.table.setColumnWidth(1, 100)

        for row_idx, row in df.iterrows():
            for col_idx in range(min(2, len(row))):
                self.table.setItem(
                    row_idx, col_idx, QTableWidgetItem(str(row.iloc[col_idx]))
                )

    def _populate_table(self, records):
        self.table.setRowCount(len(records))
        self.table.setColumnCount(2)
        for i, rec in enumerate(records):
            self.table.setItem(i, 0, QTableWidgetItem(rec.get("Label", "")))
            self.table.setItem(i, 1, QTableWidgetItem(str(rec.get("Address", ""))))
