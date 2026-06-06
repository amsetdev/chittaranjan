"""Main window - thin orchestrator that wires tabs, serial thread, and business logic."""

import json

from PyQt5.QtWidgets import (
    QWidget, QVBoxLayout, QTabWidget, QMessageBox, QFileDialog,
)

from .styles import STYLESHEET
from .serial_thread import SerialMonitorThread
from .packet_builder import create_data_packets
from .config_manager import collect_config, save_config, load_config
from .tabs import MainConfigTab, WifiTab, SerialMonitorTab, SettingsTab


class MainWindow(QWidget):
    """Top-level application window."""

    def __init__(self):
        super().__init__()
        self.setWindowTitle("ESP32 Configuration Tool v2.0")
        self.setGeometry(100, 50, 1050, 720)
        self.setStyleSheet(STYLESHEET)

        self.serial_thread = None

        # Create tabs
        self.main_tab = MainConfigTab()
        self.wifi_tab = WifiTab()
        self.serial_tab = SerialMonitorTab()
        self.settings_tab = SettingsTab()

        # Layout
        layout = QVBoxLayout()
        layout.setContentsMargins(4, 4, 4, 4)
        layout.setSpacing(2)

        tabs = QTabWidget()
        tabs.addTab(self.main_tab, "Main Config")
        tabs.addTab(self.wifi_tab, "Wi-Fi")
        tabs.addTab(self.serial_tab, "Serial Monitor")
        tabs.addTab(self.settings_tab, "Settings")
        layout.addWidget(tabs)
        self.setLayout(layout)

        self._connect_signals()

    # ------------------------------------------------------------------
    # Signal wiring
    # ------------------------------------------------------------------

    def _connect_signals(self):
        # Main tab
        self.main_tab.send_requested.connect(self._on_send_packets)
        self.main_tab.send_single_requested.connect(self._on_send_single)
        self.main_tab.stop_requested.connect(self._on_stop)
        self.main_tab.read_config_requested.connect(self._on_read_config)
        self.main_tab.file_loaded.connect(self._on_file_loaded)

        # Wi-Fi tab
        self.wifi_tab.read_requested.connect(self._on_read_wifi)
        self.wifi_tab.save_requested.connect(self._on_save_wifi)

        # Serial tab
        self.serial_tab.connect_requested.connect(self._on_connect)
        self.serial_tab.disconnect_requested.connect(self._on_disconnect)
        self.serial_tab.manual_command_sent.connect(self._on_manual_command)

        # Settings tab
        self.settings_tab.save_config_requested.connect(self._on_save_config)
        self.settings_tab.load_config_requested.connect(self._on_load_config)

    def _connect_thread_signals(self):
        t = self.serial_thread
        t.data_received.connect(self.serial_tab.log_message)
        t.error_occurred.connect(self.serial_tab.log_message)
        t.connection_status.connect(self.serial_tab.update_connection_status)
        t.progress_updated.connect(self.main_tab.update_progress)
        t.transmission_complete.connect(self._on_transmission_complete)
        t.transmission_error.connect(self._on_transmission_error)

    # ------------------------------------------------------------------
    # Serial connection
    # ------------------------------------------------------------------

    def _on_connect(self, port, baudrate):
        try:
            self.serial_thread = SerialMonitorThread()
            self.serial_thread.setup_connection(port, baudrate)
            self._connect_thread_signals()
            self.serial_thread.start()
        except Exception as e:
            self.serial_tab.log_message(f"Failed to connect: {e}\n")

    def _on_disconnect(self):
        if self.serial_thread:
            self.serial_thread.stop()
            self.serial_thread = None
        self.serial_tab.update_connection_status(False, "Disconnected")
        self.serial_tab.log_message("Serial connection closed\n")

    def _on_manual_command(self, command):
        if not self.serial_thread or not self.serial_thread.is_connected:
            QMessageBox.warning(self, "Warning", "Not connected to serial port!")
            return
        self.serial_thread.send_manual_command(command)

    # ------------------------------------------------------------------
    # Transmission
    # ------------------------------------------------------------------

    def _build_config(self):
        return collect_config(self.main_tab, self.wifi_tab, self.main_tab.json_data)

    def _on_send_packets(self):
        if not self._require_connection():
            return
        try:
            config = self._build_config()
            save_config(config, "config_packets.json")

            packets = create_data_packets(config, self.main_tab.packet_size)
            self.serial_thread.queue_packets(packets)

            self.main_tab.set_sending(True)
            self.main_tab.set_status(f"Starting transmission of {len(packets)} packets...")

            self.serial_tab.log_message("=" * 60 + "\n")
            self.serial_tab.log_message("STARTING PACKETIZED TRANSMISSION\n")
            self.serial_tab.log_message("=" * 60 + "\n")
            self.serial_tab.log_message(f"Total packets: {len(packets)}\n")
            self.serial_tab.log_message(f"Data records: {len(self.main_tab.json_data)}\n")
            self.serial_tab.log_message(f"Records per packet: {self.main_tab.packet_size}\n")
            self.serial_tab.log_message("=" * 60 + "\n")
        except Exception as e:
            QMessageBox.critical(self, "Error", f"Failed to send: {e}")

    def _on_send_single(self):
        if not self._require_connection():
            return
        try:
            config = self._build_config()
            save_config(config, "config_single.json")

            packet = {"packet_type": "config", "packet_number": 1, "total_packets": 1, **config}
            self.serial_thread.queue_packets([packet])

            self.main_tab.set_sending(True)
            self.main_tab.set_status("Sending single JSON...")
            self.serial_tab.log_message("Starting single JSON transmission...\n")
        except Exception as e:
            QMessageBox.critical(self, "Error", f"Failed to send: {e}")

    def _on_stop(self):
        if self.serial_thread:
            self.serial_thread.stop_transmission()
        self.main_tab.set_sending(False)
        self.main_tab.set_status("Transmission stopped")
        self.main_tab.progress_label.setText("Stopped")
        self.main_tab.progress_bar.setValue(0)

    def _on_transmission_complete(self):
        self.main_tab.set_sending(False)
        self.main_tab.set_status("Transmission complete!")
        self.main_tab.progress_label.setText("Complete")
        self.main_tab.progress_bar.setValue(100)

    def _on_transmission_error(self, error_msg):
        self.main_tab.set_sending(False)
        self.main_tab.set_status(f"Error: {error_msg}")
        self.main_tab.progress_label.setText("Error")

    # ------------------------------------------------------------------
    # Read config from device
    # ------------------------------------------------------------------

    def _on_read_config(self):
        if not self._require_connection():
            return
        self.serial_thread.read_config()
        self.main_tab.set_status("Reading configuration...")

    def _on_read_wifi(self):
        if not self._require_connection():
            return
        self.serial_thread.read_wifi_config()
        self.wifi_tab.set_status("Reading WiFi configuration...")

    def _on_save_wifi(self):
        if not self.wifi_tab.ssid:
            QMessageBox.warning(self, "Warning", "Please enter SSID!")
            return
        self.wifi_tab.set_status(f"WiFi configured: {self.wifi_tab.ssid}")
        self.serial_tab.log_message(f"WiFi configured: SSID='{self.wifi_tab.ssid}'\n")

    # ------------------------------------------------------------------
    # File upload callback
    # ------------------------------------------------------------------

    def _on_file_loaded(self, records):
        packet_size = self.main_tab.packet_size
        total_records = len(records)
        num_data_packets = (total_records + packet_size - 1) // packet_size
        total_packets = num_data_packets + 2

        self.serial_tab.log_message(f"File loaded: {total_records} records\n")
        self.serial_tab.log_message(
            f"Packets: {total_packets} (1 config, {num_data_packets} data, 1 end)\n"
        )

    # ------------------------------------------------------------------
    # Config save / load
    # ------------------------------------------------------------------

    def _on_save_config(self):
        file_path, _ = QFileDialog.getSaveFileName(
            self, "Save Configuration", "", "JSON Files (*.json);;All Files (*)"
        )
        if not file_path:
            return
        try:
            config = self._build_config()
            save_config(config, file_path)
            self.serial_tab.log_message(f"Configuration saved to: {file_path}\n")
        except Exception as e:
            QMessageBox.critical(self, "Error", f"Failed to save: {e}")

    def _on_load_config(self):
        file_path, _ = QFileDialog.getOpenFileName(
            self, "Load Configuration", "", "JSON Files (*.json);;All Files (*)"
        )
        if not file_path:
            return
        try:
            config = load_config(file_path)
            self.main_tab.load_config_values(config)

            wifi = config.get("wifi", {})
            self.wifi_tab.ssid = wifi.get("ssid", "")
            self.wifi_tab.password = wifi.get("password", "")

            self.serial_tab.log_message(f"Configuration loaded from: {file_path}\n")
        except Exception as e:
            QMessageBox.critical(self, "Error", f"Failed to load: {e}")

    # ------------------------------------------------------------------
    # Helpers
    # ------------------------------------------------------------------

    def _require_connection(self):
        if not self.serial_thread or not self.serial_thread.is_connected:
            QMessageBox.warning(self, "Warning", "Please connect to serial port first!")
            return False
        return True

    def closeEvent(self, event):
        if self.serial_thread and self.serial_thread.is_running:
            self.serial_thread.stop()
        event.accept()
