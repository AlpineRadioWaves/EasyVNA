"""Screen mirror: live picture of the NanoVNA display, operated with the mouse."""
from __future__ import annotations

import time

import numpy as np
from PySide6.QtCore import QPoint, QRect, Qt, QTimer, Signal
from PySide6.QtGui import QColor, QGuiApplication, QImage, QPainter, QPen
from PySide6.QtWidgets import (QCheckBox, QComboBox, QFileDialog, QGridLayout, QGroupBox, QHBoxLayout,
                               QLabel, QPushButton, QSizePolicy, QVBoxLayout, QWidget)

ORANGE = QColor("#ff9a1f")


class ScreenView(QWidget):
    """Shows the screen with an integer zoom; mouse press/release becomes a tap."""
    tapped = Signal(int, int, int)       # x, y in device pixels, hold time ms
    wheel_key = Signal(str)

    def __init__(self):
        super().__init__()
        self.image: QImage | None = None
        self.zoom = 2
        self.size_dev = (240, 320)
        self._press = None
        self._mark = None                 # (QPoint, time) feedback ring
        self.remote = False
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)
        self.setMouseTracking(True)
        self.setFocusPolicy(Qt.StrongFocus)
        self._ring = QTimer(self, interval=40, timeout=self.update)

    def set_frame(self, rgb: np.ndarray):
        h, w, _ = rgb.shape
        self._rgb = np.ascontiguousarray(rgb)
        self.image = QImage(self._rgb.data, w, h, 3 * w, QImage.Format_RGB888)
        if (w, h) != self.size_dev:
            self.size_dev = (w, h)
            self.updateGeometry()
        self.update()

    def set_zoom(self, z: int):
        self.zoom = z
        self.updateGeometry()
        self.update()

    def sizeHint(self):
        from PySide6.QtCore import QSize
        return QSize(self.size_dev[0] * self.zoom + 20, self.size_dev[1] * self.zoom + 20)

    def minimumSizeHint(self):
        return self.sizeHint()

    def _rect(self) -> QRect:
        w, h = self.size_dev[0] * self.zoom, self.size_dev[1] * self.zoom
        return QRect((self.width() - w) // 2, (self.height() - h) // 2, w, h)

    def paintEvent(self, ev):
        p = QPainter(self)
        p.fillRect(self.rect(), QColor("#1a1a1a"))
        r = self._rect()
        p.setPen(QPen(QColor("#444"), 6))
        p.drawRoundedRect(r.adjusted(-6, -6, 6, 6), 8, 8)
        if self.image is not None:
            p.drawImage(r, self.image)       # no smoothing: crisp pixels
        else:
            p.fillRect(r, Qt.black)
            p.setPen(QColor("#888"))
            p.drawText(r, Qt.AlignCenter, "no picture\nconnect a NanoVNA")
        if self._press is not None:
            held = time.monotonic() - self._press[1]
            p.setPen(QPen(ORANGE, 3))
            rad = 10 + min(held, 2.0) * 8
            p.drawEllipse(self._press[0], rad, rad)
            if held >= 2.0:
                p.drawText(self._press[0] + QPoint(16, -16), "hold")
        elif self._mark is not None:
            age = time.monotonic() - self._mark[1]
            if age < 0.4:
                c = QColor(ORANGE)
                c.setAlphaF(1 - age / 0.4)
                p.setPen(QPen(c, 3))
                p.drawEllipse(self._mark[0], 10 + age * 40, 10 + age * 40)
            else:
                self._mark = None
                self._ring.stop()

    def _to_dev(self, pos):
        r = self._rect()
        if not r.contains(pos):
            return None
        return (pos.x() - r.x()) // self.zoom, (pos.y() - r.y()) // self.zoom

    def mousePressEvent(self, ev):
        if ev.button() == Qt.LeftButton and self.remote and self._to_dev(ev.position().toPoint()):
            self._press = (ev.position().toPoint(), time.monotonic())
            self._ring.start()

    def mouseReleaseEvent(self, ev):
        if ev.button() != Qt.LeftButton or self._press is None:
            return
        pos, t0 = self._press
        self._press = None
        d = self._to_dev(pos)
        if d:
            ms = int((time.monotonic() - t0) * 1000)
            self.tapped.emit(d[0], d[1], max(60, min(ms, 6000)))
            self._mark = (pos, time.monotonic())

    def wheelEvent(self, ev):
        if self.remote:
            self.wheel_key.emit("plus" if ev.angleDelta().y() > 0 else "minus")


class MirrorPanel(QWidget):
    want_frame = Signal()
    tap = Signal(int, int, int)
    key = Signal(str)

    KEYS = {Qt.Key_Left: "left", Qt.Key_Right: "right", Qt.Key_Plus: "plus", Qt.Key_Up: "plus",
            Qt.Key_Minus: "minus", Qt.Key_Down: "minus", Qt.Key_Return: "ok", Qt.Key_Enter: "ok",
            Qt.Key_Space: "ok", Qt.Key_Escape: "back", Qt.Key_Backspace: "back"}

    def __init__(self, settings):
        super().__init__()
        self.settings = settings
        self.view = ScreenView()
        self.view.tapped.connect(self.tap)
        self.view.wheel_key.connect(self.key)
        self.connected = False
        self.waiting = False
        self.frames = []

        side = QVBoxLayout()
        g = QGroupBox("Screen")
        gl = QVBoxLayout(g)
        self.live = QCheckBox("Live")
        self.live.setChecked(True)
        self.live.toggled.connect(self._live_changed)
        gl.addWidget(self.live)
        row = QHBoxLayout()
        row.addWidget(QLabel("Zoom"))
        self.zoom = QComboBox()
        self.zoom.addItems(["1x", "2x", "3x", "4x"])
        self.zoom.setCurrentIndex(int(settings.value("mirror/zoom", 1)))
        self.zoom.currentIndexChanged.connect(self._zoom_changed)
        row.addWidget(self.zoom)
        gl.addLayout(row)
        self.fps = QLabel("–")
        self.fps.setObjectName("dim")
        gl.addWidget(self.fps)
        b = QPushButton("Save PNG…")
        b.clicked.connect(self.save_png)
        gl.addWidget(b)
        b = QPushButton("Copy")
        b.setToolTip("Copy the screen to the clipboard")
        b.clicked.connect(self.copy)
        gl.addWidget(b)
        side.addWidget(g)

        self.keys = QGroupBox("Stick keys")
        kl = QGridLayout(self.keys)
        for i, (txt, k, r, c) in enumerate([("◀", "left", 0, 0), ("OK", "ok", 0, 1), ("▶", "right", 0, 2),
                                            ("−", "minus", 1, 0), ("BACK", "back", 1, 1), ("+", "plus", 1, 2)]):
            b = QPushButton(txt)
            b.setMinimumWidth(52)
            b.clicked.connect(lambda _=False, k=k: self.key.emit(k))
            kl.addWidget(b, r, c)
        hint = QLabel("Click = tap, hold = press and hold\nwheel = + / −, keyboard: arrows,\nEnter = OK, Esc = BACK")
        hint.setObjectName("dim")
        kl.addWidget(hint, 2, 0, 1, 3)
        side.addWidget(self.keys)
        side.addStretch(1)

        lay = QHBoxLayout(self)
        lay.addWidget(self.view, 1)
        lay.addLayout(side)

        # one request at a time; pauses leave the NanoVNA time to measure and to react
        self.timer = QTimer(self, singleShot=True, timeout=self._tick)
        self._zoom_changed(self.zoom.currentIndex())
        self.set_remote(False)

    # ------------------------------------------------------------------
    def set_connected(self, on: bool, remote: bool = False):
        self.connected = on
        self.waiting = False
        self.set_remote(on and remote)
        if on and self.live.isChecked():
            self.timer.start(300)
        else:
            self.timer.stop()

    def set_remote(self, on: bool):
        self.view.remote = on
        self.keys.setEnabled(on)
        self.view.setCursor(Qt.PointingHandCursor if on else Qt.ArrowCursor)

    def _live_changed(self, on):
        if on and self.connected:
            self.timer.start(50)
        else:
            self.timer.stop()

    def _zoom_changed(self, i):
        self.settings.setValue("mirror/zoom", i)
        self.view.set_zoom(i + 1)

    def _tick(self):
        if not (self.connected and self.live.isChecked()):
            return
        if self.waiting:
            return
        if not self.isVisible():
            self.timer.start(500)
            return
        self.waiting = True
        self.want_frame.emit()

    def _next(self, ms):
        if self.connected and self.live.isChecked():
            self.timer.start(ms)

    def on_frame(self, rgb):
        self.waiting = False
        if rgb is None:                 # screen unchanged
            self._next(150)
            return
        self._next(350)
        self.view.set_frame(rgb)
        now = time.monotonic()
        self.frames = [t for t in self.frames if now - t < 2] + [now]
        if len(self.frames) > 1:
            self.fps.setText(f"{(len(self.frames) - 1) / (self.frames[-1] - self.frames[0]):.1f} pictures/s")

    def on_frame_failed(self, _msg):
        self.waiting = False
        self._next(1000)

    def keyPressEvent(self, ev):
        k = self.KEYS.get(ev.key())
        if k and self.view.remote:
            self.key.emit(k)
        else:
            super().keyPressEvent(ev)

    def _scaled(self):
        img = self.view.image
        if img is None:
            return None
        return img.scaled(img.width() * self.view.zoom, img.height() * self.view.zoom,
                          Qt.IgnoreAspectRatio, Qt.FastTransformation)

    def save_png(self):
        img = self._scaled()
        if img is None:
            return
        name = time.strftime("EasyVNA_%Y%m%d_%H%M%S.png")
        path, _ = QFileDialog.getSaveFileName(self, "Save screen", name, "PNG (*.png)")
        if path:
            img.save(path)

    def copy(self):
        img = self._scaled()
        if img is not None:
            QGuiApplication.clipboard().setImage(img)
