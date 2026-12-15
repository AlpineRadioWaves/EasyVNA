"""Measurement: sweep from the PC, charts, marker, export."""
from __future__ import annotations

import os
import time

import numpy as np
import pyqtgraph as pg
from PySide6.QtCore import Qt, Signal
from PySide6.QtWidgets import (QCheckBox, QComboBox, QFileDialog, QFormLayout, QGroupBox, QHBoxLayout,
                               QLabel, QLineEdit, QMessageBox, QProgressBar, QPushButton, QScrollArea, QSpinBox,
                               QTabWidget, QVBoxLayout, QWidget)

from . import rf

ORANGE = "#ff9a1f"
CYAN = "#3fc6ff"
GREY = "#8a8a8a"
pg.setConfigOptions(antialias=True, background="#101010", foreground="#d0d0d0")


def _plot(ylabel: str) -> pg.PlotWidget:
    w = pg.PlotWidget()
    w.showGrid(x=True, y=True, alpha=0.25)
    w.setLabel("bottom", "Frequency", units="MHz")
    w.setLabel("left", ylabel)
    w.getAxis("bottom").enableAutoSIPrefix(False)
    w.getAxis("left").enableAutoSIPrefix(False)
    w.setMouseEnabled(x=True, y=False)
    w.addLegend(offset=(-10, 10))
    return w


class Chart:
    """One cartesian chart: curves, reference curves, a marker line."""

    def __init__(self, title, ylabel, series, marker_moved):
        self.title = title
        self.series = series        # list of (name, fn(f, s11, s21), color)
        self.widget = _plot(ylabel)
        self.curves = [self.widget.plot([], [], pen=pg.mkPen(c, width=2), name=n) for n, _, c in series]
        self.refs = [self.widget.plot([], [], pen=pg.mkPen(GREY, width=1, style=Qt.DashLine)) for _ in series]
        self.marker = pg.InfiniteLine(angle=90, movable=True, pen=pg.mkPen("#ffffff", width=1),
                                      hoverPen=pg.mkPen(ORANGE, width=2))
        self.marker.setVisible(False)
        self.marker.sigDragged.connect(lambda line: marker_moved(line.value() * 1e6))
        self.widget.addItem(self.marker)
        self.widget.scene().sigMouseClicked.connect(self._clicked)
        self.marker_moved = marker_moved
        self.band = None

    def _clicked(self, ev):
        if ev.button() != Qt.LeftButton or ev.double():
            return
        vb = self.widget.getPlotItem().vb
        if self.widget.sceneBoundingRect().contains(ev.scenePos()):
            self.marker_moved(vb.mapSceneToView(ev.scenePos()).x() * 1e6)

    def update(self, f, a, b, ref):
        x = f / 1e6
        for c, (_, fn, _) in zip(self.curves, self.series):
            c.setData(x, fn(f, a, b))
        for c, (_, fn, _) in zip(self.refs, self.series):
            if ref is None:
                c.setData([], [])
            else:
                c.setData(ref[0] / 1e6, fn(*ref))

    def set_band(self, lo, hi):
        if self.band is not None:
            self.widget.removeItem(self.band)
            self.band = None
        if lo is not None:
            self.band = pg.LinearRegionItem((lo / 1e6, hi / 1e6), movable=False,
                                            brush=pg.mkBrush(255, 154, 31, 28), pen=pg.mkPen(None))
            self.band.setZValue(-10)
            self.widget.addItem(self.band)

    def set_marker(self, freq):
        self.marker.setVisible(freq is not None)
        if freq is not None:
            self.marker.setValue(freq / 1e6)


class Smith:
    def __init__(self, marker_moved):
        self.title = "Smith"
        w = pg.PlotWidget()
        w.setAspectLocked(True)
        w.hideAxis("bottom")
        w.hideAxis("left")
        w.setMouseEnabled(False, False)
        pen = pg.mkPen("#3a3a3a", width=1)
        t = np.linspace(0, 2 * np.pi, 361)
        w.plot(np.cos(t), np.sin(t), pen=pg.mkPen("#777", width=1.5))
        for r in (0.2, 0.5, 1, 2, 5):                       # constant resistance circles
            c, rad = r / (1 + r), 1 / (1 + r)
            w.plot(c + rad * np.cos(t), rad * np.sin(t), pen=pen)
        for x in (0.2, 0.5, 1, 2, 5):                       # constant reactance arcs
            for s in (1, -1):
                z = 1j * s * x + np.concatenate([np.linspace(0, 1, 200) ** 3 * 50])
                g = (z - 1) / (z + 1)
                w.plot(g.real, g.imag, pen=pen)
        w.plot([-1, 1], [0, 0], pen=pen)
        self.curve = w.plot([], [], pen=pg.mkPen(ORANGE, width=2))
        self.ref = w.plot([], [], pen=pg.mkPen(GREY, width=1, style=Qt.DashLine))
        self.dot = pg.ScatterPlotItem(size=10, brush=pg.mkBrush("#ffffff"), pen=pg.mkPen(ORANGE, width=2))
        w.addItem(self.dot)
        w.setRange(xRange=(-1.05, 1.05), yRange=(-1.05, 1.05))
        self.widget = w
        self.band = None

    def update(self, f, a, b, ref):
        self.curve.setData(a.real, a.imag)
        if ref is None:
            self.ref.setData([], [])
        else:
            self.ref.setData(ref[1].real, ref[1].imag)

    def set_band(self, lo, hi):
        pass

    def set_marker_point(self, g):
        self.dot.setData([] if g is None else [g.real], [] if g is None else [g.imag])


class MeasurePanel(QWidget):
    want_scan = Signal(int, int, int, bool)

    def __init__(self, settings):
        super().__init__()
        self.settings = settings
        self.data = None            # (f, s11, s21)
        self.ref = None
        self.marker_f = None
        self.running = False
        self.connected = False
        self.last_dir = settings.value("measure/dir", os.path.expanduser("~"))

        # ---------------- controls
        ctl = QVBoxLayout()
        g = QGroupBox("Sweep")
        fl = QFormLayout(g)
        self.band = QComboBox()
        self.band.addItem("Custom")
        for n, _, _ in rf.HAM_BANDS:
            self.band.addItem(n)
        self.band.currentTextChanged.connect(self._band_changed)
        fl.addRow("HAM band", self.band)
        self.start = QLineEdit(settings.value("measure/start", "1M"))
        self.stop = QLineEdit(settings.value("measure/stop", "30M"))
        for e in (self.start, self.stop):
            e.setToolTip("Hz, or with unit: 7.1M, 7100k, 145M, 1.2G")
            e.editingFinished.connect(self._range_edited)
        fl.addRow("Start", self.start)
        fl.addRow("Stop", self.stop)
        self.points = QSpinBox()
        self.points.setRange(11, 2001)
        self.points.setSingleStep(100)
        self.points.setValue(int(settings.value("measure/points", 201)))
        fl.addRow("Points", self.points)
        self.s21 = QCheckBox("Measure S21 (port 2)")
        self.s21.setChecked(settings.value("measure/s21", "false") == "true")
        fl.addRow(self.s21)
        row = QHBoxLayout()
        self.btn_single = QPushButton("Sweep")
        self.btn_single.setObjectName("accent")
        self.btn_single.clicked.connect(self.single)
        self.btn_cont = QPushButton("Continuous")
        self.btn_cont.setCheckable(True)
        self.btn_cont.toggled.connect(self._cont)
        row.addWidget(self.btn_single)
        row.addWidget(self.btn_cont)
        fl.addRow(row)
        self.progress = QProgressBar()
        self.progress.setTextVisible(False)
        self.progress.setMaximumHeight(6)
        fl.addRow(self.progress)
        ctl.addWidget(g)

        g = QGroupBox("Marker")
        ml = QVBoxLayout(g)
        self.readout = QLabel("–")
        self.readout.setTextInteractionFlags(Qt.TextSelectableByMouse)
        self.readout.setObjectName("readout")
        self.readout.setMinimumWidth(250)
        ml.addWidget(self.readout)
        row = QHBoxLayout()
        b = QPushButton("At min SWR")
        b.clicked.connect(self.marker_to_min)
        row.addWidget(b)
        b = QPushButton("Off")
        b.clicked.connect(lambda: self.set_marker(None))
        row.addWidget(b)
        ml.addLayout(row)
        ctl.addWidget(g)

        g = QGroupBox("Result")
        rl = QVBoxLayout(g)
        self.summary = QLabel("–")
        self.summary.setObjectName("readout")
        self.summary.setWordWrap(True)
        self.summary.setTextInteractionFlags(Qt.TextSelectableByMouse)
        rl.addWidget(self.summary)
        ctl.addWidget(g)

        g = QGroupBox("Data")
        dl = QVBoxLayout(g)
        row = QHBoxLayout()
        for txt, fn in (("Save…", self.save), ("Open…", self.open_file)):
            b = QPushButton(txt)
            b.clicked.connect(fn)
            row.addWidget(b)
        dl.addLayout(row)
        row = QHBoxLayout()
        b = QPushButton("Keep as reference")
        b.setToolTip("Show the current trace in grey to compare with new sweeps")
        b.clicked.connect(self.keep_ref)
        row.addWidget(b)
        b = QPushButton("Clear")
        b.clicked.connect(self.clear_ref)
        row.addWidget(b)
        dl.addLayout(row)
        b = QPushButton("Save chart as PNG…")
        b.clicked.connect(self.save_chart)
        dl.addWidget(b)
        ctl.addWidget(g)
        ctl.addStretch(1)

        # ---------------- charts
        self.charts = [
            Chart("SWR", "SWR", [("SWR", lambda f, a, b: rf.swr(a), ORANGE)], self.set_marker),
            Chart("Return loss", "dB", [("Return loss", lambda f, a, b: rf.return_loss(a), ORANGE)], self.set_marker),
            Chart("R + jX", "Ω", [("R", lambda f, a, b: rf.impedance(a).real, ORANGE),
                                 ("X", lambda f, a, b: rf.impedance(a).imag, CYAN)], self.set_marker),
            Chart("|Z|", "Ω", [("|Z|", lambda f, a, b: np.abs(rf.impedance(a)), ORANGE)], self.set_marker),
            Chart("Phase", "°", [("Phase S11", lambda f, a, b: rf.phase(a), ORANGE)], self.set_marker),
            Smith(self.set_marker),
            Chart("S21", "dB", [("S21 gain", lambda f, a, b: rf.gain_db(b), ORANGE)], self.set_marker),
        ]
        self.tabs = QTabWidget()
        for c in self.charts:
            self.tabs.addTab(c.widget, c.title)
        self.tabs.setCurrentIndex(int(settings.value("measure/tab", 0)))
        self.tabs.currentChanged.connect(lambda i: self.settings.setValue("measure/tab", i))

        lay = QHBoxLayout(self)
        lay.addWidget(self.tabs, 1)
        w = QWidget()
        w.setLayout(ctl)
        sc = QScrollArea()
        sc.setWidget(w)
        sc.setWidgetResizable(True)
        sc.setFrameShape(QScrollArea.NoFrame)
        sc.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        sc.setFixedWidth(305)
        lay.addWidget(sc)
        self.set_connected(False)
        b = settings.value("measure/band", "Custom")
        if b != "Custom":
            self.band.setCurrentText(b)

    # ------------------------------------------------------------------ sweep
    def set_connected(self, on):
        self.connected = on
        self.btn_single.setEnabled(on and not self.running)
        self.btn_cont.setEnabled(on)
        if not on:
            self.btn_cont.setChecked(False)
            self.running = False
            self.progress.setValue(0)

    def _band_changed(self, name):
        self.settings.setValue("measure/band", name)
        if name == "Custom":
            for c in self.charts:
                c.set_band(None, None)
            return
        lo, hi = rf.band_range(name)
        self.start.setText(rf.fmt_freq(lo).replace(" ", ""))
        self.stop.setText(rf.fmt_freq(hi).replace(" ", ""))
        for n, blo, bhi in rf.HAM_BANDS:
            if n == name:
                for c in self.charts:
                    c.set_band(blo, bhi)

    def _range_edited(self):
        if self.band.currentText() != "Custom":
            try:
                if (self._parse(self.start), self._parse(self.stop)) != rf.band_range(self.band.currentText()):
                    self.band.setCurrentText("Custom")
            except ValueError:
                pass

    @staticmethod
    def _parse(edit):
        return rf.parse_freq(edit.text())

    def _range(self):
        try:
            a, b = self._parse(self.start), self._parse(self.stop)
        except ValueError:
            QMessageBox.warning(self, "Sweep", "Start/stop frequency not understood.\nExamples: 7.1M  7100k  145M")
            return None
        if not (1000 <= a < b <= 6_000_000_000):
            QMessageBox.warning(self, "Sweep", "Start must be lower than stop.")
            return None
        self.settings.setValue("measure/start", self.start.text())
        self.settings.setValue("measure/stop", self.stop.text())
        self.settings.setValue("measure/points", self.points.value())
        self.settings.setValue("measure/s21", "true" if self.s21.isChecked() else "false")
        return a, b

    def single(self):
        r = self._range()
        if r is None or self.running or not self.connected:
            if r is None:
                self.btn_cont.setChecked(False)
            return
        self.running = True
        self.btn_single.setEnabled(False)
        self.progress.setValue(0)
        self.want_scan.emit(r[0], r[1], self.points.value(), self.s21.isChecked())

    def _cont(self, on):
        if on:
            self.single()

    def on_progress(self, p):
        self.progress.setValue(int(p * 100))

    def on_scanned(self, f, a, b):
        self.running = False
        self.btn_single.setEnabled(self.connected)
        self.show_data(f, a, b)
        if self.btn_cont.isChecked():
            self.single()

    def on_failed(self, msg):
        self.running = False
        self.btn_single.setEnabled(self.connected)
        self.btn_cont.setChecked(False)
        self.window().statusBar().showMessage("Sweep failed: " + msg, 8000)

    # ------------------------------------------------------------------ display
    def show_data(self, f, a, b):
        first = self.data is None
        self.data = (f, a, b)
        for c in self.charts:
            c.update(f, a, b, self.ref)
        swr_chart = self.charts[0].widget
        s = rf.swr(a)
        top = float(min(max(np.nanmax(s), 2), 10)) if len(s) else 10
        swr_chart.setYRange(1, top, padding=0.02)
        for c in self.charts:
            if isinstance(c, Chart):
                c.widget.setXRange(f[0] / 1e6, f[-1] / 1e6, padding=0)
                if c is not self.charts[0]:
                    c.widget.enableAutoRange(axis="y")
        if first or self.marker_f is None or not (f[0] <= self.marker_f <= f[-1]):
            self.marker_to_min()
        else:
            self.set_marker(self.marker_f)
        self._summary()

    def marker_to_min(self):
        if self.data is not None:
            f, a, _ = self.data
            self.set_marker(f[rf.resonance(f, a)])

    def set_marker(self, freq):
        if self.data is None:
            freq = None
        if freq is not None:
            f = self.data[0]
            i = int(np.argmin(np.abs(f - freq)))
            freq = f[i]
        self.marker_f = freq
        for c in self.charts:
            if isinstance(c, Chart):
                c.set_marker(freq)
        if freq is None:
            self.charts[5].set_marker_point(None)
            self.readout.setText("–")
            return
        f, a, b = self.data
        g, t = a[i], b[i]
        z = rf.impedance(g)
        lc = rf.reactance_part(z.imag, f[i])
        lines = [
            ("Frequency", rf.fmt_freq(f[i])),
            ("SWR", f"{rf.swr(g):.3f}"),
            ("Return loss", f"{rf.return_loss(g):.2f} dB"),
            ("Z", f"{z.real:.2f} {'+' if z.imag >= 0 else '−'} j{abs(z.imag):.2f} Ω"),
            ("|Z|", f"{abs(z):.2f} Ω"),
            ("L / C" if z.imag else "", lc),
            ("Phase", f"{rf.phase(g):.1f}°"),
            ("|Γ|", f"{abs(g):.4f}"),
        ]
        if np.any(b):
            lines.append(("S21", f"{rf.gain_db(t):.2f} dB  {np.degrees(np.angle(t)):.1f}°"))
        self.readout.setText("<table>" + "".join(
            f"<tr><td style='color:#999;padding-right:10px'>{k}</td><td><b>{v}</b></td></tr>" for k, v in lines if k) +
            "</table>")
        self.charts[5].set_marker_point(g)

    def _summary(self):
        f, a, _ = self.data
        i = rf.resonance(f, a)
        out = [f"Minimum SWR <b>{rf.swr(a[i]):.2f}</b> at <b>{rf.fmt_freq(f[i])}</b>"]
        bw = rf.bandwidth(f, a, 2.0)
        if bw:
            out.append(f"SWR &lt; 2: {rf.fmt_freq(bw[0])} … {rf.fmt_freq(bw[1])} ({rf.fmt_si(bw[1] - bw[0], 'Hz', 3)})")
        hint = rf.antenna_hint(self.band.currentText(), f, a)
        if hint:
            text, ok = hint
            out.append(f"<span style='color:{'#7ddc6a' if ok else '#ff9a1f'}'><b>Antenna: {text}</b></span>")
        out.append(f"<span style='color:#888'>{len(f)} points, {time.strftime('%H:%M:%S')}</span>")
        self.summary.setText("<br>".join(out))

    # ------------------------------------------------------------------ reference / files
    def keep_ref(self):
        if self.data is not None:
            self.ref = self.data
            self.show_data(*self.data)

    def clear_ref(self):
        self.ref = None
        if self.data is not None:
            self.show_data(*self.data)

    def save(self):
        if self.data is None:
            QMessageBox.information(self, "Save", "Nothing measured yet.")
            return
        name = os.path.join(self.last_dir, time.strftime("EasyVNA_%Y%m%d_%H%M%S"))
        path, flt = QFileDialog.getSaveFileName(
            self, "Save measurement", name,
            "Touchstone S1P (*.s1p);;Touchstone S2P (*.s2p);;CSV for spreadsheets (*.csv)")
        if not path:
            return
        ext = {"S1P": ".s1p", "S2P": ".s2p", "CSV": ".csv"}[flt.split()[1] if flt.startswith("Touch") else "CSV"]
        if not path.lower().endswith(ext):
            path += ext
        f, a, b = self.data
        if ext == ".s1p":
            rf.write_s1p(path, f, a)
        elif ext == ".s2p":
            rf.write_s2p(path, f, a, b)
        else:
            rf.write_csv(path, f, a, b)
        self._remember_dir(path)
        self.window().statusBar().showMessage("Saved " + path, 6000)

    def open_file(self):
        path, _ = QFileDialog.getOpenFileName(self, "Open measurement", self.last_dir,
                                              "Touchstone (*.s1p *.s2p);;All files (*)")
        if not path:
            return
        try:
            f, a, b = rf.read_touchstone(path)
        except Exception as e:
            QMessageBox.warning(self, "Open", f"Could not read the file:\n{e}")
            return
        self._remember_dir(path)
        self.band.setCurrentText("Custom")
        self.start.setText(rf.fmt_freq(f[0]).replace(" ", ""))
        self.stop.setText(rf.fmt_freq(f[-1]).replace(" ", ""))
        self.show_data(f, a, b)
        self.window().statusBar().showMessage("Opened " + path, 6000)

    def save_chart(self):
        from pyqtgraph.exporters import ImageExporter
        c = self.charts[self.tabs.currentIndex()]
        name = os.path.join(self.last_dir, time.strftime(f"EasyVNA_{c.title.replace(' ', '').replace('|', '').replace('+', '')}_%Y%m%d_%H%M%S.png"))
        path, _ = QFileDialog.getSaveFileName(self, "Save chart", name, "PNG (*.png)")
        if path:
            ex = ImageExporter(c.widget.getPlotItem())
            ex.parameters()["width"] = 1600
            ex.export(path)
            self._remember_dir(path)

    def _remember_dir(self, path):
        self.last_dir = os.path.dirname(path)
        self.settings.setValue("measure/dir", self.last_dir)
