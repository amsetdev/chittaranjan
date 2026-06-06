"""Wi-Fi configuration tab."""

from PyQt5.QtWidgets import (
    QWidget, QLabel, QLineEdit, QPushButton, QVBoxLayout, QHBoxLayout,
    QGroupBox, QGridLayout,
)
from PyQt5.QtCore import pyqtSignal


class WifiTab(QWidget):
    """Wi-Fi SSID/password entry with read/save buttons."""

    read_requested = pyqtSignal()
    save_requested = pyqtSignal()

    def __init__(self, parent=None):
        super().__init__(parent)
        self._build_ui()

    @property
    def ssid(self):
        return self.ssid_input.text()

    @ssid.setter
    def ssid(self, value):
        self.ssid_input.setText(value)

    @property
    def password(self):
        return self.pass_input.text()

    @password.setter
    def password(self, value):
        self.pass_input.setText(value)

    def set_status(self, text):
        self.status_label.setText(text)

    def _build_ui(self):
        layout = QVBoxLayout()
        layout.setSpacing(4)
        layout.setContentsMargins(4, 4, 4, 4)

        group = QGroupBox("Wi-Fi Configuration")
        form = QGridLayout()
        form.setSpacing(4)
        form.setContentsMargins(6, 14, 6, 6)

        form.addWidget(QLabel("SSID:"), 0, 0)
        self.ssid_input = QLineEdit()
        self.ssid_input.setPlaceholderText("Enter Wi-Fi network name")
        form.addWidget(self.ssid_input, 0, 1)

        form.addWidget(QLabel("Password:"), 1, 0)
        self.pass_input = QLineEdit()
        self.pass_input.setEchoMode(QLineEdit.Password)
        self.pass_input.setPlaceholderText("Enter Wi-Fi password")
        form.addWidget(self.pass_input, 1, 1)

        form.setColumnStretch(0, 0)
        form.setColumnStretch(1, 1)
        group.setLayout(form)
        layout.addWidget(group)

        btn_row = QHBoxLayout()
        btn_row.setSpacing(6)

        self.status_label = QLabel("WiFi status: Ready")
        self.status_label.setStyleSheet(
            "font-weight: bold; font-size: 8pt; color: #2d3748;"
            "background: #edf2f7; border-radius: 4px; padding: 4px 8px;"
        )
        btn_row.addWidget(self.status_label, 1)

        read_btn = QPushButton("Read WiFi")
        read_btn.setObjectName("warningButton")
        read_btn.clicked.connect(self.read_requested)
        btn_row.addWidget(read_btn)

        save_btn = QPushButton("Save WiFi")
        save_btn.clicked.connect(self.save_requested)
        btn_row.addWidget(save_btn)

        layout.addLayout(btn_row)
        layout.addStretch()
        self.setLayout(layout)
