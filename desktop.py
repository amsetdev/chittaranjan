import sys
import json
import serial
import traceback
import pandas as pd
import time
from datetime import datetime
from serial.tools import list_ports
from PyQt5.QtWidgets import (
    QApplication, QWidget, QLabel, QLineEdit, QPushButton, QVBoxLayout,
    QFileDialog, QSpinBox, QGroupBox, QGridLayout, QTableWidget,
    QTableWidgetItem, QMessageBox, QHBoxLayout, QTabWidget, QComboBox,
    QTextEdit, QCheckBox, QProgressBar
)
from PyQt5.QtCore import Qt, QThread, pyqtSignal, QMutex, QTimer
from PyQt5.QtGui import QTextCursor, QFont


class SerialMonitorThread(QThread):
    """Thread for continuous serial monitoring with send capability"""
    data_received = pyqtSignal(str)
    error_occurred = pyqtSignal(str)
    connection_status = pyqtSignal(bool, str)
    progress_updated = pyqtSignal(int, int, str)  # current, total, status
    transmission_complete = pyqtSignal()
    transmission_error = pyqtSignal(str)
    
    def __init__(self):
        super().__init__()
        self.ser = None
        self.is_running = False
        self.is_connected = False
        self.mutex = QMutex()
        self.packet_queue = []
        self.current_packet_index = 0
        self.total_packets = 0
        self.waiting_for_ack = False
        self.ack_timeout_timer = None
        self.retry_count = 0
        self.max_retries = 3
        self.current_packet = None
        self.port = ""
        self.baudrate = 115200
        self.packet_buffer = b""
        self.last_received_time = 0
        
    def setup_connection(self, port, baudrate):
        """Setup serial connection parameters"""
        self.port = port
        self.baudrate = baudrate
        
    def run(self):
        """Main thread loop for reading serial data"""
        try:
            self.ser = serial.Serial(
                port=self.port, 
                baudrate=self.baudrate, 
                timeout=0.1,  # Shorter timeout for responsive UI
                write_timeout=1
            )
            self.is_running = True
            self.is_connected = True
            self.connection_status.emit(True, f"Connected to {self.port}")
            self.data_received.emit(f"🔌 Connected to {self.port} at {self.baudrate} baud\n")
            
            # Wait for ESP32 READY message
            self.data_received.emit("⏳ Waiting for ESP32 to be ready...\n")
            ready_received = False
            start_time = time.time()
            
            while not ready_received and time.time() - start_time < 10:
                if self.ser.in_waiting > 0:
                    data = self.ser.readline().decode('utf-8', errors='ignore').strip()
                    if data:
                        self.log_rx_data(data)
                        if "ACK:READY" in data or "READY" in data:
                            ready_received = True
                            self.data_received.emit("✅ ESP32 is ready for packet transmission\n")
                            break
                self.msleep(50)  # Shorter sleep for more responsive reading
                if not self.is_running:
                    return
            
            if not ready_received:
                self.data_received.emit("⚠️  ESP32 ready message not received, continuing anyway...\n")
            
            # Main serial monitoring loop
            while self.is_running:
                self.process_serial_data()
                self.process_packet_queue()
                self.msleep(10)  # Small delay to prevent CPU overload
                
        except Exception as e:
            error_msg = f"❌ Connection error: {str(e)}\n"
            self.error_occurred.emit(error_msg)
            self.connection_status.emit(False, f"Connection error: {str(e)}")
        finally:
            self.disconnect()
            
    def process_serial_data(self):
        """Process incoming serial data"""
        try:
            while self.ser and self.ser.in_waiting > 0:
                # Read byte by byte to avoid blocking
                byte = self.ser.read(1)
                if byte:
                    self.packet_buffer += byte
                    
                    # Check for newline
                    if byte == b'\n' or byte == b'\r':
                        if self.packet_buffer:
                            try:
                                data = self.packet_buffer.decode('utf-8', errors='ignore').strip()
                                if data:
                                    self.log_rx_data(data)
                                    self.process_ack(data)
                            except:
                                pass
                            finally:
                                self.packet_buffer = b""
                                
        except Exception as e:
            self.error_occurred.emit(f"Read error: {str(e)}\n")
            
    def process_ack(self, data):
        """Process ACK responses from ESP32"""
        if not data.startswith("ACK:"):
            return
            
        ack_status = data[4:]  # Remove "ACK:" prefix
        self.last_received_time = time.time()
        
        if self.waiting_for_ack:
            self.waiting_for_ack = False
            self.retry_count = 0  # Reset retry count on successful ACK
            
            if ack_status == "CONFIG_OK":
                self.data_received.emit(f"✅ Config packet acknowledged\n")
                self.progress_updated.emit(self.current_packet_index, self.total_packets, f"Config packet {self.current_packet_index}/{self.total_packets} ACK received")
                
            elif ack_status == "DATA_OK":
                self.data_received.emit(f"✅ Data packet acknowledged\n")
                self.progress_updated.emit(self.current_packet_index, self.total_packets, f"Data packet {self.current_packet_index}/{self.total_packets} ACK received")
                
            elif ack_status == "END_OK":
                self.data_received.emit(f"🎉 End packet acknowledged - Transmission complete!\n")
                self.progress_updated.emit(self.total_packets, self.total_packets, "Transmission complete!")
                self.transmission_complete.emit()
                
            elif "ERROR" in ack_status:
                self.data_received.emit(f"⚠️  Error ACK: {ack_status}\n")
                self.handle_packet_error(ack_status)
                
            else:
                self.data_received.emit(f"📨 ACK: {ack_status}\n")
                
    def process_packet_queue(self):
        """Process packet queue and send next packet if ready"""
        if not self.waiting_for_ack and self.packet_queue:
            self.send_next_packet()
        elif self.waiting_for_ack:
            # Check for timeout
            if time.time() - self.last_received_time > 5.0:  # 5 second timeout
                self.data_received.emit(f"⏰ Timeout waiting for ACK for packet {self.current_packet_index}\n")
                self.handle_timeout()
                
    def send_next_packet(self):
        """Send the next packet in the queue"""
        if not self.packet_queue:
            return
            
        self.mutex.lock()
        packet = self.packet_queue[0]  # Peek at first packet
        self.mutex.unlock()
        
        if self.send_packet_internal(packet):
            self.mutex.lock()
            self.packet_queue.pop(0)  # Remove only after successful send
            self.current_packet = packet
            self.current_packet_index += 1
            self.mutex.unlock()
            
            self.progress_updated.emit(self.current_packet_index, self.total_packets, 
                                      f"Sending packet {self.current_packet_index}/{self.total_packets}")
            self.waiting_for_ack = True
            self.last_received_time = time.time()
            
            # Log packet info
            packet_type = packet.get("packet_type", "unknown")
            if packet_type == "config":
                self.data_received.emit(f"📤 Sending config packet...\n")
            elif packet_type == "data":
                chunk_idx = packet.get("chunk_index", 0) + 1
                total_chunks = packet.get("total_chunks", 0)
                record_count = packet.get("record_count", 0)
                self.data_received.emit(f"📤 Sending data packet {chunk_idx}/{total_chunks} ({record_count} records)...\n")
            elif packet_type == "end":
                self.data_received.emit(f"📤 Sending end packet...\n")
    
    def send_packet_internal(self, packet_dict):
        """Internal method to send a single packet"""
        try:
            # Prepare the data
            json_data = json.dumps(packet_dict)
            
            # Wrap with <PACKET> delimiters
            packet_delimiter = "<PACKET>"
            full_data = packet_delimiter + json_data + packet_delimiter
            
            # Log the outgoing data
            timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
            packet_num = packet_dict.get("packet_number", 0)
            total_packets = packet_dict.get("total_packets", 0)
            packet_type = packet_dict.get("packet_type", "unknown")
            
            self.data_received.emit(
                f"[{timestamp}] 📤 TX Packet {packet_num}/{total_packets} ({packet_type}): {len(json_data)} bytes\n"
            )
            
            # Send the data
            bytes_written = self.ser.write(full_data.encode("utf-8"))
            self.ser.flush()  # Ensure data is sent immediately
            
            self.data_received.emit(f"📤 Sent {bytes_written} bytes, waiting for ACK...\n")
            
            return True
            
        except Exception as e:
            error_msg = f"❌ Send error for packet {packet_dict.get('packet_number', 'unknown')}: {e}"
            self.error_occurred.emit(error_msg + "\n")
            return False
    
    def handle_timeout(self):
        """Handle packet timeout"""
        self.retry_count += 1
        
        if self.retry_count <= self.max_retries:
            self.data_received.emit(f"🔄 Retrying packet {self.current_packet_index} (attempt {self.retry_count}/{self.max_retries})\n")
            
            # Re-insert the current packet at the front of the queue
            if self.current_packet:
                self.mutex.lock()
                self.packet_queue.insert(0, self.current_packet)
                self.current_packet_index -= 1  # Decrement since we're retrying
                self.mutex.unlock()
            
            self.waiting_for_ack = False
        else:
            error_msg = f"❌ Max retries ({self.max_retries}) exceeded for packet {self.current_packet_index}"
            self.error_occurred.emit(error_msg + "\n")
            self.transmission_error.emit(error_msg)
            self.stop_transmission()
    
    def handle_packet_error(self, error_status):
        """Handle packet error from ESP32"""
        self.retry_count += 1
        
        if self.retry_count <= self.max_retries:
            self.data_received.emit(f"🔄 Retrying packet {self.current_packet_index} after error (attempt {self.retry_count}/{self.max_retries})\n")
            
            # Re-insert the current packet at the front of the queue
            if self.current_packet:
                self.mutex.lock()
                self.packet_queue.insert(0, self.current_packet)
                self.current_packet_index -= 1
                self.mutex.unlock()
            
            self.waiting_for_ack = False
        else:
            error_msg = f"❌ Max retries exceeded after error: {error_status}"
            self.error_occurred.emit(error_msg + "\n")
            self.transmission_error.emit(error_msg)
            self.stop_transmission()
    
    def queue_packets(self, packets):
        """Queue multiple packets to be sent sequentially"""
        self.mutex.lock()
        self.packet_queue = packets.copy()  # Use copy to avoid reference issues
        self.total_packets = len(packets)
        self.current_packet_index = 0
        self.waiting_for_ack = False
        self.retry_count = 0
        self.current_packet = None
        self.mutex.unlock()
        
        # Emit initial progress
        self.progress_updated.emit(0, self.total_packets, "Ready to start transmission")
        self.data_received.emit(f"📦 {self.total_packets} packets queued for transmission\n")
    
    def create_data_packets(self, data_dict, max_records_per_packet=10):
        """Create JSON packets from the data"""
        packets = []
        
        # Extract all components
        slave_id = data_dict.get("slave_id", 0)
        coils = data_dict.get("coils", 0)
        alerts = data_dict.get("alerts", 0)  # Add alerts count
        holdings = data_dict.get("holdings", {})
        inputs = data_dict.get("inputs", {})
        wifi_config = data_dict.get("wifi", {})
        data_records = data_dict.get("data", [])
        
        total_records = len(data_records)
        num_data_packets = (total_records + max_records_per_packet - 1) // max_records_per_packet
        
        # 1. Configuration packet (always first)
        config_packet = {
            "packet_type": "config",
            "packet_number": 1,
            "total_packets": num_data_packets + 2,  # +2 for config and end
            "slave_id": slave_id,
            "coils": coils,
            "alerts": alerts,
            "holdings": holdings,
            "inputs": inputs,
            "wifi": wifi_config,
            "total_records": total_records,
            "total_packets": num_data_packets + 2,
            "num_data_packets": num_data_packets
        }
        packets.append(config_packet)
        
        # 2. Data packets (split records into chunks)
        for i in range(num_data_packets):
            start_idx = i * max_records_per_packet
            end_idx = min((i + 1) * max_records_per_packet, total_records)
            chunk = data_records[start_idx:end_idx]
            
            data_packet = {
                "packet_type": "data",
                "packet_number": i + 2,  # +2 because config is packet 1
                "total_packets": num_data_packets + 2,
                "chunk_index": i,
                "total_chunks": num_data_packets,
                "start_idx": start_idx,
                "end_idx": end_idx,
                "record_count": len(chunk),
                "data": chunk
            }
            packets.append(data_packet)
        
        # 3. End marker packet (always last)
        end_packet = {
            "packet_type": "end",
            "packet_number": num_data_packets + 2,
            "total_packets": num_data_packets + 2,
            "message": "TRANSMISSION_COMPLETE",
            "total_records_sent": total_records,
            "total_packets_sent": num_data_packets + 2
        }
        packets.append(end_packet)
        
        return packets
    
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
                self.ser.flush()
                return True
        except Exception as e:
            self.error_occurred.emit(f"Manual send error: {str(e)}\n")
            return False
        return False
    
    def read_config(self):
        """Send read configuration command"""
        return self.send_manual_command("READ_CONFIG")
    
    def read_wifi_config(self):
        """Send read WiFi configuration command"""
        return self.send_manual_command("READ_WIFI_CONFIG")
    
    def log_rx_data(self, data):
        """Log received data with timestamp"""
        timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
        self.data_received.emit(f"[{timestamp}] RX: {data}\n")
    
    def stop_transmission(self):
        """Stop current transmission"""
        self.mutex.lock()
        self.packet_queue = []
        self.waiting_for_ack = False
        self.current_packet = None
        self.mutex.unlock()
        self.data_received.emit("🛑 Transmission stopped\n")
    
    def disconnect(self):
        """Disconnect from serial port"""
        self.is_running = False
        self.is_connected = False
        if self.ser and self.ser.is_open:
            self.ser.close()
        self.connection_status.emit(False, "Disconnected")
    
    def stop(self):
        """Stop the thread"""
        self.is_running = False
        self.wait(1000)


class MainWindow(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("⚡ ESP32 Configuration Tool v2.0")
        self.setGeometry(100, 50, 1200, 900)
        
        # Serial monitor thread
        self.serial_thread = None
        
        # Apply modern stylesheet
        self.setStyleSheet("""
            QWidget {
                background-color: #f0f2f5;
                font-family: 'Segoe UI', 'Arial', sans-serif;
                font-size: 10pt;
            }
            QGroupBox {
                font-weight: bold;
                font-size: 10pt;
                border: 2px solid #2c3e50;
                border-radius: 8px;
                margin-top: 12px;
                padding: 12px;
                background: #ffffff;
            }
            QGroupBox::title {
                subcontrol-origin: margin;
                left: 10px;
                padding: 0 5px 0 5px;
                color: #2c3e50;
            }
            QLabel {
                font-weight: 500;
                color: #34495e;
            }
            QLineEdit, QSpinBox, QComboBox {
                border: 1px solid #bdc3c7;
                border-radius: 6px;
                padding: 6px;
                background: #ffffff;
                selection-background-color: #3498db;
            }
            QLineEdit:focus, QSpinBox:focus, QComboBox:focus {
                border: 2px solid #3498db;
            }
            QPushButton {
                background-color: #3498db;
                color: white;
                border-radius: 6px;
                padding: 8px 16px;
                font-weight: bold;
                border: none;
                min-width: 100px;
            }
            QPushButton:hover {
                background-color: #2980b9;
            }
            QPushButton:pressed {
                background-color: #21618c;
            }
            QPushButton:disabled {
                background-color: #bdc3c7;
                color: #7f8c8d;
            }
            QPushButton#connectButton {
                background-color: #27ae60;
            }
            QPushButton#connectButton:hover {
                background-color: #219653;
            }
            QPushButton#disconnectButton {
                background-color: #e74c3c;
            }
            QPushButton#disconnectButton:hover {
                background-color: #c0392b;
            }
            QPushButton#warningButton {
                background-color: #f39c12;
            }
            QPushButton#warningButton:hover {
                background-color: #d68910;
            }
            QTabWidget::pane {
                border: 2px solid #2c3e50;
                border-radius: 8px;
                padding: 4px;
                background: #ffffff;
            }
            QTabBar::tab {
                background: #ecf0f1;
                border: 1px solid #bdc3c7;
                padding: 8px 20px;
                margin: 2px;
                border-radius: 6px;
                font-weight: bold;
                color: #2c3e50;
            }
            QTabBar::tab:selected {
                background: #3498db;
                color: white;
            }
            QTabBar::tab:hover {
                background: #d6dbdf;
            }
            QTableWidget {
                border: 1px solid #bdc3c7;
                border-radius: 6px;
                gridline-color: #ecf0f1;
                background: #ffffff;
                alternate-background-color: #f8f9fa;
            }
            QTableWidget::item {
                padding: 4px;
            }
            QTableWidget::item:selected {
                background-color: #3498db;
                color: white;
            }
            QTextEdit {
                border: 1px solid #2c3e50;
                border-radius: 6px;
                background-color: #1a1a1a;
                color: #ffffff;
                font-family: 'Consolas', 'Monaco', 'Courier New', monospace;
                font-size: 10pt;
                selection-background-color: #3498db;
            }
            QCheckBox {
                spacing: 6px;
            }
            QCheckBox::indicator {
                width: 16px;
                height: 16px;
            }
            QCheckBox::indicator:checked {
                background-color: #3498db;
                border: 1px solid #2980b9;
            }
            QProgressBar {
                border: 1px solid #bdc3c7;
                border-radius: 6px;
                text-align: center;
                background-color: #ecf0f1;
                height: 20px;
            }
            QProgressBar::chunk {
                background-color: #27ae60;
                border-radius: 6px;
            }
            QScrollBar:vertical {
                border: none;
                background: #ecf0f1;
                width: 12px;
                margin: 0;
            }
            QScrollBar::handle:vertical {
                background: #95a5a6;
                border-radius: 6px;
                min-height: 20px;
            }
            QScrollBar::handle:vertical:hover {
                background: #7f8c8d;
            }
        """)
        
        layout = QVBoxLayout()
        self.tabs = QTabWidget()

        # Add pages
        self.main_tab = QWidget()
        self.wifi_tab = QWidget()
        self.serial_tab = QWidget()
        self.settings_tab = QWidget()

        self.init_main_tab()
        self.init_wifi_tab()
        self.init_serial_tab()
        self.init_settings_tab()

        self.tabs.addTab(self.main_tab, "📋 Main Config")
        self.tabs.addTab(self.wifi_tab, "📶 Wi-Fi Settings")
        self.tabs.addTab(self.serial_tab, "🔌 Serial Monitor")
        self.tabs.addTab(self.settings_tab, "⚙️ Settings")

        layout.addWidget(self.tabs)
        self.setLayout(layout)
        
        # Initialize variables
        self.json_data = []
        
    def init_main_tab(self):
        """Main configuration tab."""
        main_layout = QVBoxLayout()
        
        # Connection Settings
        conn_group = QGroupBox("Connection Settings")
        conn_layout = QGridLayout()
        
        conn_layout.addWidget(QLabel("COM Port:"), 0, 0)
        self.com_port_dropdown = QComboBox()
        self.refresh_ports()
        conn_layout.addWidget(self.com_port_dropdown, 0, 1, 1, 2)
        
        refresh_btn = QPushButton("🔄 Refresh")
        refresh_btn.clicked.connect(self.refresh_ports)
        conn_layout.addWidget(refresh_btn, 0, 3)
        
        conn_layout.addWidget(QLabel("Baud Rate:"), 1, 0)
        self.baudrate_combo = QComboBox()
        self.baudrate_combo.addItems(["9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"])
        self.baudrate_combo.setCurrentText("115200")
        conn_layout.addWidget(self.baudrate_combo, 1, 1, 1, 2)
        
        conn_layout.addWidget(QLabel("Slave ID:"), 2, 0)
        self.slave_id_input = QSpinBox()
        self.slave_id_input.setRange(1, 247)
        self.slave_id_input.setValue(1)
        conn_layout.addWidget(self.slave_id_input, 2, 1, 1, 2)
        
        # Packet size control
        conn_layout.addWidget(QLabel("Records per Packet:"), 3, 0)
        self.packet_size_input = QSpinBox()
        self.packet_size_input.setRange(1, 50)
        self.packet_size_input.setValue(10)
        self.packet_size_input.setToolTip("Number of data records per packet (1-50)")
        conn_layout.addWidget(self.packet_size_input, 3, 1, 1, 2)
        
        conn_group.setLayout(conn_layout)
        
        # Modbus Configuration
        modbus_group = QGroupBox("Modbus Configuration")
        modbus_layout = QGridLayout()
        
        # Coils
        modbus_layout.addWidget(QLabel("Coils:"), 0, 0)
        self.num_coils_input = QSpinBox()
        self.num_coils_input.setRange(0, 1000)
        self.num_coils_input.setValue(0)
        modbus_layout.addWidget(self.num_coils_input, 0, 1)
        
        # Alerts
        modbus_layout.addWidget(QLabel("Alerts:"), 0, 2)
        self.num_alerts_input = QSpinBox()
        self.num_alerts_input.setRange(0, 100)
        self.num_alerts_input.setValue(0)
        modbus_layout.addWidget(self.num_alerts_input, 0, 3)
        
        # Holding Registers
        modbus_layout.addWidget(QLabel("Holding Registers"), 1, 0, 1, 4)
        modbus_layout.addWidget(QLabel("Integers:"), 2, 0)
        self.num_holding_ints = QSpinBox()
        self.num_holding_ints.setRange(0, 1000)
        self.num_holding_ints.setValue(0)
        modbus_layout.addWidget(self.num_holding_ints, 2, 1)
        
        modbus_layout.addWidget(QLabel("Floats:"), 2, 2)
        self.num_holding_floats = QSpinBox()
        self.num_holding_floats.setRange(0, 100)
        self.num_holding_floats.setValue(0)
        modbus_layout.addWidget(self.num_holding_floats, 2, 3)
        
        modbus_layout.addWidget(QLabel("Double Ints:"), 3, 0)
        self.num_holding_double_ints = QSpinBox()
        self.num_holding_double_ints.setRange(0, 1000)
        self.num_holding_double_ints.setValue(0)
        modbus_layout.addWidget(self.num_holding_double_ints, 3, 1)
        
        # Input Registers
        modbus_layout.addWidget(QLabel("Input Registers"), 4, 0, 1, 4)
        modbus_layout.addWidget(QLabel("Integers:"), 5, 0)
        self.num_input_ints = QSpinBox()
        self.num_input_ints.setRange(0, 100)
        self.num_input_ints.setValue(0)
        modbus_layout.addWidget(self.num_input_ints, 5, 1)
        
        modbus_layout.addWidget(QLabel("Floats:"), 5, 2)
        self.num_input_floats = QSpinBox()
        self.num_input_floats.setRange(0, 100)
        self.num_input_floats.setValue(0)
        modbus_layout.addWidget(self.num_input_floats, 5, 3)
        
        modbus_layout.addWidget(QLabel("Double Ints:"), 6, 0)
        self.num_input_double_ints = QSpinBox()
        self.num_input_double_ints.setRange(0, 100)
        self.num_input_double_ints.setValue(0)
        modbus_layout.addWidget(self.num_input_double_ints, 6, 1)
        
        modbus_group.setLayout(modbus_layout)
        
        # File Upload
        file_group = QGroupBox("Data File Upload")
        file_layout = QVBoxLayout()
        
        upload_layout = QHBoxLayout()
        self.upload_button = QPushButton("📁 Upload Excel File")
        self.upload_button.clicked.connect(self.upload_file)
        upload_layout.addWidget(self.upload_button)
        
        self.file_name_label = QLabel("No file selected")
        self.file_name_label.setStyleSheet("color: #7f8c8d; font-style: italic;")
        upload_layout.addWidget(self.file_name_label)
        upload_layout.addStretch()
        
        file_layout.addLayout(upload_layout)
        
        # Data table
        self.table = QTableWidget()
        self.table.setColumnCount(4)
        self.table.setHorizontalHeaderLabels(["Label", "Register Type", "Address", "Unit"])
        self.table.horizontalHeader().setStretchLastSection(True)
        file_layout.addWidget(self.table)
        
        file_group.setLayout(file_layout)
        
        # Progress Section
        progress_group = QGroupBox("Transmission Progress")
        progress_layout = QVBoxLayout()
        
        # Progress bar
        self.progress_bar = QProgressBar()
        self.progress_bar.setRange(0, 100)
        self.progress_bar.setValue(0)
        self.progress_bar.setTextVisible(True)
        self.progress_bar.setFormat("Ready")
        progress_layout.addWidget(self.progress_bar)
        
        # Status label
        self.progress_label = QLabel("Ready to send data")
        self.progress_label.setAlignment(Qt.AlignCenter)
        self.progress_label.setStyleSheet("font-weight: bold; padding: 5px;")
        progress_layout.addWidget(self.progress_label)
        
        # Packet info label
        self.packet_info_label = QLabel("")
        self.packet_info_label.setAlignment(Qt.AlignCenter)
        self.packet_info_label.setStyleSheet("color: #7f8c8d;")
        progress_layout.addWidget(self.packet_info_label)
        
        progress_group.setLayout(progress_layout)
        
        # Action Buttons
        button_layout = QHBoxLayout()
        
        self.send_button = QPushButton("🚀 Send Packets")
        self.send_button.clicked.connect(self.send_json_packets)
        self.send_button.setToolTip("Send data as multiple packets with ACK verification")
        
        self.stop_button = QPushButton("🛑 Stop")
        self.stop_button.clicked.connect(self.stop_transmission)
        self.stop_button.setEnabled(False)
        
        self.read_button = QPushButton("📡 Read Config")
        self.read_button.setObjectName("warningButton")
        self.read_button.clicked.connect(self.read_config)
        
        self.single_json_button = QPushButton("📄 Send Single JSON")
        self.single_json_button.clicked.connect(self.send_single_json)
        self.single_json_button.setToolTip("Send all data as a single JSON (legacy mode)")
        
        button_layout.addStretch()
        button_layout.addWidget(self.stop_button)
        button_layout.addWidget(self.read_button)
        button_layout.addWidget(self.single_json_button)
        button_layout.addWidget(self.send_button)
        
        # Response Area
        response_group = QGroupBox("Status")
        response_layout = QVBoxLayout()
        self.response_label = QLabel("Ready")
        self.response_label.setAlignment(Qt.AlignCenter)
        self.response_label.setStyleSheet("""
            QLabel {
                font-weight: bold;
                padding: 10px;
                border-radius: 6px;
                background-color: #ecf0f1;
            }
        """)
        response_layout.addWidget(self.response_label)
        response_group.setLayout(response_layout)
        
        # Add all groups to main layout
        main_layout.addWidget(conn_group)
        main_layout.addWidget(modbus_group)
        main_layout.addWidget(file_group)
        main_layout.addWidget(progress_group)
        main_layout.addLayout(button_layout)
        main_layout.addWidget(response_group)
        
        self.main_tab.setLayout(main_layout)
        
    def init_wifi_tab(self):
        """Wi-Fi settings tab."""
        wifi_layout = QVBoxLayout()
        
        wifi_group = QGroupBox("Wi-Fi Configuration")
        form_layout = QGridLayout()
        
        form_layout.addWidget(QLabel("SSID:"), 0, 0)
        self.wifi_ssid_input = QLineEdit()
        self.wifi_ssid_input.setPlaceholderText("Enter Wi-Fi network name")
        form_layout.addWidget(self.wifi_ssid_input, 0, 1)
        
        form_layout.addWidget(QLabel("Password:"), 1, 0)
        self.wifi_pass_input = QLineEdit()
        self.wifi_pass_input.setEchoMode(QLineEdit.Password)
        self.wifi_pass_input.setPlaceholderText("Enter Wi-Fi password")
        form_layout.addWidget(self.wifi_pass_input, 1, 1)
        
        wifi_group.setLayout(form_layout)
        wifi_layout.addWidget(wifi_group)
        
        # WiFi buttons
        wifi_button_layout = QHBoxLayout()
        self.read_wifi_button = QPushButton("📡 Read WiFi Config")
        self.read_wifi_button.setObjectName("warningButton")
        self.read_wifi_button.clicked.connect(self.read_wifi_config)
        
        self.save_wifi_button = QPushButton("💾 Save WiFi Config")
        self.save_wifi_button.clicked.connect(self.save_wifi_config)
        
        wifi_button_layout.addStretch()
        wifi_button_layout.addWidget(self.read_wifi_button)
        wifi_button_layout.addWidget(self.save_wifi_button)
        wifi_layout.addLayout(wifi_button_layout)
        
        # WiFi status
        self.wifi_response_label = QLabel("WiFi status: Ready")
        self.wifi_response_label.setAlignment(Qt.AlignCenter)
        self.wifi_response_label.setStyleSheet("""
            QLabel {
                font-weight: bold;
                padding: 10px;
                border-radius: 6px;
                background-color: #ecf0f1;
            }
        """)
        wifi_layout.addWidget(self.wifi_response_label)
        
        wifi_layout.addStretch()
        self.wifi_tab.setLayout(wifi_layout)
        
    def init_serial_tab(self):
        """Serial monitor tab."""
        serial_layout = QVBoxLayout()
        
        # Connection controls
        conn_group = QGroupBox("Serial Connection")
        conn_layout = QGridLayout()
        
        conn_layout.addWidget(QLabel("COM Port:"), 0, 0)
        self.serial_com_port = QComboBox()
        self.refresh_serial_ports()
        conn_layout.addWidget(self.serial_com_port, 0, 1)
        
        conn_layout.addWidget(QLabel("Baud Rate:"), 1, 0)
        self.serial_baudrate = QComboBox()
        self.serial_baudrate.addItems(["9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"])
        self.serial_baudrate.setCurrentText("115200")
        conn_layout.addWidget(self.serial_baudrate, 1, 1)
        
        button_layout = QHBoxLayout()
        self.connect_button = QPushButton("🔌 Connect")
        self.connect_button.setObjectName("connectButton")
        self.connect_button.clicked.connect(self.connect_serial)
        button_layout.addWidget(self.connect_button)
        
        self.disconnect_button = QPushButton("🔌 Disconnect")
        self.disconnect_button.setObjectName("disconnectButton")
        self.disconnect_button.clicked.connect(self.disconnect_serial)
        self.disconnect_button.setEnabled(False)
        button_layout.addWidget(self.disconnect_button)
        
        refresh_serial_btn = QPushButton("🔄 Refresh")
        refresh_serial_btn.clicked.connect(self.refresh_serial_ports)
        button_layout.addWidget(refresh_serial_btn)
        
        button_layout.addStretch()
        conn_layout.addLayout(button_layout, 2, 0, 1, 2)
        
        conn_group.setLayout(conn_layout)
        serial_layout.addWidget(conn_group)
        
        # Monitor controls
        controls_group = QGroupBox("Monitor Controls")
        controls_layout = QHBoxLayout()
        
        self.clear_button = QPushButton("🧹 Clear")
        self.clear_button.clicked.connect(self.clear_serial_monitor)
        controls_layout.addWidget(self.clear_button)
        
        self.autoscroll_check = QCheckBox("Auto-scroll")
        self.autoscroll_check.setChecked(True)
        controls_layout.addWidget(self.autoscroll_check)
        
        self.timestamp_check = QCheckBox("Show Timestamps")
        self.timestamp_check.setChecked(True)
        controls_layout.addWidget(self.timestamp_check)
        
        controls_layout.addStretch()
        
        # Manual send
        controls_layout.addWidget(QLabel("Manual Command:"))
        self.manual_send_input = QLineEdit()
        self.manual_send_input.setPlaceholderText("Enter command...")
        self.manual_send_input.returnPressed.connect(self.send_manual_command)
        controls_layout.addWidget(self.manual_send_input)
        
        self.send_manual_button = QPushButton("Send")
        self.send_manual_button.clicked.connect(self.send_manual_command)
        controls_layout.addWidget(self.send_manual_button)
        
        controls_group.setLayout(controls_layout)
        serial_layout.addWidget(controls_group)
        
        # Serial monitor output
        monitor_group = QGroupBox("Serial Monitor")
        monitor_layout = QVBoxLayout()
        
        self.serial_output = QTextEdit()
        self.serial_output.setReadOnly(True)
        self.serial_output.setPlaceholderText("Serial communications will appear here when connected...")
        monitor_layout.addWidget(self.serial_output)
        
        monitor_group.setLayout(monitor_layout)
        serial_layout.addWidget(monitor_group)
        
        # Status bar
        self.serial_status_label = QLabel("🔴 Disconnected")
        self.serial_status_label.setStyleSheet("""
            QLabel {
                font-weight: bold;
                padding: 8px;
                border-radius: 6px;
                background-color: #e74c3c;
                color: white;
            }
        """)
        serial_layout.addWidget(self.serial_status_label)
        
        self.serial_tab.setLayout(serial_layout)
        
    def init_settings_tab(self):
        """Settings tab."""
        settings_layout = QVBoxLayout()
        
        # Transmission settings
        trans_group = QGroupBox("Transmission Settings")
        trans_layout = QGridLayout()
        
        trans_layout.addWidget(QLabel("Max Retries:"), 0, 0)
        self.max_retries_input = QSpinBox()
        self.max_retries_input.setRange(1, 10)
        self.max_retries_input.setValue(3)
        self.max_retries_input.setToolTip("Maximum number of retries for failed packets")
        trans_layout.addWidget(self.max_retries_input, 0, 1)
        
        trans_layout.addWidget(QLabel("ACK Timeout (s):"), 1, 0)
        self.timeout_input = QSpinBox()
        self.timeout_input.setRange(1, 30)
        self.timeout_input.setValue(5)
        self.timeout_input.setToolTip("Seconds to wait for ACK before retrying")
        trans_layout.addWidget(self.timeout_input, 1, 1)
        
        trans_layout.addWidget(QLabel("Packet Delay (ms):"), 2, 0)
        self.packet_delay_input = QSpinBox()
        self.packet_delay_input.setRange(0, 1000)
        self.packet_delay_input.setValue(100)
        self.packet_delay_input.setToolTip("Delay between packets in milliseconds")
        trans_layout.addWidget(self.packet_delay_input, 2, 1)
        
        trans_group.setLayout(trans_layout)
        settings_layout.addWidget(trans_group)
        
        # Save/Load settings
        file_group = QGroupBox("Configuration Files")
        file_layout = QVBoxLayout()
        
        save_load_layout = QHBoxLayout()
        self.save_config_button = QPushButton("💾 Save Config")
        self.save_config_button.clicked.connect(self.save_configuration)
        save_load_layout.addWidget(self.save_config_button)
        
        self.load_config_button = QPushButton("📂 Load Config")
        self.load_config_button.clicked.connect(self.load_configuration)
        save_load_layout.addWidget(self.load_config_button)
        
        file_layout.addLayout(save_load_layout)
        file_group.setLayout(file_layout)
        settings_layout.addWidget(file_group)
        
        settings_layout.addStretch()
        self.settings_tab.setLayout(settings_layout)
        
    def refresh_ports(self):
        """Refresh available COM ports."""
        self.com_port_dropdown.clear()
        ports = list_ports.comports()
        for port in ports:
            self.com_port_dropdown.addItem(f"{port.device} - {port.description}")
        if not ports:
            self.com_port_dropdown.addItem("No ports found")
            
    def refresh_serial_ports(self):
        """Refresh available COM ports for serial monitor."""
        self.serial_com_port.clear()
        ports = list_ports.comports()
        for port in ports:
            self.serial_com_port.addItem(f"{port.device} - {port.description}")
        if not ports:
            self.serial_com_port.addItem("No ports found")
            
    def connect_serial(self):
        """Connect to serial port."""
        port_text = self.serial_com_port.currentText()
        if port_text == "No ports found":
            QMessageBox.warning(self, "Warning", "No COM port available!")
            return
            
        # Extract port name (before the dash)
        port = port_text.split(" - ")[0]
        baudrate = int(self.serial_baudrate.currentText())
        
        try:
            self.serial_thread = SerialMonitorThread()
            self.serial_thread.setup_connection(port, baudrate)
            
            # Connect signals
            self.serial_thread.data_received.connect(self.log_to_serial_monitor)
            self.serial_thread.error_occurred.connect(self.log_to_serial_monitor)
            self.serial_thread.connection_status.connect(self.update_connection_status)
            self.serial_thread.progress_updated.connect(self.update_progress)
            self.serial_thread.transmission_complete.connect(self.on_transmission_complete)
            self.serial_thread.transmission_error.connect(self.on_transmission_error)
            
            self.serial_thread.start()
            
        except Exception as e:
            self.log_to_serial_monitor(f"❌ Failed to connect: {str(e)}\n")
            
    def disconnect_serial(self):
        """Disconnect from serial port."""
        if self.serial_thread:
            self.serial_thread.stop()
            self.serial_thread = None
            
        self.update_connection_status(False, "Disconnected")
        self.log_to_serial_monitor("🛑 Serial connection closed\n")
        
    def update_connection_status(self, connected, message):
        """Update connection status display."""
        if connected:
            self.connect_button.setEnabled(False)
            self.disconnect_button.setEnabled(True)
            self.serial_status_label.setText(f"🟢 {message}")
            self.serial_status_label.setStyleSheet("""
                QLabel {
                    font-weight: bold;
                    padding: 8px;
                    border-radius: 6px;
                    background-color: #27ae60;
                    color: white;
                }
            """)
        else:
            self.connect_button.setEnabled(True)
            self.disconnect_button.setEnabled(False)
            self.serial_status_label.setText(f"🔴 {message}")
            self.serial_status_label.setStyleSheet("""
                QLabel {
                    font-weight: bold;
                    padding: 8px;
                    border-radius: 6px;
                    background-color: #e74c3c;
                    color: white;
                }
            """)
            
    def send_manual_command(self):
        """Send manual command."""
        if not self.serial_thread or not self.serial_thread.is_connected:
            QMessageBox.warning(self, "Warning", "Not connected to serial port!")
            return
            
        command = self.manual_send_input.text().strip()
        if not command:
            return
            
        self.serial_thread.send_manual_command(command)
        self.manual_send_input.clear()
        
    def upload_file(self):
        """Handle file upload."""
        options = QFileDialog.Options()
        file_path, _ = QFileDialog.getOpenFileName(
            self,
            "Select Excel File",
            "",
            "Excel Files (*.xlsx *.xls);;CSV Files (*.csv);;All Files (*)",
            options=options,
        )
        if file_path:
            self.file_name_label.setText(f"File: {file_path.split('/')[-1]}")
            try:
                if file_path.endswith('.csv'):
                    df = pd.read_csv(file_path)
                else:
                    df = pd.read_excel(file_path)
                    
                # Clean column names
                df.columns = df.columns.str.strip()
                
                # Ensure we have at least 4 columns
                if len(df.columns) >= 4:
                    # Try to identify columns
                    col_names = []
                    for col in df.columns:
                        col_lower = str(col).lower()
                        if 'label' in col_lower or 'name' in col_lower:
                            col_names.append("Label")
                        elif 'register' in col_lower or 'type' in col_lower:
                            col_names.append("Register Type")
                        elif 'address' in col_lower or 'addr' in col_lower:
                            col_names.append("Address")
                        elif 'unit' in col_lower:
                            col_names.append("Unit")
                        else:
                            col_names.append(col)
                    
                    # Use identified names or default names
                    if len(set(col_names)) >= 4:
                        df.columns = col_names[:4]
                    else:
                        df.columns = ["Label", "Register Type", "Address", "Unit"][:len(df.columns)]
                
                self.json_data = df.to_dict(orient="records")
                
                # Show in table
                self.table.setRowCount(len(df))
                self.table.setColumnCount(4)
                self.table.setHorizontalHeaderLabels(["Label", "Register Type", "Address", "Unit"])
                
                for row_idx, row in df.iterrows():
                    for col_idx in range(min(4, len(row))):
                        self.table.setItem(row_idx, col_idx, QTableWidgetItem(str(row.iloc[col_idx])))
                
                # Calculate and show packet info
                packet_size = self.packet_size_input.value()
                total_records = len(self.json_data)
                num_data_packets = (total_records + packet_size - 1) // packet_size
                total_packets = num_data_packets + 2
                
                self.log_to_serial_monitor(f"📁 File loaded: {file_path}\n")
                self.log_to_serial_monitor(f"📊 Records: {total_records}\n")
                self.log_to_serial_monitor(f"📦 Packets: {total_packets} (1 config, {num_data_packets} data, 1 end)\n")
                self.response_label.setText(f"Loaded {total_records} records from {file_path.split('/')[-1]}")
                
            except Exception as e:
                print(traceback.format_exc())

                QMessageBox.critical(
                    self,
                    "Error",
                    f"Failed to read file:\n{traceback.format_exc()}"
                )
        else:
            self.file_name_label.setText("No file selected")
            
    def send_single_json(self):
        """Send single JSON (legacy mode)."""
        if not self.serial_thread or not self.serial_thread.is_connected:
            QMessageBox.warning(self, "Warning", "Please connect to serial port first!")
            return
            
        try:
            # Collect configuration
            config = {
                "slave_id": self.slave_id_input.value(),
                "coils": self.num_coils_input.value(),
                "alerts": self.num_alerts_input.value(),
                "holdings": {
                    "ints": self.num_holding_ints.value(),
                    "floats": self.num_holding_floats.value(),
                    "double_ints": self.num_holding_double_ints.value(),
                },
                "inputs": {
                    "ints": self.num_input_ints.value(),
                    "floats": self.num_input_floats.value(),
                    "double_ints": self.num_input_double_ints.value(),
                },
                "wifi": {
                    "ssid": self.wifi_ssid_input.text(),
                    "password": self.wifi_pass_input.text(),
                },
                "data": self.json_data,
            }
            
            # Save to file
            with open("config_single.json", "w") as f:
                json.dump(config, f, indent=2)
                
            # Create packet
            packet = {
                "packet_type": "config",
                "packet_number": 1,
                "total_packets": 1,
                **config
            }
            
            # Queue packet
            self.serial_thread.queue_packets([packet])
            
            # Update UI
            self.send_button.setEnabled(False)
            self.stop_button.setEnabled(True)
            self.response_label.setText("Sending single JSON...")
            
            self.log_to_serial_monitor("📤 Starting single JSON transmission...\n")
            
        except Exception as e:
            QMessageBox.critical(self, "Error", f"Failed to send: {e}")
            
    def send_json_packets(self):
        """Send data as multiple packets."""
        if not self.serial_thread or not self.serial_thread.is_connected:
            QMessageBox.warning(self, "Warning", "Please connect to serial port first!")
            return
            
        try:
            # Collect configuration
            config = {
                "slave_id": self.slave_id_input.value(),
                "coils": self.num_coils_input.value(),
                "alerts": self.num_alerts_input.value(),
                "holdings": {
                    "ints": self.num_holding_ints.value(),
                    "floats": self.num_holding_floats.value(),
                    "double_ints": self.num_holding_double_ints.value(),
                },
                "inputs": {
                    "ints": self.num_input_ints.value(),
                    "floats": self.num_input_floats.value(),
                    "double_ints": self.num_input_double_ints.value(),
                },
                "wifi": {
                    "ssid": self.wifi_ssid_input.text(),
                    "password": self.wifi_pass_input.text(),
                },
                "data": self.json_data,
            }
            
            # Save to file
            with open("config_packets.json", "w") as f:
                json.dump(config, f, indent=2)
                
            # Create packets
            packet_size = self.packet_size_input.value()
            packets = self.serial_thread.create_data_packets(config, packet_size)
            
            # Queue packets
            self.serial_thread.queue_packets(packets)
            
            # Update UI
            self.send_button.setEnabled(False)
            self.stop_button.setEnabled(True)
            self.response_label.setText(f"Starting transmission of {len(packets)} packets...")
            
            # Log start
            self.log_to_serial_monitor("=" * 60 + "\n")
            self.log_to_serial_monitor("🚀 STARTING PACKETIZED TRANSMISSION\n")
            self.log_to_serial_monitor("=" * 60 + "\n")
            self.log_to_serial_monitor(f"📦 Total packets: {len(packets)}\n")
            self.log_to_serial_monitor(f"📊 Data records: {len(self.json_data)}\n")
            self.log_to_serial_monitor(f"⚙️  Records per packet: {packet_size}\n")
            self.log_to_serial_monitor("=" * 60 + "\n")
            
        except Exception as e:
            QMessageBox.critical(self, "Error", f"Failed to send: {e}")
            
    def stop_transmission(self):
        """Stop current transmission."""
        if self.serial_thread:
            self.serial_thread.stop_transmission()
            self.send_button.setEnabled(True)
            self.stop_button.setEnabled(False)
            self.response_label.setText("Transmission stopped")
            self.progress_label.setText("Stopped")
            self.progress_bar.setValue(0)
            
    def read_config(self):
        """Read configuration from ESP32."""
        if self.serial_thread and self.serial_thread.is_connected:
            self.serial_thread.read_config()
            self.response_label.setText("Reading configuration...")
        else:
            QMessageBox.warning(self, "Warning", "Not connected to serial port!")
            
    def read_wifi_config(self):
        """Read WiFi configuration from ESP32."""
        if self.serial_thread and self.serial_thread.is_connected:
            self.serial_thread.read_wifi_config()
            self.wifi_response_label.setText("Reading WiFi configuration...")
        else:
            QMessageBox.warning(self, "Warning", "Not connected to serial port!")
            
    def save_wifi_config(self):
        """Save WiFi configuration."""
        ssid = self.wifi_ssid_input.text()
        password = self.wifi_pass_input.text()
        
        if not ssid:
            QMessageBox.warning(self, "Warning", "Please enter SSID!")
            return
            
        self.wifi_response_label.setText(f"WiFi configured: {ssid}")
        self.log_to_serial_monitor(f"📶 WiFi configured: SSID='{ssid}'\n")
        
    def update_progress(self, current, total, status):
        """Update progress display."""
        if total > 0:
            percentage = int((current / total) * 100)
            self.progress_bar.setValue(percentage)
            self.progress_bar.setFormat(f"{current}/{total} ({percentage}%)")
            self.progress_label.setText(status)
            
            if current <= total:
                remaining = total - current
                self.packet_info_label.setText(f"Remaining: {remaining} packet{'s' if remaining != 1 else ''}")
        else:
            self.progress_bar.setValue(0)
            self.progress_bar.setFormat("Ready")
            
    def on_transmission_complete(self):
        """Handle transmission completion."""
        self.send_button.setEnabled(True)
        self.stop_button.setEnabled(False)
        self.response_label.setText("✅ Transmission complete!")
        self.progress_label.setText("Complete")
        self.progress_bar.setValue(100)
        
    def on_transmission_error(self, error_msg):
        """Handle transmission error."""
        self.send_button.setEnabled(True)
        self.stop_button.setEnabled(False)
        self.response_label.setText(f"❌ {error_msg}")
        self.progress_label.setText("Error")
        
    def log_to_serial_monitor(self, message):
        """Add message to serial monitor."""
        self.serial_output.moveCursor(QTextCursor.End)
        self.serial_output.insertPlainText(message)
        
        if self.autoscroll_check.isChecked():
            self.serial_output.moveCursor(QTextCursor.End)
            self.serial_output.ensureCursorVisible()
            
    def clear_serial_monitor(self):
        """Clear serial monitor."""
        self.serial_output.clear()
        
    def save_configuration(self):
        """Save current configuration to file."""
        options = QFileDialog.Options()
        file_path, _ = QFileDialog.getSaveFileName(
            self,
            "Save Configuration",
            "",
            "JSON Files (*.json);;All Files (*)",
            options=options,
        )
        if file_path:
            try:
                config = {
                    "slave_id": self.slave_id_input.value(),
                    "coils": self.num_coils_input.value(),
                    "alerts": self.num_alerts_input.value(),
                    "holdings": {
                        "ints": self.num_holding_ints.value(),
                        "floats": self.num_holding_floats.value(),
                        "double_ints": self.num_holding_double_ints.value(),
                    },
                    "inputs": {
                        "ints": self.num_input_ints.value(),
                        "floats": self.num_input_floats.value(),
                        "double_ints": self.num_input_double_ints.value(),
                    },
                    "wifi": {
                        "ssid": self.wifi_ssid_input.text(),
                        "password": self.wifi_pass_input.text(),
                    },
                    "data": self.json_data,
                }
                
                with open(file_path, 'w') as f:
                    json.dump(config, f, indent=2)
                    
                self.log_to_serial_monitor(f"💾 Configuration saved to: {file_path}\n")
                
            except Exception as e:
                QMessageBox.critical(self, "Error", f"Failed to save: {e}")
                
    def load_configuration(self):
        """Load configuration from file."""
        options = QFileDialog.Options()
        file_path, _ = QFileDialog.getOpenFileName(
            self,
            "Load Configuration",
            "",
            "JSON Files (*.json);;All Files (*)",
            options=options,
        )
        if file_path:
            try:
                with open(file_path, 'r') as f:
                    config = json.load(f)
                    
                # Load basic settings
                self.slave_id_input.setValue(config.get("slave_id", 1))
                self.num_coils_input.setValue(config.get("coils", 0))
                self.num_alerts_input.setValue(config.get("alerts", 0))
                
                # Load holdings
                holdings = config.get("holdings", {})
                self.num_holding_ints.setValue(holdings.get("ints", 0))
                self.num_holding_floats.setValue(holdings.get("floats", 0))
                self.num_holding_double_ints.setValue(holdings.get("double_ints", 0))
                
                # Load inputs
                inputs = config.get("inputs", {})
                self.num_input_ints.setValue(inputs.get("ints", 0))
                self.num_input_floats.setValue(inputs.get("floats", 0))
                self.num_input_double_ints.setValue(inputs.get("double_ints", 0))
                
                # Load WiFi
                wifi = config.get("wifi", {})
                self.wifi_ssid_input.setText(wifi.get("ssid", ""))
                self.wifi_pass_input.setText(wifi.get("password", ""))
                
                # Load data
                self.json_data = config.get("data", [])
                
                # Update table
                self.table.setRowCount(len(self.json_data))
                self.table.setColumnCount(4)
                
                for i, record in enumerate(self.json_data):
                    self.table.setItem(i, 0, QTableWidgetItem(record.get("Label", "")))
                    self.table.setItem(i, 1, QTableWidgetItem(record.get("Register Type", "")))
                    self.table.setItem(i, 2, QTableWidgetItem(str(record.get("Address", ""))))
                    self.table.setItem(i, 3, QTableWidgetItem(record.get("Unit", "")))
                    
                self.file_name_label.setText(f"Loaded from: {file_path.split('/')[-1]}")
                self.log_to_serial_monitor(f"📂 Configuration loaded from: {file_path}\n")
                
            except Exception as e:
                QMessageBox.critical(self, "Error", f"Failed to load: {e}")
                
    def closeEvent(self, event):
        """Handle application close."""
        if self.serial_thread and self.serial_thread.is_running:
            self.serial_thread.stop()
        event.accept()


if __name__ == "__main__":
    app = QApplication(sys.argv)
    
    # Set application style
    app.setStyle('Fusion')
    
    window = MainWindow()
    window.show()
    sys.exit(app.exec_())