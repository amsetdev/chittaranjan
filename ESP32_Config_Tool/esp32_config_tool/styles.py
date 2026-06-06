"""Global QSS stylesheet for the application."""

STYLESHEET = """
    QWidget {
        background-color: #f5f7fa;
        font-family: 'Segoe UI', 'Arial', sans-serif;
        font-size: 9pt;
    }
    QGroupBox {
        font-weight: bold;
        font-size: 9pt;
        border: 1px solid #d1d9e6;
        border-radius: 6px;
        margin-top: 8px;
        padding: 4px;
        padding-top: 12px;
        background: #ffffff;
    }
    QGroupBox::title {
        subcontrol-origin: margin;
        left: 8px;
        padding: 0 4px;
        color: #4a6fa5;
        font-size: 9pt;
    }
    QLabel {
        color: #2d3748;
        background: transparent;
    }
    QLineEdit, QSpinBox, QComboBox {
        border: 1px solid #cbd5e0;
        border-radius: 4px;
        padding: 3px 6px;
        background: #ffffff;
        min-height: 20px;
        max-height: 22px;
        selection-background-color: #4a6fa5;
    }
    QLineEdit:focus, QSpinBox:focus, QComboBox:focus {
        border: 1px solid #4a6fa5;
    }
    QPushButton {
        background-color: #4a6fa5;
        color: white;
        border-radius: 4px;
        padding: 4px 12px;
        font-weight: bold;
        font-size: 8pt;
        border: none;
        min-height: 22px;
        max-height: 26px;
    }
    QPushButton:hover {
        background-color: #3d5d8a;
    }
    QPushButton:pressed {
        background-color: #2c4a6e;
    }
    QPushButton:disabled {
        background-color: #cbd5e0;
        color: #a0aec0;
    }
    QPushButton#connectButton {
        background-color: #38a169;
    }
    QPushButton#connectButton:hover {
        background-color: #2f855a;
    }
    QPushButton#disconnectButton {
        background-color: #e53e3e;
    }
    QPushButton#disconnectButton:hover {
        background-color: #c53030;
    }
    QPushButton#warningButton {
        background-color: #d69e2e;
    }
    QPushButton#warningButton:hover {
        background-color: #b7791f;
    }
    QPushButton#sendButton {
        background-color: #38a169;
    }
    QPushButton#sendButton:hover {
        background-color: #2f855a;
    }
    QPushButton#stopButton {
        background-color: #e53e3e;
    }
    QPushButton#stopButton:hover {
        background-color: #c53030;
    }
    QTabWidget::pane {
        border: 1px solid #d1d9e6;
        border-radius: 6px;
        padding: 2px;
        background: #ffffff;
    }
    QTabBar::tab {
        background: #edf2f7;
        border: 1px solid #d1d9e6;
        padding: 5px 16px;
        margin: 1px;
        border-radius: 4px;
        font-weight: bold;
        font-size: 8pt;
        color: #4a5568;
    }
    QTabBar::tab:selected {
        background: #4a6fa5;
        color: white;
        border-color: #4a6fa5;
    }
    QTabBar::tab:hover:!selected {
        background: #e2e8f0;
    }
    QTableWidget {
        border: 1px solid #d1d9e6;
        border-radius: 4px;
        gridline-color: #edf2f7;
        background: #ffffff;
        alternate-background-color: #f7fafc;
        font-size: 8pt;
    }
    QTableWidget::item { padding: 2px 4px; }
    QTableWidget::item:selected {
        background-color: #4a6fa5;
        color: white;
    }
    QHeaderView::section {
        background-color: #edf2f7;
        border: 1px solid #d1d9e6;
        padding: 3px 6px;
        font-weight: bold;
        font-size: 8pt;
        color: #4a5568;
    }
    QTextEdit {
        border: 1px solid #2d3748;
        border-radius: 4px;
        background-color: #1a202c;
        color: #e2e8f0;
        font-family: 'Consolas', 'Courier New', monospace;
        font-size: 9pt;
        selection-background-color: #4a6fa5;
    }
    QCheckBox { spacing: 4px; font-size: 8pt; }
    QCheckBox::indicator { width: 14px; height: 14px; }
    QProgressBar {
        border: 1px solid #d1d9e6;
        border-radius: 4px;
        text-align: center;
        background-color: #edf2f7;
        font-size: 8pt;
        font-weight: bold;
        max-height: 18px;
    }
    QProgressBar::chunk {
        background-color: #38a169;
        border-radius: 3px;
    }
    QScrollBar:vertical {
        border: none;
        background: #edf2f7;
        width: 8px;
        margin: 0;
    }
    QScrollBar::handle:vertical {
        background: #a0aec0;
        border-radius: 4px;
        min-height: 20px;
    }
    QScrollBar::handle:vertical:hover {
        background: #718096;
    }
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
        height: 0px;
    }
"""
