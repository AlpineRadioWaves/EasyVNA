# EasyVNA Desktop

PC program for the NanoVNA with **EasyVNA** firmware – Windows, macOS and Linux.
Written in Python (PySide6 / Qt, pyqtgraph, pyserial).

![Screen Mirror](../docs/images/desktop_mirror.png)

## What it does

**Screen Mirror**
- The NanoVNA screen live on the PC (portrait, 1×–4× zoom, crisp pixels).
- Operate the device with the mouse: click = tap, hold = press and hold,
  wheel = + / −, buttons and keyboard for the Stick keys.
- Save the screen as PNG or copy it to the clipboard.

**Measure**
- Sweeps from 11 to 2001 points, start/stop with units (`7.1M`, `145M`), HAM bands.
- Charts: SWR, return loss, R + jX, |Z|, phase, Smith chart, S21.
- Marker with all values, minimum SWR, SWR < 2 bandwidth, antenna hint
  (too long / too short) like on the device.
- Reference trace for comparisons, export to Touchstone `.s1p` / `.s2p` and `.csv`,
  open `.s1p` / `.s2p`, chart as PNG.

**Demo device** in the port list: try everything without hardware.

Remote control needs EasyVNA firmware **0.6.1** or later. With other NanoVNA-D firmware
the program shows the (landscape) screen and can measure, but cannot tap.

![Measurement](../docs/images/desktop_ham.png)

## Download

Ready programs are built by GitHub Actions (workflow **EasyVNA Desktop**):

- *Actions → EasyVNA Desktop → Run workflow* → the files are under *Artifacts* of the run, or
- push a tag `desktop-v1.0.0` → the files are attached to a GitHub release.

| File | System |
|---|---|
| `EasyVNA-Desktop-Windows.exe` | Windows 10/11 |
| `EasyVNA-Desktop-macOS.zip` | macOS 12+ (unzip, then right click → Open the first time) |
| `EasyVNA-Desktop-Linux` | Linux x86-64 (`chmod +x`, then start) |

The programs are not signed: Windows SmartScreen and macOS Gatekeeper ask once.

## Run from source

Python 3.9 or newer:

```
cd desktop
pip install -r requirements.txt
python run.py            # or: python run.py --demo
```

Options: `--port COM5` / `--port /dev/ttyACM0` connects at start, `--demo` starts the
simulated device.

**Linux:** access to the serial port needs the group `dialout`
(`sudo usermod -aG dialout $USER`, then log in again). On some systems
`ModemManager` grabs new serial ports for a few seconds after plugging in – wait a moment
or uninstall it.

**Windows:** the NanoVNA uses the built-in USB serial driver (Windows 10/11), it shows
up as "USB Serial Device (COMx)".

## Build it yourself

```
pip install -r requirements.txt pyinstaller
pyinstaller --noconfirm EasyVNA-Desktop.spec
```

The program is in `dist/`. PyInstaller builds only for the system it runs on.

## How it talks to the NanoVNA

USB serial port (VID 0483, PID 5740), shell prompt `ch> `. Commands used:

| Command | Use |
|---|---|
| `easy` | `EasyVNA <version> <width> <height>` – detects EasyVNA |
| `ecap [n]` | screen RLE packed, only if changed since frame n (0.6.1+) |
| `capture` | screen, width × height pixels RGB565 big endian (older firmware) |
| `etap x y ms` | tap at x, y (portrait pixels), held for ms |
| `ekey left\|right\|minus\|plus\|ok\|back\|double` | Stick keys |
| `scan start stop points 7` | frequency, S11 and S21 (101 points per command) |
| `sweep` | read and restore the range of the device |

## Files

| File | Content |
|---|---|
| `easyvna_desktop/app.py` | main window, connection |
| `easyvna_desktop/mirror.py` | screen mirror |
| `easyvna_desktop/measure.py` | sweep, charts, marker, export |
| `easyvna_desktop/device.py` | serial protocol |
| `easyvna_desktop/worker.py` | device access in its own thread |
| `easyvna_desktop/rf.py` | SWR, impedance, bands, Touchstone/CSV |
| `easyvna_desktop/demo_device.py` | simulated NanoVNA |

EasyVNA Desktop © 2026 OE4JHW · youtube.com/@AH6UN_OE4JHW · GNU GPL v3
