"""Serial protocol of NanoVNA-D / EasyVNA (USB CDC, shell prompt "ch> ")."""
from __future__ import annotations

import logging
import re
import time
from dataclasses import dataclass

import numpy as np

try:
    import serial
    import serial.tools.list_ports
except ImportError:  # pragma: no cover - checked at start
    serial = None

log = logging.getLogger("easyvna")
PROMPT = b"ch> "
VID, PID = 0x0483, 0x5740           # STM32 virtual COM port of the NanoVNA
SEGMENT = 101                       # points per scan command (works on every model)


@dataclass
class DeviceInfo:
    port: str = ""
    easy: bool = False              # EasyVNA firmware (portrait, remote control)
    version: str = ""
    board: str = ""
    ecap: bool = False              # packed screen, only when changed (0.6.1+)
    width: int = 320                # size of the screen as the user sees it
    height: int = 240

    @property
    def title(self) -> str:
        if self.easy:
            return f"EasyVNA {self.version} ({self.board or 'NanoVNA'})"
        return self.version or self.board or "NanoVNA"


def list_ports() -> list[tuple[str, str]]:
    """(device, description) of all serial ports, NanoVNA ports first."""
    if serial is None:
        return []
    ports = []
    for p in serial.tools.list_ports.comports():
        is_vna = p.vid == VID and p.pid == PID
        ports.append((not is_vna, p.device, (p.description or p.device) + ("  [NanoVNA]" if is_vna else "")))
    ports.sort()
    return [(d, t) for _, d, t in ports]


class DeviceError(Exception):
    pass


class NanoVNA:
    def __init__(self, port: str = "", link=None):
        """port: serial device name; link: object with serial-like API (for the demo device)."""
        self.port = port
        self.link = link
        self.info = DeviceInfo(port=port)
        self._buf = bytearray()
        self._frame = None

    # ---------------------------------------------------------------- link
    def open(self) -> DeviceInfo:
        if self.link is None:
            if serial is None:
                raise DeviceError("pyserial is not installed")
            self.link = serial.Serial(self.port, 115200, timeout=0.5, write_timeout=2)
        self._sync()
        self.info = self._identify()
        log.info("connected %s", self.info)
        return self.info

    def close(self):
        if self.link is not None:
            try:
                self.link.close()
            finally:
                self.link = None

    def _drain(self, quiet: float = 0.3, limit: float = 15.0):
        """Read and drop everything until the line is quiet. Also frees a device that is
        still sending data from an earlier, interrupted command."""
        end = time.monotonic() + limit
        last = time.monotonic()
        while time.monotonic() < end and time.monotonic() - last < quiet:
            if self.link.read(max(1, self.link.in_waiting)):
                last = time.monotonic()
        self._buf = bytearray()

    def _sync(self):
        """Bring the shell into a known state: empty line, wait for the prompt."""
        self._drain()
        for _ in range(3):
            self.link.write(b"\r")
            try:
                self._read_until(PROMPT, timeout=2)
                break
            except DeviceError:
                self._drain()
        else:
            raise DeviceError("the NanoVNA does not answer")
        self._drain(quiet=0.05, limit=1)

    def _fill(self) -> bool:
        """Read what is there. True if data arrived."""
        chunk = self.link.read(max(1, self.link.in_waiting))
        if chunk:
            self._buf += chunk
            return True
        return False

    def _read_until(self, marker: bytes, timeout: float) -> bytes:
        """timeout = longest time without any data (not total time)."""
        last = time.monotonic()
        while True:
            i = self._buf.find(marker)
            if i >= 0:
                out = bytes(self._buf[:i + len(marker)])
                del self._buf[:i + len(marker)]
                return out
            if self._fill():
                last = time.monotonic()
            elif time.monotonic() - last > timeout:
                raise DeviceError(f"no answer from device ({bytes(self._buf[-40:])!r})")

    def _read_exact(self, n: int, timeout: float) -> bytes:
        last = time.monotonic()
        while len(self._buf) < n:
            if self._fill():
                last = time.monotonic()
            elif time.monotonic() - last > timeout:
                raise DeviceError(f"screen data incomplete ({len(self._buf)} of {n} bytes)")
        out = bytes(self._buf[:n])
        del self._buf[:n]
        return out

    def _read_rle(self, npix: int, timeout: float) -> bytes:
        """Unpack the RLE screen of "ecap": returns npix big endian RGB565 pixels."""
        out = bytearray()
        buf = self._buf
        pos, got = 0, 0
        last = time.monotonic()
        while got < npix:
            avail = len(buf) - pos
            if avail >= 1:
                c = buf[pos]
                need = 3 if c & 0x80 else 1 + 2 * (c + 1)
                if avail >= need:
                    if c & 0x80:
                        n = (c & 0x7F) + 1
                        out += bytes(buf[pos + 1:pos + 3]) * n
                    else:
                        n = c + 1
                        out += buf[pos + 1:pos + need]
                    got += n
                    pos += need
                    continue
            if self._fill():
                last = time.monotonic()
            elif time.monotonic() - last > timeout:
                del buf[:pos]
                raise DeviceError(f"screen data incomplete ({got} of {npix} pixels)")
        del buf[:pos]
        if got != npix:
            raise DeviceError("screen data damaged")
        return bytes(out)

    def _send(self, cmd: str):
        if not cmd.startswith("ecap"):
            log.info("> %s", cmd)
        self.link.write(cmd.encode("ascii") + b"\r")
        echo = self._read_until(b"\r\n", timeout=2)       # the shell echoes the line
        if cmd.encode() not in echo:
            raise DeviceError(f"unexpected echo {echo!r}")

    def command(self, cmd: str, timeout: float = 10.0) -> list[str]:
        """Run a text command, return its output lines."""
        self._send(cmd)
        out = self._read_until(PROMPT, timeout)[: -len(PROMPT)]
        return [ln for ln in out.decode("ascii", "replace").splitlines() if ln.strip()]

    # ---------------------------------------------------------------- info
    def _identify(self) -> DeviceInfo:
        info = DeviceInfo(port=self.port)
        try:
            ver = self.command("version")
            info.version = ver[0].strip() if ver else ""
        except DeviceError:
            pass
        try:
            lines = self.command("info")
            info.board = next((ln.split(":", 1)[1].strip() for ln in lines if ln.lower().startswith("board")), "")
            text = " ".join(lines)
        except DeviceError:
            text = ""
        easy = self.command("easy")
        m = re.match(r"EasyVNA (\S+) (\d+) (\d+)", easy[0]) if easy else None
        if m:
            info.easy = True
            info.version, info.width, info.height = m.group(1), int(m.group(2)), int(m.group(3))
            try:
                info.ecap = tuple(int(x) for x in info.version.split(".")[:3]) >= (0, 6, 1)
            except ValueError:
                info.ecap = False
        else:
            big = "H4" in text or "H 4" in text or "4.0" in info.board
            info.width, info.height = (480, 320) if big else (320, 240)
        return info

    # ---------------------------------------------------------------- screen
    def capture(self):
        """Screen as RGB uint8 array (height, width, 3), or None if it did not change."""
        w, h = self.info.width, self.info.height
        if self.info.ecap:
            self._send(f"ecap {self._frame}" if self._frame is not None else "ecap")
            head = self._read_until(b"\r\n", timeout=10).split()
            if len(head) != 2 or not head[0].isdigit():
                raise DeviceError(f"unexpected answer to ecap: {head!r}")
            if head[1] == b"0":
                self._read_until(PROMPT, timeout=3)
                return None
            raw = self._read_rle(w * h, timeout=3)
            self._read_until(PROMPT, timeout=3)
            self._frame = int(head[0])
        else:
            self._send("capture")
            raw = self._read_exact(w * h * 2, timeout=3)
            self._read_until(PROMPT, timeout=3)
        px = np.frombuffer(raw, dtype=">u2").reshape(h, w)
        rgb = np.empty((h, w, 3), np.uint8)
        rgb[..., 0] = ((px >> 11) & 0x1F) * 255 // 31
        rgb[..., 1] = ((px >> 5) & 0x3F) * 255 // 63
        rgb[..., 2] = (px & 0x1F) * 255 // 31
        return rgb

    def force_frame(self):
        """Next capture sends the screen even if unchanged."""
        self._frame = None

    def tap(self, x: int, y: int, ms: int = 100):
        if not self.info.easy:
            raise DeviceError("remote control needs the EasyVNA firmware (v0.6.0 or later)")
        self.command(f"etap {int(x)} {int(y)} {int(ms)}")

    def key(self, name: str):
        if not self.info.easy:
            raise DeviceError("remote control needs the EasyVNA firmware (v0.6.0 or later)")
        self.command(f"ekey {name}")

    # ---------------------------------------------------------------- measurement
    def scan(self, start: int, stop: int, points: int, s21: bool = True, progress=None):
        """Measure a linear sweep. Returns (freq Hz, s11 complex, s21 complex)."""
        # scan changes the sweep of the device; keep it to restore it afterwards
        try:
            saved = self.command("sweep")
            saved = saved[0].strip() if saved and len(saved[0].split()) == 3 else ""
        except DeviceError:
            saved = ""
        try:
            return self._scan(start, stop, points, s21, progress)
        finally:
            try:
                if saved:
                    self.command("sweep " + saved)
                self.command("resume")
            except DeviceError:
                pass

    def _scan(self, start, stop, points, s21, progress):
        freqs = np.linspace(start, stop, points).round().astype(np.int64)
        f_out, s11_out, s21_out = [], [], []
        mask = 0b111 if s21 else 0b011
        for i in range(0, points, SEGMENT):
            seg = freqs[i:i + SEGMENT]
            if len(seg) == 1:                 # scan needs start < stop
                seg = freqs[i - 1:i + 1]
            lines = self.command(f"scan {seg[0]} {seg[-1]} {len(seg)} {mask}", timeout=30)
            for ln in lines:
                v = ln.split()
                if len(v) < 3:
                    continue
                try:
                    f = int(float(v[0]))
                    a = complex(float(v[1]), float(v[2]))
                    b = complex(float(v[3]), float(v[4])) if s21 and len(v) >= 5 else 0j
                except ValueError:
                    continue
                if f_out and f <= f_out[-1]:
                    continue
                f_out.append(f); s11_out.append(a); s21_out.append(b)
            if progress:
                progress(min(points, i + SEGMENT) / points)
        if not f_out:
            raise DeviceError("no measurement data received")
        return np.array(f_out, float), np.array(s11_out), np.array(s21_out)
