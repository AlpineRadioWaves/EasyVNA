"""Device access in its own (plain Python) thread, so the window never freezes.

The GUI calls the methods below; they only put a job into a queue. One background thread
works through the jobs one after the other and reports with Qt signals. Signals emitted from
a Python thread reach the GUI as queued calls in the GUI thread. No Qt event loop or timer
runs in the background thread.
"""
from __future__ import annotations

import logging
import queue
import threading

from PySide6.QtCore import QObject, Signal

from .device import DeviceError, NanoVNA

log = logging.getLogger("easyvna")


class Worker(QObject):
    opened = Signal(object)            # DeviceInfo
    closed = Signal(str)               # reason ("" = by user)
    frame = Signal(object)             # numpy RGB image or None (unchanged)
    frame_failed = Signal(str)
    scanned = Signal(object, object, object)
    scan_failed = Signal(str)
    progress = Signal(float)
    message = Signal(str)

    def __init__(self):
        super().__init__()
        self.dev: NanoVNA | None = None
        self._jobs: queue.Queue = queue.Queue()
        self._thread = threading.Thread(target=self._run, name="easyvna-device", daemon=True)
        self._thread.start()

    # ------------------------------------------------------------ called by the GUI
    def open(self, port: str):
        self._jobs.put(("open", port))

    def close(self):
        self._jobs.put(("close",))

    def capture(self):
        self._jobs.put(("capture",))

    def tap(self, x, y, ms):
        self._jobs.put(("tap", x, y, ms))

    def key(self, name):
        self._jobs.put(("key", name))

    def scan(self, start, stop, points, s21):
        self._jobs.put(("scan", start, stop, points, s21))

    def stop(self):
        """End the thread (program exit)."""
        self._jobs.put(("quit",))
        self._thread.join(timeout=3)

    # ------------------------------------------------------------ background thread
    def _run(self):
        while True:
            job = self._jobs.get()
            name, args = job[0], job[1:]
            if name == "quit":
                self._close_quiet()
                return
            try:
                getattr(self, "_do_" + name)(*args)
            except Exception as e:                       # never let the thread die
                log.exception("job %s", name)
                self._lost(e)

    def _lost(self, err: Exception):
        """Connection errors close the port; the user can connect again."""
        log.error("connection lost: %r", err)
        if self.dev is not None:
            self._close_quiet()
            self.closed.emit(str(err))

    def _close_quiet(self):
        if self.dev is not None:
            try:
                self.dev.close()
            except Exception:
                pass
            self.dev = None

    def _do_open(self, port):
        self._close_quiet()
        dev = None
        try:
            if port == "demo":
                from .demo_device import DemoLink
                dev = NanoVNA("demo", DemoLink())
            else:
                dev = NanoVNA(port)
            info = dev.open()
        except Exception as e:  # serial errors are not DeviceError
            log.error("open %s: %r", port, e)
            if dev is not None:
                try:
                    dev.close()
                except Exception:
                    pass
            self.closed.emit(f"{port}: {e}")
            return
        self.dev = dev
        self.opened.emit(info)

    def _do_close(self):
        self._close_quiet()
        self.closed.emit("")

    def _do_capture(self):
        if self.dev is None:
            return
        try:
            self.frame.emit(self.dev.capture())
        except DeviceError as e:
            # one lost picture is no reason to give up: resync and go on
            log.warning("screen: %s", e)
            self.message.emit("Screen: " + str(e))
            try:
                self.dev._sync()
                self.frame_failed.emit(str(e))
            except Exception as e2:
                self._lost(e2)

    def _do_tap(self, x, y, ms):
        self._call(lambda: self.dev.tap(x, y, ms))

    def _do_key(self, name):
        self._call(lambda: self.dev.key(name))

    def _call(self, fn):
        if self.dev is None:
            return
        try:
            fn()
        except DeviceError as e:
            log.warning("%s", e)
            self.message.emit(str(e))

    def _do_scan(self, start, stop, points, s21):
        if self.dev is None:
            self.scan_failed.emit("not connected")
            return
        try:
            f, a, b = self.dev.scan(start, stop, points, s21, progress=self.progress.emit)
            self.scanned.emit(f, a, b)
        except DeviceError as e:
            log.warning("scan: %s", e)
            try:
                self.dev._sync()
            except Exception:
                pass
            self.scan_failed.emit(str(e))
