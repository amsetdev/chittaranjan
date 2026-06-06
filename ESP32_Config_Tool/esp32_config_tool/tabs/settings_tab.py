"""Settings tab - transmission parameters and config file save/load."""

from PyQt5.QtWidgets import (
    QWidget, QLabel, QPushButton, QVBoxLayout, QHBoxLayout,
    QGroupBox, QGridLayout, QSpinBox,
)
from PyQt5.QtCore import pyqtSignal


class SettingsTab(QWidget):
    """Transmission settings and config file management."""

    save_config_requested = pyqtSignal()
    load_config_requested = pyqtSignal()

    def __init__(self, parent=None):
        super().__init__(parent)
        self._build_ui()

    @property
    def max_retries(self):
        return self.retries_input.value()

    @property
    def ack_timeout(self):
        return self.timeout_input.value()

    @property
    def packet_delay(self):
        return self.delay_input.value()

    def _build_ui(self):
        layout = QVBoxLayout()
        layout.setSpacing(4)
        layout.setContentsMargins(4, 4, 4, 4)

        trans_group = QGroupBox("Transmission Settings")
        grid = QGridLayout()
        grid.setSpacing(4)
        grid.setContentsMargins(6, 14, 6, 6)

        grid.addWidget(QLabel("Max Retries:"), 0, 0)
        self.retries_input = QSpinBox()
        self.retries_input.setRange(1, 10)
        self.retries_input.setValue(3)
        self.retries_input.setToolTip("Maximum number of retries for failed packets")
        grid.addWidget(self.retries_input, 0, 1)

        grid.addWidget(QLabel("ACK Timeout (s):"), 0, 2)
        self.timeout_input = QSpinBox()
        self.timeout_input.setRange(1, 30)
        self.timeout_input.setValue(5)
        self.timeout_input.setToolTip("Seconds to wait for ACK before retrying")
        grid.addWidget(self.timeout_input, 0, 3)

        grid.addWidget(QLabel("Packet Delay (ms):"), 1, 0)
        self.delay_input = QSpinBox()
        self.delay_input.setRange(0, 1000)
        self.delay_input.setValue(100)
        self.delay_input.setToolTip("Delay between packets in milliseconds")
        grid.addWidget(self.delay_input, 1, 1)

        grid.setColumnStretch(1, 1)
        grid.setColumnStretch(3, 1)
        trans_group.setLayout(grid)
        layout.addWidget(trans_group)

        file_group = QGroupBox("Configuration Files")
        file_layout = QHBoxLayout()
        file_layout.setSpacing(6)
        file_layout.setContentsMargins(6, 14, 6, 6)

        save_btn = QPushButton("Save Config")
        save_btn.clicked.connect(self.save_config_requested)
        file_layout.addWidget(save_btn)

        load_btn = QPushButton("Load Config")
        load_btn.clicked.connect(self.load_config_requested)
        file_layout.addWidget(load_btn)

        file_layout.addStretch()
        file_group.setLayout(file_layout)
        layout.addWidget(file_group)

        layout.addStretch()
        self.setLayout(layout)
