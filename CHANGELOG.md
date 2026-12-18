# EasyVNA – Release Notes

Firmware for NanoVNA-H (STM32F072) and NanoVNA-H4 (STM32F303) in the style of the
RigExpert Stick Pro. Download: [firmware/](firmware/) or the
[website with web flasher and web app](https://alpineradiowaves.github.io/EasyVNA/).
Manual: [English](docs/MANUAL.md) · [Deutsch](docs/HANDBUCH.md)

---

## EasyVNA XP 0.2.0 for the NanoVNA-H4 – 2026-12-18 (not yet tested on a device)

- `EasyVNA_XP_H4_v0.2.0.bin` (STM32F303), same code as the NanoVNA-H version; screens checked in
  the PC simulator at 320 × 480. `tools/release_xp.sh` builds both.
- Website: XP tab with downloads for H and H4; the Web Flasher's "EasyVNA XP" choice picks the
  file for H or H4 by the processor.

## Website – 2026-12-18

- Tab "EasyVNA H & H4" is now called **EasyVNA Classic**; new tab **EasyVNA XP** next to it
  (description, screenshots, download, install in the Web Flasher)
- Overview shows the three editions Classic, XP and TNG
- Web Flasher: new choice "EasyVNA XP – NanoVNA-H"; it refuses a NanoVNA-H4 (STM32F303)
  for XP. "Automatic" still installs EasyVNA Classic.

## EasyVNA XP 0.2.0 – 2026-12-18 (NanoVNA-H, tested on the device)

Look of the XP mockup ("EasyVNA XP · NanoVNA-H"):
- Dark cards with rounded corners, accent color for actions, white values, green / yellow /
  red verdicts; header "GROUP · SCREEN" with a calibration pill (CAL ✓, CAL ?, NO CAL, CAL …)
- Main menu: big ANTENNA tile and 2 × 2 tiles with line icons, battery in percent
- Bottom bar: rounded buttons, main action filled, inactive buttons greyed
- Single: frequency as tappable line, big colored SWR, rounded scale 1.0–3.0+, advice box
  (resonant / too long / too short from the sign of X), R, X and RL cards
- HAM: MIN SWR row with hint, SWR chart 1.0–3.0 with band edges, NOW / BEFORE cards with HOLD
- Frequency entry: digits in a card (leading zeros dimmed), jog step shown, rounded band keys
- Calibration: step pills, sketch of the standard on PORT 1, RANGE and SAVE TO cards
- Cable: big result, cards for resonance, cable end (open / shorted) and VF
- Bound, TDR, Free, Smith, Multi, Memory, Config and Info in the same style

## EasyVNA XP 0.1.0 – 2026-12-18 (test, NanoVNA-H only)

New edition next to CLASSIC (CLASSIC stays unchanged and keeps its own firmware).
Build: `EDITION=XP TARGET=F072 make` or `tools/release_xp.sh` → `EasyVNA_XP_H_v0.1.0.bin`.
- **Tasks instead of pages:** main menu with ANTENNA, CABLE, PARTS, EXPERT, DEVICE; each opens
  a list of its measurements (two levels, no paging)
- **Bottom bar on every screen:** BACK | main action | MORE, always in the same place
  (main menu: OK / ROTATE, lists: OPEN / FAV)
- **Visible instead of hidden gestures:** FAV button sets the start screen (2 s hold still
  works), ROTATE button turns the screen; the 5-tap list view is gone
- **Calibration status:** CAL / NOCAL in the main menu, "CAL?" on a screen when the sweep is
  outside the calibrated range
- **Single:** SWR colored by verdict (good / fair / high), colored bar 1.0–3+, RL and Z below;
  RUN/STOP and PAGE in the bar, page dots
- **HAM:** measures live; HOLD keeps the curve as dashed reference (before / after);
  with the antenna length set (Config → Ant. len) the hint says "cut 10cm" / "add 12cm"
- **Frequency entry:** band keys (IARU R1) below the digits, OK in the bar
- **Calibration:** MEASURE / SKIP / DONE in the bar
- USB: `easy` answers `EasyVNA 0.6.3 240 320 XP 0.1.0` (same protocol as CLASSIC 0.6.3,
  screen mirror and remote control keep working); `ekey more` added
- Screens on the PC: `tools/xp_sim/build.sh`

## Website – 2026-12-15

One page at [alpineradiowaves.github.io/EasyVNA](https://alpineradiowaves.github.io/EasyVNA/)
with three tabs:
- **Overview** in DE, EN, FR, ES, PT, RU, ZH, JA, KO
- **Web Flasher** (as before; the old address `…/flasher/` forwards to it)
- **Web App:** EasyVNA Desktop in the browser (Web Serial, Chrome/Edge) – screen mirror with
  mouse control, sweeps up to 2001 points, SWR, return loss, R + jX, |Z|, phase, Smith, S21,
  marker, antenna hint, reference trace, export .s1p/.s2p/.csv, charts as PNG, demo device

## 0.6.3 – 2026-12-15

Fix: the screen mirror (`ecap`, `capture`) froze the NanoVNA-H. The USB driver of the
NanoVNA-D ChibiOS has no write-with-timeout function (`DISABLE_TIME_FUNCTIONS`); the screen data
is now written to the USB output queue directly, still with a 1 s timeout.
Tested on a NanoVNA-H (ST7789 display) with EasyVNA Desktop on macOS: screen mirror, remote
control and measurements work.

## EasyVNA Desktop 1.0.2 – 2026-12-15

- Fix: the program could crash (macOS) when the connection was lost during the screen
  mirror. Device access now runs in a plain Python thread without Qt timers; the
  "No connection" message no longer blocks the window.

## 0.6.2 – 2026-12-15

Fix: on the NanoVNA-H every USB command that runs in the sweep thread (`sweep`, `scan`,
`resume`, `capture`, `ecap`, `ekey` …) froze the device. The PC program (screen mirror and
measurements) and other PC software did not work.
- Cause: without the serial console (switched off on the H to save flash) the USB start code
  of NanoVNA-D does not set up the queue for these commands. It is set up now.
- The hand-over of commands to the sweep thread now locks the system as ChibiOS requires.
- NanoVNA-H4 was not affected.

## 0.6.1 – 2026-12-15 · EasyVNA Desktop 1.0.1

Fix: with the PC program connected the NanoVNA could freeze and the program showed
"disconnected".
- Firmware: the device no longer waits forever when the PC stops reading (USB writes give up
  after 1 s). New command `ecap`: the screen is sent packed (about 10× smaller) and only when
  it changed, so the NanoVNA keeps measuring and reacting while the mirror runs.
  `capture` and `ekey` always run in the sweep thread (no clash with drawing).
- Desktop: waits as long as data keeps coming instead of a fixed time, empties the line before
  it talks to the device (also frees a device stuck from an earlier session), pauses between
  pictures, writes a log file `EasyVNA-Desktop.log` in the home folder.

## 0.6.0 – 2026-12-15 · EasyVNA Desktop 1.0.0

**New: EasyVNA Desktop** – PC program for Windows, macOS and Linux (Python, folder
[desktop/](desktop/)):
- **Screen Mirror:** the NanoVNA screen live on the PC, operated with the mouse
  (click = tap, hold = press and hold, wheel = + / −), Stick keys, zoom 1×–4×,
  save as PNG or copy to the clipboard.
- **Measure:** sweeps up to 2001 points, HAM bands, charts SWR, return loss, R + jX, |Z|,
  phase, Smith, S21; marker with all values, antenna hint (too long / too short),
  reference trace, export Touchstone .s1p/.s2p and CSV, charts as PNG.
- Demo device to try it without hardware.

**Firmware**
- USB command `capture` sends the screen in portrait (as you see it).
- New USB commands `easy` (version, screen size), `etap x y [ms]` (tap on the screen)
  and `ekey …` (Stick keys) for remote control from the PC.

## 0.5.0 – 2026-12-15

**Main menu**
- Pages change only with the arrows **◄ / ►** in the bottom line (or jog long push).
  Touching the page name no longer changes the page.
- **Hold the page name for 2 s:** turns the screen by 180° (saved, same as Config → Rotate).
- **Tap the page name 5 times quickly:** switches between **tiles** and **list view** (saved).
- New list view: the four entries of a page one below the other, each with a short
  description. Favorite (press and hold 2 s) and star work in both views.

## 0.4.6 – 2026-12-15

- Favorite needs a **2 s** press and hold (was 0.6 s).

## 0.4.5 – 2026-12-15

- **Favorite start screen:** press and hold a tile to make it the screen after power on;
  the tile shows a small star. Hold it again to go back to the main menu. Works for all
  tiles of SWR, TOOLS, CABLE and EXTRA.
- A short tap starts a tile when the finger is lifted.
- Config → Start shows and cycles the favorite (for jog operation).

## 0.4.4 – 2026-12-14

- **Splash screen** at power on for 3 s: "Give me a ping, Vasily. One ping only, please."
  Any key or touch skips it, Config → Splash switches it off.

## 0.4.3 – 2026-12-14

- **HAM mode: antenna length hint** from the resonance (lowest SWR):
  *OK* / *too long, shorten by x %* / *too short, lengthen by x %*.

## 0.4.2 – 2026-12-14

- **User manual** in English and German with screenshots, also as PDF.
- **Web flasher** (WebUSB, Chrome / Edge): detects the processor and picks the right
  file, keeps settings and calibrations. Flasher 1.1 clears a DFU error state of the
  bootloader before erasing.
- StubT shows "push OK" before the first measurement.
- Config → Save also stores the velocity factor.

## 0.4.1 – 2026-12-14

- Config: **Date/Time** as sub menu, **Start** screen setting (Menu, Free, HAM, Multi, Single).
- Lists show scroll arrows up and down.

## 0.4.0 – 2026-12-14

- **Themes:** Orange, Black/White, White/Black, Green (Config → Theme).
- Config: "Cal range" renamed to "Range".

## 0.3.8 – 2026-12-14

- Bigger BACK button, same size as the page arrows.

## 0.3.7 – 2026-12-14

- **Calibration assistant:** "Connect OPEN → OK", SHORT, LOAD, THRU (can be skipped),
  saved automatically; BACK aborts and restores the saved calibration.
- Calibration range moved to Config.

## 0.3.6 – 2026-12-14

- BACK button moved to the bottom left on every screen.
- HAM mode: arrows top left / right to change the band.

## 0.3.5 – 2026-12-14

- First page renamed from SHEET to **SWR**.
- Bigger page tab and arrows in the main menu.
- NanoVNA-H: 3 memory slots, program flash 108 KB.

## 0.3.4 – 2026-12-14

- Info screen: author OE4JHW and YouTube channel.

## 0.3.3 – 2026-12-14

- NanoVNA-H: 4 memory slots, 6 KB more program flash.

## 0.3.2 – 2026-12-14

- No classic screen at power on any more; touch calibration, DFU message and console
  messages in EasyVNA style. Brighter orange.

## 0.3.1 – 2026-12-14

- Touch fixed for ST7789 displays (portrait turned by 180° compared to ILI9341).
- Stronger orange, main menu without top tab.

## 0.3.0 – 2026-12-14

- **Classic NanoVNA-D user interface removed**, everything in EasyVNA.
- New pages **CABLE** (StubT, cLen, cImp, cLoss), **EXTRA** (Smith, S21, |Z|, Phase) and
  **SETUP** (Calib, Memory, Config, Info).

## 0.2 – 2026-12-14

- Page **TOOLS**: Bound, TDR, R&X, RLoss.
- BACK touch button on every screen.

## 0.1 – 2026-12-14

- First version: portrait user interface in the style of the RigExpert Stick Pro,
  orange color scheme, main menu, **Single**, **Multi** (star rating), **HAM** and **Free**.

---

EasyVNA by OE4JHW · [youtube.com/@AH6UN_OE4JHW](https://youtube.com/@AH6UN_OE4JHW) ·
based on [NanoVNA-D](https://github.com/DiSlord/NanoVNA-D) by DiSlord · GPL v3
