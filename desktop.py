import sys
import json
import serial
import pandas as pd
from datetime import datetime
from serial.tools import list_ports
from PyQt5.QtWidgets import (
    QApplication, QWidget, QLabel, QLineEdit, QPushButton, QVBoxLayout,
    QFileDialog, QSpinBox, QGroupBox, QGridLayout, QTableWidget,
    QTableWidgetItem, QMessageBox, QHBoxLayout, QTabWidget, QComboBox,
    QTextEdit, QCheckBox
)
from PyQt5.QtCore import Qt, QThread, pyqtSignal, QMutex
from PyQt5.QtGui import QTextCursor


class SerialMonitorThread(QThread):
    """Thread for continuous serial monitoring with send capability"""
    data_received = pyqtSignal(str)
    error_occurred = pyqtSignal(str)
    send_complete = pyqtSignal(str)
    
    def __init__(self, port, baudrate):
        super().__init__()
        self.port = port
        self.baudrate = baudrate
        self.ser = None
        self.is_running = False
        self.mutex = QMutex()
        self.pending_send_data = None
        
    def run(self):
        """Main thread loop for reading serial data"""
        try:
            self.ser = serial.Serial(
                port=self.port, 
                baudrate=self.baudrate, 
                timeout=1
            )
            self.is_running = True
            self.data_received.emit(f"🔌 Connected to {self.port} at {self.baudrate} baud\n")
            
            while self.is_running:
                # Check if there's data to send
                self.mutex.lock()
                if self.pending_send_data is not None:
                    data_to_send = self.pending_send_data
                    self.pending_send_data = None
                    self.mutex.unlock()
                    
                    # Send the data
                    self.send_data_internal(data_to_send)
                else:
                    self.mutex.unlock()
                
                # Check for incoming data
                if self.ser and self.ser.in_waiting > 0:
                    try:
                        data = self.ser.readline().decode('utf-8', errors='ignore').strip()
                        if data:
                            timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                            self.data_received.emit(f"[{timestamp}] RX: {data}\n")
                    except Exception as e:
                        self.error_occurred.emit(f"Read error: {str(e)}\n")
                self.msleep(10)  # Small delay to prevent CPU overload
                
        except Exception as e:
            self.error_occurred.emit(f"Connection error: {str(e)}\n")
            
    def send_data_internal(self, data_dict):
        """Internal method to send data through the open serial connection"""
        try:
            # Prepare the data
            json_data = json.dumps(data_dict)
            full_data = json_data + "END"
            
            # Log the outgoing data
            timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
            self.data_received.emit(f"[{timestamp}] TX: {full_data}\n")
            
            # Send the data
            bytes_written = self.ser.write(full_data.encode("utf-8"))
            
            # Log the byte count
            timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
            self.data_received.emit(f"[{timestamp}] Sent {bytes_written} bytes\n")
            
            # Wait for response with timeout
            response = self.ser.readline().decode("utf-8").strip()
            
            # Log the response
            if response:
                timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                self.data_received.emit(f"[{timestamp}] RX: {response}\n")
            
            self.send_complete.emit(f"Sent {bytes_written} bytes | Response: {response}")
            
        except Exception as e:
            error_msg = f"Send error: {e}"
            self.error_occurred.emit(error_msg)
            self.send_complete.emit(error_msg)
    
    def send_json_data(self, data_dict):
        """Queue data to be sent through the serial connection"""
        self.mutex.lock()
        self.pending_send_data = data_dict
        self.mutex.unlock()
    
    def send_manual_command(self, command):
        """Send manual command through the serial connection"""
        try:
            if self.ser and self.ser.is_open:
                # Add newline if not present
                if not command.endswith('\n'):
                    command += '\n'
                    
                # Log the outgoing command
                timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                self.data_received.emit(f"[{timestamp}] TX: {command.strip()}\n")
                
                # Send the command
                self.ser.write(command.encode('utf-8'))
                return True
        except Exception as e:
            self.error_occurred.emit(f"Manual send error: {str(e)}\n")
            return False
        return False
    
    def read_config(self):
        """Send read configuration command"""
        try:
            if self.ser and self.ser.is_open:
                timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                self.data_received.emit(f"[{timestamp}] TX: READ_CONFIG\n")
                self.ser.write("READ_CONFIG".encode("utf-8"))
                return True
        except Exception as e:
            self.error_occurred.emit(f"Read config error: {str(e)}\n")
            return False
        return False
    
    def read_wifi_config(self):
        """Send read WiFi configuration command"""
        try:
            if self.ser and self.ser.is_open:
                timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                self.data_received.emit(f"[{timestamp}] TX: READ_WIFI_CONFIG\n")
                self.ser.write("READ_WIFI_CONFIG".encode("utf-8"))
                return True
        except Exception as e:
            self.error_occurred.emit(f"Read WiFi config error: {str(e)}\n")
            return False
        return False
    
    def stop(self):
        """Stop the serial monitoring thread"""
        self.is_running = False
        if self.ser and self.ser.is_open:
            self.ser.close()
        self.wait(1000)  # Wait for thread to finish


class MainWindow(QWidget):
    json_data = []

    def __init__(self):
        super().__init__()
        self.setWindowTitle("⚡ ESP32 Configuration Tool with Serial Monitor")
        self.setGeometry(100, 50, 1000, 900)

        # Serial monitor thread
        self.serial_thread = None
        
        # Apply modern stylesheet
        self.setStyleSheet("""
            QWidget {
                background-color: #f4f6f9;
                font-family: Segoe UI, Arial;
                font-size: 10pt;
            }
            QGroupBox {
                font-weight: bold;
                font-size: 11pt;
                border: 2px solid #0078d7;
                border-radius: 8px;
                margin-top: 10px;
                padding: 10px;
                background: #ffffff;
            }
            QLabel {
                font-weight: 500;
            }
            QLineEdit, QSpinBox, QComboBox {
                border: 1px solid #ccc;
                border-radius: 6px;
                padding: 6px;
                background: #fafafa;
            }
            QPushButton {
                background-color: #0078d7;
                color: white;
                border-radius: 8px;
                padding: 8px 16px;
                font-weight: bold;
            }
            QPushButton:hover {
                background-color: #005a9e;
            }
            QPushButton:disabled {
                background-color: #cccccc;
                color: #666666;
            }
            QPushButton#connectButton {
                background-color: #28a745;
            }
            QPushButton#connectButton:hover {
                background-color: #218838;
            }
            QPushButton#disconnectButton {
                background-color: #dc3545;
            }
            QPushButton#disconnectButton:hover {
                background-color: #c82333;
            }
            QPushButton#readButton {
                background-color: #17a2b8;
            }
            QPushButton#readButton:hover {
                background-color: #138496;
            }
            QTabWidget::pane {
                border: 2px solid #0078d7;
                border-radius: 8px;
                padding: 4px;
                background: #ffffff;
            }
            QTabBar::tab {
                background: #e7f0fa;
                border: 1px solid #0078d7;
                padding: 8px 16px;
                margin: 2px;
                border-radius: 6px;
                font-weight: bold;
            }
            QTabBar::tab:selected {
                background: #0078d7;
                color: white;
            }
            QTableWidget {
                border: 1px solid #0078d7;
                border-radius: 6px;
                gridline-color: #0078d7;
                background: #ffffff;
            }
            QTextEdit {
                border: 1px solid #0078d7;
                border-radius: 6px;
                background-color: #1e1e1e;
                color: #ffffff;
                font-family: 'Courier New', monospace;
                font-size: 10pt;
            }
            QCheckBox {
                spacing: 5px;
            }
            QCheckBox::indicator {
                width: 15px;
                height: 15px;
            }
        """)

        layout = QVBoxLayout()
        self.tabs = QTabWidget()

        # Add pages
        self.main_tab = QWidget()
        self.wifi_tab = QWidget()
        self.serial_tab = QWidget()

        self.init_main_tab()
        self.init_wifi_tab()
        self.init_serial_tab()

        self.tabs.addTab(self.main_tab, "Main Config")
        self.tabs.addTab(self.wifi_tab, "Wi-Fi Settings")
        self.tabs.addTab(self.serial_tab, "Serial Monitor")

        layout.addWidget(self.tabs)
        self.setLayout(layout)

    def init_main_tab(self):
        """Main configuration tab."""
        main_layout = QVBoxLayout()

        # ==== Connection Settings ====
        conn_group = QGroupBox("Connection Settings")
        conn_layout = QGridLayout()

        conn_layout.addWidget(QLabel("COM Port:"), 0, 0)
        self.com_port_dropdown = QComboBox()
        self.refresh_ports()
        conn_layout.addWidget(self.com_port_dropdown, 0, 1)

        refresh_btn = QPushButton("Refresh")
        refresh_btn.clicked.connect(self.refresh_ports)
        conn_layout.addWidget(refresh_btn, 0, 2)

        conn_layout.addWidget(QLabel("Baud Rate:"), 1, 0)
        self.baudrate_combo = QComboBox()
        self.baudrate_combo.addItems(["9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"])
        self.baudrate_combo.setCurrentText("115200")
        conn_layout.addWidget(self.baudrate_combo, 1, 1)

        conn_layout.addWidget(QLabel("Slave ID:"), 2, 0)
        self.slave_id_input = QSpinBox()
        self.slave_id_input.setRange(1, 255)
        conn_layout.addWidget(self.slave_id_input, 2, 1)

        conn_group.setLayout(conn_layout)

        # ==== Coils ====
        coils_group = QGroupBox("Coils")
        coils_layout = QGridLayout()
        coils_layout.addWidget(QLabel("Number of Coils:"), 0, 0)
        self.num_coils_input = QLineEdit()
        coils_layout.addWidget(self.num_coils_input, 0, 1)
        coils_group.setLayout(coils_layout)

        # ==== Alerts ====
        alerts_group = QGroupBox("Alerts")
        alerts_layout = QGridLayout()
        alerts_layout.addWidget(QLabel("Number of Alerts:"), 0, 0)
        self.num_alerts_input = QLineEdit()
        alerts_layout.addWidget(self.num_alerts_input, 0, 1)
        alerts_group.setLayout(alerts_layout)

        # ==== Holding Registers ====
        holding_group = QGroupBox("Holding Registers")
        holding_layout = QGridLayout()
        holding_layout.addWidget(QLabel("Integers:"), 0, 0)
        self.num_holding_ints = QLineEdit()
        holding_layout.addWidget(self.num_holding_ints, 0, 1)

        holding_layout.addWidget(QLabel("Floats:"), 1, 0)
        self.num_holding_floats = QLineEdit()
        holding_layout.addWidget(self.num_holding_floats, 1, 1)

        holding_layout.addWidget(QLabel("Double Integers:"), 2, 0)
        self.num_holding_double_ints = QLineEdit()
        holding_layout.addWidget(self.num_holding_double_ints, 2, 1)
        holding_group.setLayout(holding_layout)

        # ==== Input Registers ====
        input_group = QGroupBox("Input Registers")
        input_layout = QGridLayout()
        input_layout.addWidget(QLabel("Integers:"), 0, 0)
        self.num_input_ints = QLineEdit()
        input_layout.addWidget(self.num_input_ints, 0, 1)

        input_layout.addWidget(QLabel("Floats:"), 1, 0)
        self.num_input_floats = QLineEdit()
        input_layout.addWidget(self.num_input_floats, 1, 1)

        input_layout.addWidget(QLabel("Double Integers:"), 2, 0)
        self.num_input_double_ints = QLineEdit()
        input_layout.addWidget(self.num_input_double_ints, 2, 1)
        input_group.setLayout(input_layout)

        # ==== File Upload ====
        file_group = QGroupBox("Data File")
        file_layout = QVBoxLayout()
        self.upload_button = QPushButton("Upload Excel File")
        self.upload_button.clicked.connect(self.upload_file)
        self.file_name_label = QLabel("No file selected")
        file_layout.addWidget(self.upload_button)
        file_layout.addWidget(self.file_name_label)

        self.table = QTableWidget()
        self.table.setColumnCount(4)
        self.table.setHorizontalHeaderLabels(
            ["Label", "Register Type", "Address", "Unit"]
        )
        file_layout.addWidget(self.table)
        file_group.setLayout(file_layout)

        # ==== Buttons ====
        button_layout = QHBoxLayout()
        self.send_button = QPushButton("Send to ESP32")
        self.send_button.clicked.connect(self.send_data)

        self.read_button = QPushButton("Read from ESP32")
        self.read_button.setObjectName("readButton")
        self.read_button.clicked.connect(self.read_config)

        button_layout.addStretch()
        button_layout.addWidget(self.read_button)
        button_layout.addWidget(self.send_button)

        # ==== Response Label ====
        self.response_label = QLabel("Response: Waiting...")
        self.response_label.setAlignment(Qt.AlignCenter)
        self.response_label.setStyleSheet("font-weight: bold; color: #0078d7;")

        # Add groups
        main_layout.addWidget(conn_group)
        main_layout.addWidget(coils_group)
        main_layout.addWidget(alerts_group)
        main_layout.addWidget(holding_group)
        main_layout.addWidget(input_group)
        main_layout.addWidget(file_group)
        main_layout.addLayout(button_layout)
        main_layout.addWidget(self.response_label)

        self.main_tab.setLayout(main_layout)

    def init_wifi_tab(self):
        """Wi-Fi settings tab."""
        wifi_layout = QVBoxLayout()

        wifi_group = QGroupBox("Wi-Fi Settings")
        form_layout = QGridLayout()

        form_layout.addWidget(QLabel("SSID:"), 0, 0)
        self.wifi_ssid_input = QLineEdit()
        form_layout.addWidget(self.wifi_ssid_input, 0, 1)

        form_layout.addWidget(QLabel("Password:"), 1, 0)
        self.wifi_pass_input = QLineEdit()
        self.wifi_pass_input.setEchoMode(QLineEdit.Password)
        form_layout.addWidget(self.wifi_pass_input, 1, 1)

        wifi_group.setLayout(form_layout)
        wifi_layout.addWidget(wifi_group)

        # Add WiFi read button
        wifi_button_layout = QHBoxLayout()
        self.read_wifi_button = QPushButton("Read WiFi Config")
        self.read_wifi_button.setObjectName("readButton")
        self.read_wifi_button.clicked.connect(self.read_wifi_config)
        
        wifi_button_layout.addStretch()
        wifi_button_layout.addWidget(self.read_wifi_button)
        wifi_layout.addLayout(wifi_button_layout)

        # WiFi response label
        self.wifi_response_label = QLabel("WiFi Response: Waiting...")
        self.wifi_response_label.setAlignment(Qt.AlignCenter)
        self.wifi_response_label.setStyleSheet("font-weight: bold; color: #0078d7;")
        wifi_layout.addWidget(self.wifi_response_label)

        self.wifi_tab.setLayout(wifi_layout)

    def init_serial_tab(self):
        """Serial monitor tab - shows all serial data in real-time."""
        serial_layout = QVBoxLayout()

        # Connection controls
        conn_group = QGroupBox("Serial Connection")
        conn_layout = QGridLayout()

        conn_layout.addWidget(QLabel("COM Port:"), 0, 0)
        self.serial_com_port = QComboBox()
        self.refresh_serial_ports()
        conn_layout.addWidget(self.serial_com_port, 0, 1)

        conn_layout.addWidget(QLabel("Baud Rate:"), 0, 2)
        self.serial_baudrate = QComboBox()
        self.serial_baudrate.addItems(["9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"])
        self.serial_baudrate.setCurrentText("115200")
        conn_layout.addWidget(self.serial_baudrate, 0, 3)

        self.connect_button = QPushButton("Connect")
        self.connect_button.setObjectName("connectButton")
        self.connect_button.clicked.connect(self.connect_serial)
        conn_layout.addWidget(self.connect_button, 0, 4)

        self.disconnect_button = QPushButton("Disconnect")
        self.disconnect_button.setObjectName("disconnectButton")
        self.disconnect_button.clicked.connect(self.disconnect_serial)
        self.disconnect_button.setEnabled(False)
        conn_layout.addWidget(self.disconnect_button, 0, 5)

        refresh_serial_btn = QPushButton("Refresh Ports")
        refresh_serial_btn.clicked.connect(self.refresh_serial_ports)
        conn_layout.addWidget(refresh_serial_btn, 0, 6)

        conn_group.setLayout(conn_layout)
        serial_layout.addWidget(conn_group)

        # Serial monitor controls
        controls_group = QGroupBox("Serial Monitor Controls")
        controls_layout = QHBoxLayout()

        self.clear_button = QPushButton("Clear Monitor")
        self.clear_button.clicked.connect(self.clear_serial_monitor)
        controls_layout.addWidget(self.clear_button)

        self.autoscroll_check = QCheckBox("Auto-scroll")
        self.autoscroll_check.setChecked(True)
        controls_layout.addWidget(self.autoscroll_check)

        self.timestamp_check = QCheckBox("Show Timestamps")
        self.timestamp_check.setChecked(True)
        controls_layout.addWidget(self.timestamp_check)

        controls_layout.addStretch()

        # Manual send controls
        controls_layout.addWidget(QLabel("Manual Send:"))
        self.manual_send_input = QLineEdit()
        self.manual_send_input.setPlaceholderText("Enter command to send...")
        controls_layout.addWidget(self.manual_send_input)

        self.send_manual_button = QPushButton("Send")
        self.send_manual_button.clicked.connect(self.send_manual_command)
        controls_layout.addWidget(self.send_manual_button)

        controls_group.setLayout(controls_layout)
        serial_layout.addWidget(controls_group)

        # Serial monitor output
        monitor_group = QGroupBox("Live Serial Communication")
        monitor_layout = QVBoxLayout()

        self.serial_output = QTextEdit()
        self.serial_output.setReadOnly(True)
        self.serial_output.setPlaceholderText("Serial communications will appear here when connected...")
        
        monitor_layout.addWidget(self.serial_output)
        monitor_group.setLayout(monitor_layout)
        serial_layout.addWidget(monitor_group)

        # Status label
        self.serial_status_label = QLabel("🔴 Disconnected")
        self.serial_status_label.setStyleSheet("font-weight: bold; padding: 5px;")
        serial_layout.addWidget(self.serial_status_label)

        self.serial_tab.setLayout(serial_layout)

    def refresh_ports(self):
        """Refresh available COM ports and update dropdown."""
        self.com_port_dropdown.clear()
        ports = list_ports.comports()
        for port in ports:
            self.com_port_dropdown.addItem(port.device)
        if not ports:
            self.com_port_dropdown.addItem("No ports found")

    def refresh_serial_ports(self):
        """Refresh available COM ports for serial monitor."""
        self.serial_com_port.clear()
        ports = list_ports.comports()
        for port in ports:
            self.serial_com_port.addItem(port.device)
        if not ports:
            self.serial_com_port.addItem("No ports found")

    def connect_serial(self):
        """Connect to serial port for continuous monitoring."""
        port = self.serial_com_port.currentText()
        baudrate = int(self.serial_baudrate.currentText())
        
        if port == "No ports found":
            QMessageBox.warning(self, "Warning", "No COM port available!")
            return
            
        try:
            # Start serial monitoring thread
            self.serial_thread = SerialMonitorThread(port, baudrate)
            self.serial_thread.data_received.connect(self.log_to_serial_monitor)
            self.serial_thread.error_occurred.connect(self.log_to_serial_monitor)
            self.serial_thread.send_complete.connect(self.on_send_complete)
            self.serial_thread.start()
            
            # Update UI
            self.connect_button.setEnabled(False)
            self.disconnect_button.setEnabled(True)
            self.serial_status_label.setText("🟢 Connected to " + port)
            self.serial_status_label.setStyleSheet("color: green; font-weight: bold; padding: 5px;")
            
            self.log_to_serial_monitor(f"🚀 Serial monitoring started on {port} at {baudrate} baud\n")
            
        except Exception as e:
            self.log_to_serial_monitor(f"❌ Failed to connect: {str(e)}\n")

    def disconnect_serial(self):
        """Disconnect from serial port."""
        if self.serial_thread and self.serial_thread.is_running:
            self.serial_thread.stop()
            self.serial_thread = None
            
        # Update UI
        self.connect_button.setEnabled(True)
        self.disconnect_button.setEnabled(False)
        self.serial_status_label.setText("🔴 Disconnected")
        self.serial_status_label.setStyleSheet("color: red; font-weight: bold; padding: 5px;")
        
        self.log_to_serial_monitor("🛑 Serial monitoring stopped\n")

    def send_manual_command(self):
        """Send manual command via serial."""
        if not self.serial_thread or not self.serial_thread.is_running:
            QMessageBox.warning(self, "Warning", "Not connected to serial port!")
            return
            
        command = self.manual_send_input.text().strip()
        if not command:
            return
            
        self.serial_thread.send_manual_command(command)
        self.manual_send_input.clear()

    def on_send_complete(self, result):
        """Handle completion of JSON data send operation"""
        self.response_label.setText(result)

    def upload_file(self):
        """Handle file upload and extract JSON data."""
        options = QFileDialog.Options()
        file_path, _ = QFileDialog.getOpenFileName(
            self,
            "Select Excel File",
            "",
            "Excel Files (*.xlsx *.xls);;All Files (*)",
            options=options,
        )
        if file_path:
            self.file_name_label.setText(f"Selected: {file_path}")
            try:
                df = pd.read_excel(file_path)
                df.columns = df.columns.str.strip()
                self.json_data = df.to_dict(orient="records")

                # Show in table
                self.table.setRowCount(len(df))
                for row_idx, row in df.iterrows():
                    for col_idx, value in enumerate(row):
                        self.table.setItem(
                            row_idx, col_idx, QTableWidgetItem(str(value))
                        )

                # Log to serial monitor
                self.log_to_serial_monitor(f"📁 Excel file loaded: {file_path}\n")
                self.log_to_serial_monitor(f"📊 Records loaded: {len(self.json_data)}\n")

            except Exception as e:
                QMessageBox.critical(self, "Error", f"Failed to read Excel: {e}")
        else:
            self.file_name_label.setText("No file selected")

    def send_data(self):
        """Handle the send button click - send JSON data through existing serial connection."""
        try:
            slave_id = int(self.slave_id_input.text())
            
            # Use the same port and baudrate as serial monitor if connected
            if self.serial_thread and self.serial_thread.is_running:
                # We're already connected via serial monitor, use that connection
                coils = int(self.num_coils_input.text()) if self.num_coils_input.text() else 0
                alerts = int(self.num_alerts_input.text()) if self.num_alerts_input.text() else 0
                holdings = {
                    "ints": int(self.num_holding_ints.text()) if self.num_holding_ints.text() else 0,
                    "floats": int(self.num_holding_floats.text()) if self.num_holding_floats.text() else 0,
                    "double_ints": int(self.num_holding_double_ints.text()) if self.num_holding_double_ints.text() else 0,
                }

                inputs = {
                    "ints": int(self.num_input_ints.text()) if self.num_input_ints.text() else 0,
                    "floats": int(self.num_input_floats.text()) if self.num_input_floats.text() else 0,
                    "double_ints": int(self.num_input_double_ints.text()) if self.num_input_double_ints.text() else 0,
                }

                jsonData = self.json_data if self.json_data else []

                wifi_config = {
                    "ssid": self.wifi_ssid_input.text(),
                    "password": self.wifi_pass_input.text(),
                }

                data = {
                    "slave_id": slave_id,
                    "coils": coils,
                    "alerts": alerts,
                    "holdings": holdings,
                    "inputs": inputs,
                    "wifi": wifi_config,
                    "data": jsonData,
                }

                # Save to file
                with open("config.json", "w") as json_file:
                    json.dump(data, json_file, indent=4)

                # Log configuration summary
                self.log_to_serial_monitor("⚡ Sending configuration to ESP32...\n")
                self.log_to_serial_monitor(f"📋 Configuration Summary:\n")
                self.log_to_serial_monitor(f"   Slave ID: {slave_id}\n")
                self.log_to_serial_monitor(f"   Coils: {coils}\n")
                self.log_to_serial_monitor(f"   Alerts: {alerts}\n")
                self.log_to_serial_monitor(f"   Holding Registers: {holdings}\n")
                self.log_to_serial_monitor(f"   Input Registers: {inputs}\n")
                self.log_to_serial_monitor(f"   Data Records: {len(jsonData)}\n")
                self.log_to_serial_monitor(f"   WiFi SSID: {wifi_config['ssid']}\n")

                # Send data through the existing serial connection
                self.serial_thread.send_json_data(data)
                self.response_label.setText("Sending data...")
                
            else:
                # Fallback to original method if not connected via serial monitor
                com_port = self.com_port_dropdown.currentText()
                baudrate = int(self.baudrate_combo.currentText())
                
                if com_port == "No ports found":
                    QMessageBox.warning(self, "Warning", "No COM port available!")
                    return

                coils = int(self.num_coils_input.text()) if self.num_coils_input.text() else 0
                alerts = int(self.num_alerts_input.text()) if self.num_alerts_input.text() else 0

                holdings = {
                    "ints": int(self.num_holding_ints.text()) if self.num_holding_ints.text() else 0,
                    "floats": int(self.num_holding_floats.text()) if self.num_holding_floats.text() else 0,
                    "double_ints": int(self.num_holding_double_ints.text()) if self.num_holding_double_ints.text() else 0,
                }

                inputs = {
                    "ints": int(self.num_input_ints.text()) if self.num_input_ints.text() else 0,
                    "floats": int(self.num_input_floats.text()) if self.num_input_floats.text() else 0,
                    "double_ints": int(self.num_input_double_ints.text()) if self.num_input_double_ints.text() else 0,
                }

                jsonData = self.json_data if self.json_data else []

                wifi_config = {
                    "ssid": self.wifi_ssid_input.text(),
                    "password": self.wifi_pass_input.text(),
                }

                data = {
                    "slave_id": slave_id,
                    "coils": coils,
                    "alerts": alerts,
                    "holdings": holdings,
                    "inputs": inputs,
                    "wifi": wifi_config,
                    "data": jsonData,
                }

                # Save to file
                with open("config.json", "w") as json_file:
                    json.dump(data, json_file, indent=4)

                # Log configuration summary
                self.log_to_serial_monitor("⚡ Sending configuration to ESP32...\n")
                self.log_to_serial_monitor(f"📋 Configuration Summary:\n")
                self.log_to_serial_monitor(f"   Slave ID: {slave_id}\n")
                self.log_to_serial_monitor(f"   Coils: {coils}\n")
                self.log_to_serial_monitor(f"   Alerts: {alerts}\n")
                self.log_to_serial_monitor(f"   Holding Registers: {holdings}\n")
                self.log_to_serial_monitor(f"   Input Registers: {inputs}\n")
                self.log_to_serial_monitor(f"   Data Records: {len(jsonData)}\n")
                self.log_to_serial_monitor(f"   WiFi SSID: {wifi_config['ssid']}\n")

                # Send data using the original method
                import serial
                try:
                    ser = serial.Serial(port=com_port, baudrate=baudrate, timeout=1)
                    
                    json_data = json.dumps(data)
                    full_data = json_data + "END"
                    
                    timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                    self.log_to_serial_monitor(f"[{timestamp}] TX: {full_data}\n")
                    
                    bytes_written = ser.write(full_data.encode("utf-8"))
                    
                    timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                    self.log_to_serial_monitor(f"[{timestamp}] Sent {bytes_written} bytes\n")
                    
                    response = ser.readline().decode("utf-8").strip()
                    
                    if response:
                        timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                        self.log_to_serial_monitor(f"[{timestamp}] RX: {response}\n")
                    
                    ser.close()
                    self.response_label.setText(f"Sent {bytes_written} bytes | Response: {response}")
                    
                except Exception as e:
                    error_msg = f"Error: {e}"
                    self.log_to_serial_monitor(f"❌ {error_msg}\n")
                    self.response_label.setText(error_msg)

        except ValueError:
            QMessageBox.warning(self, "Error", "Please enter valid numbers!")

    def read_config(self):
        """Read configuration from ESP32."""
        try:
            if self.serial_thread and self.serial_thread.is_running:
                # Use existing serial connection
                self.log_to_serial_monitor("📡 Reading configuration from ESP32...\n")
                self.serial_thread.read_config()
                self.response_label.setText("Reading configuration...")
            else:
                # Use original method
                com_port = self.com_port_dropdown.currentText()
                baudrate = int(self.baudrate_combo.currentText())
                
                if com_port == "No ports found":
                    QMessageBox.warning(self, "Warning", "No COM port available!")
                    return
                
                self.log_to_serial_monitor("📡 Reading configuration from ESP32...\n")
                
                import serial
                ser = serial.Serial(port=com_port, baudrate=baudrate, timeout=1)
                
                timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                self.log_to_serial_monitor(f"[{timestamp}] TX: READ_CONFIG\n")
                
                ser.write("READ_CONFIG".encode("utf-8"))
                
                response = ser.readline().decode("utf-8").strip()
                
                if response:
                    timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                    self.log_to_serial_monitor(f"[{timestamp}] RX: {response}\n")
                
                ser.close()
                self.response_label.setText(f"Response: {response}")
            
        except Exception as e:
            self.response_label.setText(f" Error: {e}")

    def read_wifi_config(self):
        """Read WiFi configuration from ESP32."""
        try:
            if self.serial_thread and self.serial_thread.is_running:
                # Use existing serial connection
                self.log_to_serial_monitor("📡 Reading WiFi configuration from ESP32...\n")
                self.serial_thread.read_wifi_config()
                self.wifi_response_label.setText("Reading WiFi configuration...")
            else:
                # Use original method
                com_port = self.com_port_dropdown.currentText()
                baudrate = int(self.baudrate_combo.currentText())
                
                if com_port == "No ports found":
                    QMessageBox.warning(self, "Warning", "No COM port available!")
                    return
                    
                self.log_to_serial_monitor("📡 Reading WiFi configuration from ESP32...\n")
                
                import serial
                ser = serial.Serial(port=com_port, baudrate=baudrate, timeout=1)
                
                timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                self.log_to_serial_monitor(f"[{timestamp}] TX: READ_WIFI_CONFIG\n")
                
                ser.write("READ_WIFI_CONFIG".encode("utf-8"))
                
                response = ser.readline().decode("utf-8").strip()
                
                if response:
                    timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                    self.log_to_serial_monitor(f"[{timestamp}] RX: {response}\n")
                
                self.wifi_response_label.setText(f"📡 WiFi Response: {response}")
                
                # Try to parse the response as JSON and update the fields
                try:
                    wifi_config = json.loads(response)
                    if "ssid" in wifi_config:
                        self.wifi_ssid_input.setText(wifi_config["ssid"])
                    if "password" in wifi_config:
                        self.wifi_pass_input.setText(wifi_config["password"])
                except json.JSONDecodeError:
                    # If it's not JSON, just display the raw response
                    pass
                finally:
                    ser.close()
                
        except Exception as e:
            self.wifi_response_label.setText(f" Error: {e}")

    def log_to_serial_monitor(self, message):
        """Add a message to the serial monitor output."""
        self.serial_output.moveCursor(QTextCursor.End)
        self.serial_output.insertPlainText(message)
        
        if self.autoscroll_check.isChecked():
            self.serial_output.moveCursor(QTextCursor.End)
            self.serial_output.ensureCursorVisible()

    def clear_serial_monitor(self):
        """Clear the serial monitor output."""
        self.serial_output.clear()

    def closeEvent(self, event):
        """Handle application close - stop serial thread."""
        if self.serial_thread and self.serial_thread.is_running:
            self.serial_thread.stop()
        event.accept()


if __name__ == "__main__":
    app = QApplication(sys.argv)
    window = MainWindow()
    window.show()
    sys.exit(app.exec_())