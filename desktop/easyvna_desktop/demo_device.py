"""Simulated EasyVNA on a virtual serial line: try the app without hardware (--demo)."""
from __future__ import annotations

import os
import threading
import time

import numpy as np

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "demo")
W, H = 240, 320

PAGES = ["menu_swr", "menu_tools", "menu_cable", "menu_extra", "menu_setup"]
TILES = {
    "menu_swr": ["single_1", "multi", "ham", "free"],
    "menu_tools": ["bound", "tdr", "rx", "rloss"],
    "menu_cable": ["stubt", "clen", "cimp", "closs"],
    "menu_extra": ["smith", "s21", "zabs", "phase"],
    "menu_setup": ["calib_1", "memory", "config", "info"],
}


def _load(name):
    """PNG -> RGB565 big endian bytes (uses Qt, which the app needs anyway)."""
    from PySide6.QtGui import QImage
    img = QImage(os.path.join(HERE, name + ".png")).convertToFormat(QImage.Format_RGB888)
    if img.isNull():
        a = np.zeros((H, W, 3), np.uint8)
    else:
        a = np.frombuffer(img.constBits(), np.uint8, img.sizeInBytes()).reshape(H, img.bytesPerLine())[:, :W * 3]
        a = a.reshape(H, W, 3)
    r, g, b = (a[..., 0].astype(np.uint16) >> 3), (a[..., 1].astype(np.uint16) >> 2), (a[..., 2].astype(np.uint16) >> 3)
    return ((r << 11) | (g << 5) | b).astype(">u2").tobytes()


def antenna(f):
    """S11 of a 40 m dipole a little too long, with a second resonance near 21 MHz."""
    def res(f0, q, r):
        x = q * (f / f0 - f0 / f)
        return r + 1j * 50 * x
    z = np.where(f > 14e6, res(21.3e6, 14, 95), res(6.96e6, 9, 58))
    g = (z - 50) / (z + 50)
    return g * np.exp(-1j * 2 * np.pi * f * 2e-10)


class DemoLink:
    """Serial-like object speaking the NanoVNA shell protocol."""

    def __init__(self):
        self._out = bytearray()
        self._in = bytearray()
        self._lock = threading.Lock()
        self._cache = {}
        self._screen = "splash"
        self.frame = 1
        self.page = 0
        self.sweep = (50_000, 450_000_000, 101)
        self.timeout = 0.5
        self._boot = time.monotonic()

    @property
    def screen(self):
        return self._screen

    @screen.setter
    def screen(self, v):
        if v != self._screen:
            self._screen = v
            self.frame = (self.frame + 1) & 0xFFFF

    # serial API --------------------------------------------------------
    @property
    def in_waiting(self):
        return len(self._out)

    def read(self, n=1):
        end = time.monotonic() + self.timeout
        while not self._out and time.monotonic() < end:
            time.sleep(0.002)
        with self._lock:
            data = bytes(self._out[:n])
            del self._out[:n]
        return data

    def write(self, data):
        for c in data:
            if c == 13:
                line = self._in.decode("ascii", "replace")
                self._in.clear()
                self._reply(line.strip())
            else:
                self._in.append(c)
        return len(data)

    def reset_input_buffer(self):
        with self._lock:
            self._out.clear()

    def close(self):
        pass

    # shell -------------------------------------------------------------
    def _emit(self, b):
        with self._lock:
            self._out += b

    def _reply(self, line):
        self._emit(line.encode() + b"\r\n")
        argv = line.split()
        out = b""
        if argv:
            cmd, args = argv[0], argv[1:]
            if self.screen == "splash" and time.monotonic() - self._boot > 3:
                self.screen = PAGES[0]
            out = getattr(self, "c_" + cmd, self.c_unknown)(cmd, args)
        self._emit(out + b"ch> ")

    def c_unknown(self, cmd, args):
        return f"{cmd}?\r\n".encode()

    def c_version(self, cmd, args):
        return b"1.2.40-EasyVNA-demo\r\n"

    def c_info(self, cmd, args):
        return b"Board: NanoVNA-H (demo)\r\n"

    def c_easy(self, cmd, args):
        return f"EasyVNA 0.6.1 {W} {H}\r\n".encode()

    def c_capture(self, cmd, args):
        if self.screen not in self._cache:
            self._cache[self.screen] = _load(self.screen)
        return self._cache[self.screen]

    def c_ecap(self, cmd, args):
        if args and int(args[0]) == self.frame:
            return f"{self.frame} 0\r\n".encode()
        raw = self.c_capture(cmd, args)
        px = [raw[i:i + 2] for i in range(0, len(raw), 2)]
        out = bytearray(f"{self.frame} 1\r\n".encode())
        for row in range(0, len(px), 2 * W):            # like the firmware: per 2 rows
            p, i, n = px[row:row + 2 * W], 0, 2 * W
            while i < n:
                r = 1
                while i + r < n and r < 128 and p[i + r] == p[i]:
                    r += 1
                if r >= 2:
                    out += bytes([0x80 | (r - 1)]) + p[i]
                    i += r
                    continue
                k = 1
                while i + k < n and k < 128 and not (i + k + 1 < n and p[i + k] == p[i + k + 1]):
                    k += 1
                out += bytes([k - 1]) + b"".join(p[i:i + k])
                i += k
        return bytes(out)

    def c_etap(self, cmd, args):
        x, y = int(args[0]), int(args[1])
        if self.screen == "splash":
            self.screen = PAGES[self.page]
        elif self.screen in PAGES:
            if y >= 270:
                if x < 60:
                    self.page = (self.page - 1) % len(PAGES)
                elif x > 180:
                    self.page = (self.page + 1) % len(PAGES)
                self.screen = PAGES[self.page]
            elif 26 <= y < 270:
                self.screen = TILES[PAGES[self.page]][(y >= 148) * 2 + (x >= 120)]
        elif y >= 270 and x < 80:                     # BACK button
            self.screen = PAGES[self.page]
        return b""

    def c_ekey(self, cmd, args):
        if args and args[0] == "back":
            self.screen = PAGES[self.page]
        elif args and args[0] in ("left", "right") and self.screen in PAGES:
            self.page = (self.page + (1 if args[0] == "right" else -1)) % len(PAGES)
            self.screen = PAGES[self.page]
        return b""

    def c_sweep(self, cmd, args):
        if len(args) >= 2:
            self.sweep = (int(args[0]), int(args[1]), int(args[2]) if len(args) > 2 else self.sweep[2])
            return b""
        return f"{self.sweep[0]} {self.sweep[1]} {self.sweep[2]}\r\n".encode()

    def c_resume(self, cmd, args):
        return b""

    def c_pause(self, cmd, args):
        return b""

    def c_scan(self, cmd, args):
        start, stop, n = int(args[0]), int(args[1]), int(args[2])
        mask = int(args[3]) if len(args) > 3 else 0
        f = np.linspace(start, stop, n).round()
        g = antenna(f)
        rng = np.random.default_rng(int(start) % 1000)
        g = g + (rng.normal(0, 0.002, n) + 1j * rng.normal(0, 0.002, n))
        s21 = 1 / (1 + 1j * f / 30e6) * 0.9            # a low pass filter on port 2
        time.sleep(0.02 * n / 101)
        lines = []
        for i in range(n):
            p = []
            if mask & 1:
                p.append(f"{int(f[i])}")
            if mask & 2:
                p.append(f"{g[i].real:.6f} {g[i].imag:.6f}")
            if mask & 4:
                p.append(f"{s21[i].real:.6f} {s21[i].imag:.6f}")
            lines.append(" ".join(p) + " \r\n")
        return "".join(lines).encode()
