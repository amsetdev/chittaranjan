"""Background thread for serial communication with ESP32."""

import json
import serial
import time
from datetime import datetime

from PyQt5.QtCore import QThread, pyqtSignal, QMutex


class SerialMonitorThread(QThread):
    """Thread for continuous serial monitoring with send capability."""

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
        self.retry_count = 0
        self.max_retries = 3
        self.current_packet = None
        self.port = ""
        self.baudrate = 115200
        self.packet_buffer = b""
        self.last_received_time = 0

    def setup_connection(self, port, baudrate):
        """Setup serial connection parameters."""
        self.port = port
        self.baudrate = baudrate

    def run(self):
        """Main thread loop for reading serial data."""
        try:
            self.ser = serial.Serial(
                port=self.port,
                baudrate=self.baudrate,
                timeout=0.1,
                write_timeout=1,
            )
            self.is_running = True
            self.is_connected = True
            self.connection_status.emit(True, f"Connected to {self.port}")
            self.data_received.emit(
                f"Connected to {self.port} at {self.baudrate} baud\n"
            )

            # Brief check for ESP32 READY message (non-blocking, 2s max)
            ready_received = False
            start_time = time.time()

            while time.time() - start_time < 2:
                if self.ser.in_waiting > 0:
                    data = (
                        self.ser.readline().decode("utf-8", errors="ignore").strip()
                    )
                    if data:
                        self._log_rx(data)
                        if "ACK:READY" in data or "READY" in data:
                            ready_received = True
                            self.data_received.emit(
                                "ESP32 is ready for packet transmission\n"
                            )
                            break
                self.msleep(50)
                if not self.is_running:
                    return

            if not ready_received:
                self.data_received.emit(
                    "Serial port open. Ready to send commands.\n"
                )

            # Main serial monitoring loop
            while self.is_running:
                self._process_serial_data()
                self._process_packet_queue()
                self.msleep(10)

        except Exception as e:
            self.error_occurred.emit(f"Connection error: {e}\n")
            self.connection_status.emit(False, f"Connection error: {e}")
        finally:
            self.disconnect()

    # ------------------------------------------------------------------
    # Serial data reading
    # ------------------------------------------------------------------

    def _process_serial_data(self):
        """Process incoming serial data."""
        try:
            while self.ser and self.ser.in_waiting > 0:
                byte = self.ser.read(1)
                if byte:
                    self.packet_buffer += byte
                    if byte in (b"\n", b"\r"):
                        if self.packet_buffer:
                            try:
                                data = self.packet_buffer.decode(
                                    "utf-8", errors="ignore"
                                ).strip()
                                if data:
                                    self._log_rx(data)
                                    self._process_ack(data)
                            except Exception:
                                pass
                            finally:
                                self.packet_buffer = b""
        except Exception as e:
            self.error_occurred.emit(f"Read error: {e}\n")

    def _process_ack(self, data):
        """Process ACK responses from ESP32."""
        if not data.startswith("ACK:"):
            return

        ack_status = data[4:]
        self.last_received_time = time.time()

        if not self.waiting_for_ack:
            return

        self.waiting_for_ack = False
        self.retry_count = 0

        if ack_status == "CONFIG_OK":
            self.data_received.emit("Config packet acknowledged\n")
            self.progress_updated.emit(
                self.current_packet_index,
                self.total_packets,
                f"Config packet {self.current_packet_index}/{self.total_packets} ACK received",
            )
        elif ack_status == "DATA_OK":
            self.data_received.emit("Data packet acknowledged\n")
            self.progress_updated.emit(
                self.current_packet_index,
                self.total_packets,
                f"Data packet {self.current_packet_index}/{self.total_packets} ACK received",
            )
        elif ack_status == "END_OK":
            self.data_received.emit(
                "End packet acknowledged - Transmission complete!\n"
            )
            self.progress_updated.emit(
                self.total_packets, self.total_packets, "Transmission complete!"
            )
            self.transmission_complete.emit()
        elif "ERROR" in ack_status:
            self.data_received.emit(f"Error ACK: {ack_status}\n")
            self._handle_packet_error(ack_status)
        else:
            self.data_received.emit(f"ACK: {ack_status}\n")

    # ------------------------------------------------------------------
    # Packet queue management
    # ------------------------------------------------------------------

    def _process_packet_queue(self):
        """Process packet queue and send next packet if ready."""
        if not self.waiting_for_ack and self.packet_queue:
            self._send_next_packet()
        elif self.waiting_for_ack:
            if time.time() - self.last_received_time > 5.0:
                self.data_received.emit(
                    f"Timeout waiting for ACK for packet {self.current_packet_index}\n"
                )
                self._handle_timeout()

    def _send_next_packet(self):
        """Send the next packet in the queue."""
        if not self.packet_queue:
            return

        self.mutex.lock()
        packet = self.packet_queue[0]
        self.mutex.unlock()

        if self._send_packet_internal(packet):
            self.mutex.lock()
            self.packet_queue.pop(0)
            self.current_packet = packet
            self.current_packet_index += 1
            self.mutex.unlock()

            self.progress_updated.emit(
                self.current_packet_index,
                self.total_packets,
                f"Sending packet {self.current_packet_index}/{self.total_packets}",
            )
            self.waiting_for_ack = True
            self.last_received_time = time.time()

            packet_type = packet.get("packet_type", "unknown")
            if packet_type == "config":
                self.data_received.emit("TX: Sending config packet...\n")
            elif packet_type == "data":
                chunk_idx = packet.get("chunk_index", 0) + 1
                total_chunks = packet.get("total_chunks", 0)
                record_count = packet.get("record_count", 0)
                self.data_received.emit(
                    f"TX: Sending data packet {chunk_idx}/{total_chunks} "
                    f"({record_count} records)...\n"
                )
            elif packet_type == "end":
                self.data_received.emit("TX: Sending end packet...\n")

    def _send_packet_internal(self, packet_dict):
        """Send a single packet over serial."""
        try:
            json_data = json.dumps(packet_dict)
            full_data = f"<PACKET>{json_data}<PACKET>"

            timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
            packet_num = packet_dict.get("packet_number", 0)
            total = packet_dict.get("total_packets", 0)
            ptype = packet_dict.get("packet_type", "unknown")

            self.data_received.emit(
                f"[{timestamp}] TX Packet {packet_num}/{total} "
                f"({ptype}): {len(json_data)} bytes\n"
            )

            bytes_written = self.ser.write(full_data.encode("utf-8"))
            self.ser.flush()

            self.data_received.emit(
                f"Sent {bytes_written} bytes, waiting for ACK...\n"
            )
            return True

        except Exception as e:
            pnum = packet_dict.get("packet_number", "unknown")
            self.error_occurred.emit(f"Send error for packet {pnum}: {e}\n")
            return False

    # ------------------------------------------------------------------
    # Retry / error handling
    # ------------------------------------------------------------------

    def _handle_timeout(self):
        """Handle packet timeout with retry."""
        self.retry_count += 1
        if self.retry_count <= self.max_retries:
            self.data_received.emit(
                f"Retrying packet {self.current_packet_index} "
                f"(attempt {self.retry_count}/{self.max_retries})\n"
            )
            if self.current_packet:
                self.mutex.lock()
                self.packet_queue.insert(0, self.current_packet)
                self.current_packet_index -= 1
                self.mutex.unlock()
            self.waiting_for_ack = False
        else:
            msg = (
                f"Max retries ({self.max_retries}) exceeded "
                f"for packet {self.current_packet_index}"
            )
            self.error_occurred.emit(msg + "\n")
            self.transmission_error.emit(msg)
            self.stop_transmission()

    def _handle_packet_error(self, error_status):
        """Handle packet error from ESP32 with retry."""
        self.retry_count += 1
        if self.retry_count <= self.max_retries:
            self.data_received.emit(
                f"Retrying packet {self.current_packet_index} after error "
                f"(attempt {self.retry_count}/{self.max_retries})\n"
            )
            if self.current_packet:
                self.mutex.lock()
                self.packet_queue.insert(0, self.current_packet)
                self.current_packet_index -= 1
                self.mutex.unlock()
            self.waiting_for_ack = False
        else:
            msg = f"Max retries exceeded after error: {error_status}"
            self.error_occurred.emit(msg + "\n")
            self.transmission_error.emit(msg)
            self.stop_transmission()

    # ------------------------------------------------------------------
    # Public API
    # ------------------------------------------------------------------

    def queue_packets(self, packets):
        """Queue multiple packets to be sent sequentially."""
        self.mutex.lock()
        self.packet_queue = packets.copy()
        self.total_packets = len(packets)
        self.current_packet_index = 0
        self.waiting_for_ack = False
        self.retry_count = 0
        self.current_packet = None
        self.mutex.unlock()

        self.progress_updated.emit(0, self.total_packets, "Ready to start transmission")
        self.data_received.emit(f"{self.total_packets} packets queued for transmission\n")

    def send_manual_command(self, command):
        """Send a manual command string over serial."""
        try:
            if self.ser and self.ser.is_open:
                if not command.endswith("\n"):
                    command += "\n"
                timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                self.data_received.emit(f"[{timestamp}] TX: {command.strip()}\n")
                self.ser.write(command.encode("utf-8"))
                self.ser.flush()
                return True
        except Exception as e:
            self.error_occurred.emit(f"Manual send error: {e}\n")
            return False
        return False

    def read_config(self):
        """Send read configuration command."""
        return self.send_manual_command("READ_CONFIG")

    def read_wifi_config(self):
        """Send read WiFi configuration command."""
        return self.send_manual_command("READ_WIFI_CONFIG")

    def stop_transmission(self):
        """Stop current transmission."""
        self.mutex.lock()
        self.packet_queue = []
        self.waiting_for_ack = False
        self.current_packet = None
        self.mutex.unlock()
        self.data_received.emit("Transmission stopped\n")

    def disconnect(self):
        """Disconnect from serial port."""
        self.is_running = False
        self.is_connected = False
        if self.ser and self.ser.is_open:
            self.ser.close()
        self.connection_status.emit(False, "Disconnected")

    def stop(self):
        """Stop the thread."""
        self.is_running = False
        self.wait(1000)

    # ------------------------------------------------------------------
    # Internal helpers
    # ------------------------------------------------------------------

    def _log_rx(self, data):
        """Log received data with timestamp."""
        timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
        self.data_received.emit(f"[{timestamp}] RX: {data}\n")
