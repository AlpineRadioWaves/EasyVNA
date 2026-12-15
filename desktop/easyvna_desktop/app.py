"""Main window of EasyVNA Desktop."""
from __future__ import annotations

import argparse
import os
import sys

from PySide6.QtCore import QSettings, Qt, QTimer, Signal
from PySide6.QtGui import QAction, QIcon, QKeySequence
from PySide6.QtWidgets import (QApplication, QComboBox, QHBoxLayout, QLabel, QMainWindow, QMessageBox,
                               QPushButton, QTabWidget, QToolBar, QWidget)

from . import __version__
from .device import list_ports
from .measure import MeasurePanel
from .mirror import MirrorPanel
from .worker import Worker

HERE = os.path.dirname(os.path.abspath(__file__))

STYLE = """
* { font-size: 10pt; }
QMainWindow, QWidget { background: #161616; color: #e6e6e6; }
QToolBar { background: #0d0d0d; border: 0; border-bottom: 2px solid #ff9a1f; padding: 4px; spacing: 8px; }
QGroupBox { border: 1px solid #333; border-radius: 6px; margin-top: 14px; padding: 8px 6px 6px 6px; }
QGroupBox::title { subcontrol-origin: margin; left: 8px; color: #ff9a1f; font-weight: bold; }
QPushButton { background: #262626; border: 1px solid #444; border-radius: 5px; padding: 5px 10px; }
QPushButton:hover { border-color: #ff9a1f; }
QPushButton:pressed, QPushButton:checked { background: #ff9a1f; color: #000; }
QPushButton:disabled { color: #666; border-color: #2a2a2a; }
QPushButton#accent { background: #ff9a1f; color: #000; font-weight: bold; border: 0; }
QPushButton#accent:disabled { background: #5a3a12; color: #222; }
QPushButton#connect { min-width: 90px; font-weight: bold; }
QLineEdit, QSpinBox, QComboBox { background: #0d0d0d; border: 1px solid #444; border-radius: 4px; padding: 3px 5px; }
QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border-color: #ff9a1f; }
QComboBox QAbstractItemView { background: #0d0d0d; selection-background-color: #ff9a1f; selection-color: #000; }
QTabWidget::pane { border: 1px solid #333; }
QTabBar::tab { background: #202020; padding: 6px 14px; border: 1px solid #333; border-bottom: 0; }
QTabBar::tab:selected { background: #ff9a1f; color: #000; font-weight: bold; }
QTabWidget#main > QTabBar::tab { padding: 8px 22px; font-size: 11pt; }
QProgressBar { background: #0d0d0d; border: 0; border-radius: 3px; }
QProgressBar::chunk { background: #ff9a1f; border-radius: 3px; }
QCheckBox::indicator:checked { background: #ff9a1f; border: 1px solid #ff9a1f; }
QCheckBox::indicator { width: 13px; height: 13px; border: 1px solid #666; background: #0d0d0d; }
QLabel#dim { color: #8a8a8a; font-size: 9pt; }
QLabel#readout { font-family: monospace; }
QLabel#device { color: #ff9a1f; font-weight: bold; padding-left: 10px; }
QStatusBar { background: #0d0d0d; color: #aaa; }
"""


class MainWindow(QMainWindow):
    req_open = Signal(str)
    req_close = Signal()
    req_capture = Signal()
    req_scan = Signal(int, int, int, bool)
    req_tap = Signal(int, int, int)
    req_key = Signal(str)

    def __init__(self, port_arg: str | None = None):
        super().__init__()
        self.setWindowTitle(f"EasyVNA Desktop {__version__}")
        self.setWindowIcon(QIcon(os.path.join(HERE, "icon.png")))
        self.settings = QSettings("OE4JHW", "EasyVNA Desktop")
        self.info = None

        # device access runs in a background thread inside Worker
        self.worker = Worker()
        self.req_open.connect(self.worker.open)
        self.req_close.connect(self.worker.close)
        self.req_capture.connect(self.worker.capture)
        self.req_scan.connect(self.worker.scan)
        self.req_tap.connect(self.worker.tap)
        self.req_key.connect(self.worker.key)
        self.worker.opened.connect(self.on_opened)
        self.worker.closed.connect(self.on_closed)
        self.worker.message.connect(lambda m: self.statusBar().showMessage(m, 6000))

        # toolbar
        tb = QToolBar()
        tb.setMovable(False)
        self.addToolBar(tb)
        logo = QLabel("<b style='color:#ff9a1f;font-size:14pt'>EasyVNA</b> <span style='color:#999'>Desktop</span>")
        tb.addWidget(logo)
        sp = QWidget()
        sp.setFixedWidth(16)
        tb.addWidget(sp)
        tb.addWidget(QLabel("Port"))
        self.ports = QComboBox()
        self.ports.setMinimumWidth(260)
        tb.addWidget(self.ports)
        b = QPushButton("↻")
        b.setToolTip("Search ports again")
        b.clicked.connect(self.refresh_ports)
        tb.addWidget(b)
        self.btn_conn = QPushButton("Connect")
        self.btn_conn.setObjectName("connect")
        self.btn_conn.clicked.connect(self.toggle_connect)
        tb.addWidget(self.btn_conn)
        self.dev_label = QLabel("not connected")
        self.dev_label.setObjectName("device")
        tb.addWidget(self.dev_label)

        # pages
        self.mirror = MirrorPanel(self.settings)
        self.measure = MeasurePanel(self.settings)
        self.tabs = QTabWidget()
        self.tabs.setObjectName("main")
        self.tabs.addTab(self.mirror, "Screen Mirror")
        self.tabs.addTab(self.measure, "Measure")
        self.tabs.setCurrentIndex(int(self.settings.value("main/tab", 0)))
        self.tabs.currentChanged.connect(lambda i: self.settings.setValue("main/tab", i))
        self.setCentralWidget(self.tabs)

        self.mirror.want_frame.connect(self.req_capture)
        self.mirror.tap.connect(self.req_tap)
        self.mirror.key.connect(self.req_key)
        self.worker.frame.connect(self.mirror.on_frame)
        self.worker.frame_failed.connect(self.mirror.on_frame_failed)
        self.measure.want_scan.connect(self.req_scan)
        self.worker.scanned.connect(self.measure.on_scanned)
        self.worker.scan_failed.connect(self.measure.on_failed)
        self.worker.progress.connect(self.measure.on_progress)

        act = QAction("Sweep", self, shortcut=QKeySequence("F5"), triggered=self.measure.single)
        self.addAction(act)

        self.statusBar().showMessage("Connect the NanoVNA with USB, choose its port and press Connect.")
        self.refresh_ports()
        geo = self.settings.value("main/geometry")
        if geo is not None:
            self.restoreGeometry(geo)
        else:
            self.resize(1150, 780)
        if port_arg:
            self._select(port_arg)
            QTimer.singleShot(200, self.toggle_connect)

    # ------------------------------------------------------------------
    def refresh_ports(self):
        cur = self.ports.currentData() or self.settings.value("main/port", "")
        self.ports.clear()
        for dev, text in list_ports():
            self.ports.addItem(text if dev in text else f"{dev} – {text}", dev)
        self.ports.addItem("Demo device (no hardware)", "demo")
        self._select(cur)

    def _select(self, port):
        i = self.ports.findData(port)
        if i < 0 and port:
            self.ports.addItem(port, port)
            i = self.ports.count() - 1
        if i >= 0:
            self.ports.setCurrentIndex(i)

    def toggle_connect(self):
        if self.info is not None:
            self.req_close.emit()
            return
        port = self.ports.currentData()
        if not port:
            return
        self.settings.setValue("main/port", port)
        self.btn_conn.setEnabled(False)
        self.btn_conn.setText("…")
        self.statusBar().showMessage(f"Connecting to {port} …")
        self.req_open.emit(port)

    def on_opened(self, info):
        self.info = info
        self.btn_conn.setEnabled(True)
        self.btn_conn.setText("Disconnect")
        self.ports.setEnabled(False)
        self.dev_label.setText(info.title)
        self.mirror.set_connected(True, info.easy)
        self.measure.set_connected(True)
        if info.easy:
            self.statusBar().showMessage(f"Connected: {info.title} on {info.port}", 6000)
        else:
            self.statusBar().showMessage(
                "Connected. This firmware is not EasyVNA 0.6+: mirror only, no remote control.", 10000)

    def on_closed(self, reason):
        self.info = None
        self.btn_conn.setEnabled(True)
        self.btn_conn.setText("Connect")
        self.ports.setEnabled(True)
        self.dev_label.setText("not connected")
        self.mirror.set_connected(False)
        self.measure.set_connected(False)
        if reason:
            self.statusBar().showMessage("Connection lost / failed: " + reason, 15000)
            if not self.isActiveWindow():
                return
            # not modal: no nested event loop while things keep running
            box = QMessageBox(QMessageBox.Warning, "Connection",
                              f"No connection to the NanoVNA.\n\n{reason}\n\n"
                              "Is the device switched on and not in DFU mode? "
                              "Is another program (NanoVNA-Saver …) using the port?", parent=self)
            box.setAttribute(Qt.WA_DeleteOnClose)
            box.setModal(False)
            box.show()
        else:
            self.statusBar().showMessage("Disconnected", 4000)

    def closeEvent(self, ev):
        self.settings.setValue("main/geometry", self.saveGeometry())
        self.mirror.timer.stop()
        self.worker.stop()
        super().closeEvent(ev)


def main(argv=None):
    ap = argparse.ArgumentParser(prog="easyvna-desktop", description="PC software for NanoVNA with EasyVNA firmware")
    ap.add_argument("--port", help="serial port to open at start, or 'demo'")
    ap.add_argument("--demo", action="store_true", help="start with the simulated device")
    ap.add_argument("--version", action="version", version=__version__)
    args, qt_args = ap.parse_known_args(argv)
    import logging
    from logging.handlers import RotatingFileHandler
    try:
        h = RotatingFileHandler(os.path.join(os.path.expanduser("~"), "EasyVNA-Desktop.log"),
                                maxBytes=500_000, backupCount=1, encoding="utf-8")
        h.setFormatter(logging.Formatter("%(asctime)s %(levelname)s %(message)s"))
        logging.getLogger("easyvna").addHandler(h)
        logging.getLogger("easyvna").setLevel(logging.INFO)
        logging.getLogger("easyvna").info("EasyVNA Desktop %s start", __version__)
    except OSError:
        pass
    QApplication.setHighDpiScaleFactorRoundingPolicy(Qt.HighDpiScaleFactorRoundingPolicy.PassThrough)
    app = QApplication([sys.argv[0]] + qt_args)
    app.setApplicationName("EasyVNA Desktop")
    app.setStyle("Fusion")
    app.setStyleSheet(STYLE)
    w = MainWindow("demo" if args.demo else args.port)
    w.show()
    return app.exec()
