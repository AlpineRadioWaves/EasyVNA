"""RF math, HAM bands and file export."""
from __future__ import annotations

import datetime as _dt

import numpy as np

Z0 = 50.0

# IARU region 1 amateur bands, same as the EasyVNA firmware (name, start Hz, stop Hz)
HAM_BANDS = [
    ("2.2km", 135_700, 137_800), ("630m", 472_000, 479_000),
    ("160m", 1_810_000, 2_000_000), ("80m", 3_500_000, 3_800_000),
    ("60m", 5_351_500, 5_366_500), ("40m", 7_000_000, 7_200_000),
    ("30m", 10_100_000, 10_150_000), ("20m", 14_000_000, 14_350_000),
    ("17m", 18_068_000, 18_168_000), ("15m", 21_000_000, 21_450_000),
    ("12m", 24_890_000, 24_990_000), ("11m", 26_965_000, 27_405_000),
    ("10m", 28_000_000, 29_700_000), ("6m", 50_000_000, 52_000_000),
    ("2m", 144_000_000, 146_000_000), ("70cm", 430_000_000, 440_000_000),
]


def band_range(name: str) -> tuple[int, int]:
    """Measuring range for a band: band plus 1/8 of its width on each side (like the firmware)."""
    for n, lo, hi in HAM_BANDS:
        if n == name:
            m = (hi - lo) // 8
            return lo - m, hi + m
    raise KeyError(name)


def swr(g):
    a = np.clip(np.abs(g), 0, 0.999999)
    return (1 + a) / (1 - a)


def return_loss(g):
    return -20 * np.log10(np.maximum(np.abs(g), 1e-9))


def impedance(g):
    d = 1 - g
    d = np.where(np.abs(d) < 1e-12, 1e-12, d)
    return Z0 * (1 + g) / d


def phase(g):
    return np.degrees(np.angle(g))


def gain_db(s21):
    return 20 * np.log10(np.maximum(np.abs(s21), 1e-9))


def reactance_part(x, f):
    """Equivalent L or C of a reactance x at frequency f, as text."""
    if f <= 0:
        return ""
    w = 2 * np.pi * f
    if x >= 0:
        return fmt_si(x / w, "H")
    return fmt_si(-1 / (w * x), "F")


def fmt_si(v: float, unit: str, digits: int = 4) -> str:
    if v == 0 or not np.isfinite(v):
        return f"0 {unit}" if v == 0 else "—"
    prefixes = [(1e9, "G"), (1e6, "M"), (1e3, "k"), (1, ""), (1e-3, "m"), (1e-6, "µ"), (1e-9, "n"), (1e-12, "p")]
    for k, p in prefixes:
        if abs(v) >= k:
            return f"{v / k:.{digits}g} {p}{unit}"
    return f"{v / 1e-12:.{digits}g} p{unit}"


def fmt_freq(f: float) -> str:
    if f >= 1e9:
        return f"{f / 1e9:.6f} GHz"
    if f >= 1e6:
        return f"{f / 1e6:.4f} MHz"
    if f >= 1e3:
        return f"{f / 1e3:.3f} kHz"
    return f"{f:.0f} Hz"


def parse_freq(text: str) -> int:
    """'7.1M', '7100k', '7100000', '7.1 MHz' -> Hz."""
    t = text.strip().lower().replace("hz", "").replace(" ", "").replace(",", ".")
    mult = 1
    if t and t[-1] in "kmg":
        mult = {"k": 1e3, "m": 1e6, "g": 1e9}[t[-1]]
        t = t[:-1]
    return int(round(float(t) * mult))


def resonance(f, g):
    """Index of the SWR minimum."""
    return int(np.argmin(np.abs(g)))


def bandwidth(f, g, limit: float = 2.0):
    """Frequencies where SWR crosses limit around the minimum, or None."""
    s = swr(g)
    i = int(np.argmin(s))
    if s[i] > limit:
        return None
    lo = i
    while lo > 0 and s[lo - 1] <= limit:
        lo -= 1
    hi = i
    while hi < len(s) - 1 and s[hi + 1] <= limit:
        hi += 1
    return f[lo], f[hi]


def antenna_hint(band: str, f, g):
    """Same rule as the HAM screen of the firmware: (text, ok) or None."""
    for n, lo, hi in HAM_BANDS:
        if n != band:
            continue
        i = resonance(f, g)
        fc, fr, q = (lo + hi) / 2, f[i], (hi - lo) / 4
        dev = fr / fc - 1
        edge = i == 0 or i == len(f) - 1          # resonance outside the chart
        if not edge and lo + q <= fr <= hi - q:
            return "OK", True
        text = "too long, shorten" if dev < 0 else "too short, lengthen"
        if not edge:
            text += f" by {abs(dev) * 100:.1f}%"
        return text, False
    return None


# ------------------------------------------------------------------ export
def _header(kind: str) -> str:
    return f"! EasyVNA Desktop {kind}  {_dt.datetime.now():%Y-%m-%d %H:%M:%S}\n"


def write_s1p(path, f, s11):
    with open(path, "w", encoding="ascii") as fh:
        fh.write(_header("S1P"))
        fh.write("# Hz S RI R 50\n")
        for fr, a in zip(f, s11):
            fh.write(f"{fr:.0f} {a.real:.9g} {a.imag:.9g}\n")


def write_s2p(path, f, s11, s21):
    with open(path, "w", encoding="ascii") as fh:
        fh.write(_header("S2P"))
        fh.write("# Hz S RI R 50\n")
        for fr, a, b in zip(f, s11, s21):
            # NanoVNA measures S11 and S21 only: S12 = S21, S22 = 0
            fh.write(f"{fr:.0f} {a.real:.9g} {a.imag:.9g} {b.real:.9g} {b.imag:.9g} "
                     f"{b.real:.9g} {b.imag:.9g} 0 0\n")


def write_csv(path, f, s11, s21):
    z = impedance(s11)
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("freq_hz;s11_re;s11_im;swr;return_loss_db;r_ohm;x_ohm;z_abs_ohm;phase_deg;s21_re;s21_im;s21_db\n")
        for i in range(len(f)):
            fh.write(";".join(f"{v:.6g}" for v in (
                f[i], s11[i].real, s11[i].imag, swr(s11[i]), return_loss(s11[i]),
                z[i].real, z[i].imag, abs(z[i]), phase(s11[i]),
                s21[i].real, s21[i].imag, gain_db(s21[i]))).replace("e+", "e") + "\n")


def read_touchstone(path):
    """Read .s1p/.s2p (RI, MA or DB; Hz..GHz). Returns f, s11, s21."""
    unit, fmt, f, s11, s21 = 1.0, "MA", [], [], []
    mult = {"hz": 1, "khz": 1e3, "mhz": 1e6, "ghz": 1e9}

    def cplx(a, b):
        if fmt == "RI":
            return complex(a, b)
        mag = 10 ** (a / 20) if fmt == "DB" else a
        return mag * np.exp(1j * np.radians(b))

    with open(path, encoding="ascii", errors="replace") as fh:
        for ln in fh:
            ln = ln.split("!")[0].strip()
            if not ln:
                continue
            if ln.startswith("#"):
                for tok in ln[1:].lower().split():
                    if tok in mult:
                        unit = mult[tok]
                    elif tok.upper() in ("RI", "MA", "DB"):
                        fmt = tok.upper()
                continue
            v = [float(x) for x in ln.split()]
            f.append(v[0] * unit)
            s11.append(cplx(v[1], v[2]))
            s21.append(cplx(v[3], v[4]) if len(v) >= 5 else 0j)
    return np.array(f), np.array(s11), np.array(s21)
