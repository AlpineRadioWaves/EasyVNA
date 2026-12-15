"""Device access in its own thread, so the window never freezes."""
from __future__ import annotations

from PySide6.QtCore import QObject, Signal, Slot

import logging

from .device import DeviceError, NanoVNA

log = logging.getLogger("easyvna")


class Worker(QObject):
    opened = Signal(object)            # DeviceInfo
    closed = Signal(str)               # reason ("" = by user)
    frame = Signal(object)             # numpy RGB image
    frame_failed = Signal(str)
    scanned = Signal(object, object, object)
    scan_failed = Signal(str)
    progress = Signal(float)
    message = Signal(str)

    def __init__(self):
        super().__init__()
        self.dev: NanoVNA | None = None

    def _lost(self, err: Exception):
        """Connection errors close the port; the user can connect again."""
        log.error("connection lost: %r", err)
        if self.dev is not None:
            self.dev.close()
            self.dev = None
            self.closed.emit(str(err))

    @Slot(str)
    def open(self, port: str):
        self.close_quiet()
        try:
            if port == "demo":
                from .demo_device import DemoLink
                dev = NanoVNA("demo", DemoLink())
            else:
                dev = NanoVNA(port)
            info = dev.open()
        except Exception as e:  # serial errors are not DeviceError
            try:
                dev.close()
            except Exception:
                pass
            log.error("open %s: %r", port, e)
            self.closed.emit(f"{port}: {e}")
            return
        self.dev = dev
        self.opened.emit(info)

    def close_quiet(self):
        if self.dev is not None:
            self.dev.close()
            self.dev = None

    @Slot()
    def close(self):
        self.close_quiet()
        self.closed.emit("")

    @Slot()
    def capture(self):
        if self.dev is None:
            return
        try:
            self.frame.emit(self.dev.capture())
        except DeviceError as e:
            log.warning("screen: %s", e)
            self.message.emit("Screen: " + str(e))
            # one lost frame is no reason to give up: resync and report
            try:
                self.dev._sync()
                self.frame_failed.emit(str(e))
            except Exception as e2:
                self._lost(e2)
        except Exception as e:
            self._lost(e)

    @Slot(int, int, int)
    def tap(self, x, y, ms):
        self._call(lambda: self.dev.tap(x, y, ms))

    @Slot(str)
    def key(self, name):
        self._call(lambda: self.dev.key(name))

    def _call(self, fn):
        if self.dev is None:
            return
        try:
            fn()
        except DeviceError as e:
            self.message.emit(str(e))
        except Exception as e:
            self._lost(e)

    @Slot(int, int, int, bool)
    def scan(self, start, stop, points, s21):
        if self.dev is None:
            self.scan_failed.emit("not connected")
            return
        try:
            f, a, b = self.dev.scan(start, stop, points, s21, progress=self.progress.emit)
            self.scanned.emit(f, a, b)
        except DeviceError as e:
            try:
                self.dev._sync()
            except Exception:
                pass
            log.warning("scan: %s", e)
            self.scan_failed.emit(str(e))
        except Exception as e:
            self.scan_failed.emit(str(e))
            self._lost(e)
