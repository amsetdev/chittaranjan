"""Serial Monitor tab - connection controls, terminal output, manual command input."""

from PyQt5.QtWidgets import (
    QWidget, QLabel, QLineEdit, QPushButton, QVBoxLayout, QHBoxLayout,
    QGroupBox, QComboBox, QTextEdit, QCheckBox,
)
from PyQt5.QtCore import Qt, pyqtSignal
from PyQt5.QtGui import QTextCursor
from serial.tools import list_ports


class SerialMonitorTab(QWidget):
    """Serial monitor with connect/disconnect, terminal view, and command input."""

    connect_requested = pyqtSignal(str, int)  # port, baudrate
    disconnect_requested = pyqtSignal()
    manual_command_sent = pyqtSignal(str)

    def __init__(self, parent=None):
        super().__init__(parent)
        self._build_ui()

    @property
    def port(self):
        text = self.port_combo.currentText()
        if text == "No ports found":
            return None
        return text.split(" - ")[0]

    @property
    def baudrate(self):
        return int(self.baud_combo.currentText())

    def log_message(self, message):
        self.output.moveCursor(QTextCursor.End)
        self.output.insertPlainText(message)
        if self.autoscroll_check.isChecked():
            self.output.moveCursor(QTextCursor.End)
            self.output.ensureCursorVisible()

    def update_connection_status(self, connected, message):
        if connected:
            self.connect_btn.setEnabled(False)
            self.disconnect_btn.setEnabled(True)
            self.status_label.setText("Connected")
            self.status_label.setStyleSheet(
                "font-weight: bold; font-size: 8pt; padding: 4px;"
                "border-radius: 4px; background-color: #38a169; color: white;"
            )
        else:
            self.connect_btn.setEnabled(True)
            self.disconnect_btn.setEnabled(False)
            self.status_label.setText("Disconnected")
            self.status_label.setStyleSheet(
                "font-weight: bold; font-size: 8pt; padding: 4px;"
                "border-radius: 4px; background-color: #e53e3e; color: white;"
            )

    def clear(self):
        self.output.clear()

    def _build_ui(self):
        layout = QVBoxLayout()
        layout.setSpacing(4)
        layout.setContentsMargins(4, 4, 4, 4)

        # Toolbar
        toolbar = QGroupBox("Connection")
        tb_layout = QHBoxLayout()
        tb_layout.setSpacing(4)
        tb_layout.setContentsMargins(6, 14, 6, 4)

        tb_layout.addWidget(QLabel("Port:"))
        self.port_combo = QComboBox()
        self.port_combo.setMinimumWidth(180)
        self.refresh_ports()
        tb_layout.addWidget(self.port_combo)

        tb_layout.addWidget(QLabel("Baud:"))
        self.baud_combo = QComboBox()
        self.baud_combo.addItems(
            ["9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"]
        )
        self.baud_combo.setCurrentText("115200")
        self.baud_combo.setMaximumWidth(90)
        tb_layout.addWidget(self.baud_combo)

        self.connect_btn = QPushButton("Connect")
        self.connect_btn.setObjectName("connectButton")
        self.connect_btn.clicked.connect(self._on_connect)
        tb_layout.addWidget(self.connect_btn)

        self.disconnect_btn = QPushButton("Disconnect")
        self.disconnect_btn.setObjectName("disconnectButton")
        self.disconnect_btn.clicked.connect(self.disconnect_requested)
        self.disconnect_btn.setEnabled(False)
        tb_layout.addWidget(self.disconnect_btn)

        refresh_btn = QPushButton("Refresh")
        refresh_btn.clicked.connect(self.refresh_ports)
        tb_layout.addWidget(refresh_btn)

        tb_layout.addSpacing(12)

        clear_btn = QPushButton("Clear")
        clear_btn.clicked.connect(self.clear)
        tb_layout.addWidget(clear_btn)

        self.autoscroll_check = QCheckBox("Scroll")
        self.autoscroll_check.setChecked(True)
        tb_layout.addWidget(self.autoscroll_check)

        self.timestamp_check = QCheckBox("Time")
        self.timestamp_check.setChecked(True)
        tb_layout.addWidget(self.timestamp_check)

        toolbar.setLayout(tb_layout)
        layout.addWidget(toolbar)

        # Terminal
        self.output = QTextEdit()
        self.output.setReadOnly(True)
        self.output.setPlaceholderText("Serial output will appear here...")
        layout.addWidget(self.output, 1)

        # Bottom bar
        bottom = QHBoxLayout()
        bottom.setSpacing(4)

        self.status_label = QLabel("Disconnected")
        self.status_label.setFixedWidth(110)
        self.status_label.setAlignment(Qt.AlignCenter)
        self.status_label.setStyleSheet(
            "font-weight: bold; font-size: 8pt; padding: 4px;"
            "border-radius: 4px; background-color: #e53e3e; color: white;"
        )
        bottom.addWidget(self.status_label)

        self.cmd_input = QLineEdit()
        self.cmd_input.setPlaceholderText("Type command and press Enter...")
        self.cmd_input.returnPressed.connect(self._on_send_command)
        bottom.addWidget(self.cmd_input, 1)

        send_btn = QPushButton("Send")
        send_btn.clicked.connect(self._on_send_command)
        bottom.addWidget(send_btn)

        layout.addLayout(bottom)
        self.setLayout(layout)

    def refresh_ports(self):
        self.port_combo.clear()
        ports = list_ports.comports()
        for p in ports:
            self.port_combo.addItem(f"{p.device} - {p.description}")
        if not ports:
            self.port_combo.addItem("No ports found")

    def _on_connect(self):
        if self.port is None:
            return
        self.connect_requested.emit(self.port, self.baudrate)

    def _on_send_command(self):
        cmd = self.cmd_input.text().strip()
        if cmd:
            self.manual_command_sent.emit(cmd)
            self.cmd_input.clear()
