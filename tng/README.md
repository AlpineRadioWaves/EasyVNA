# EasyVNA-TNG for the NanoVNA-F V2

An LCARS-style firmware for the **SYSJOINT NanoVNA-F V2** (4.3" touch screen, 480 × 800, 50 kHz – 3 GHz), by OE4JHW.

**Manual:** [English](docs/MANUAL.md) · [Deutsch](docs/HANDBUCH.md) · PDF: [English](docs/EasyVNA_TNG_MANUAL_v0.4.9.pdf) · [Deutsch](docs/EasyVNA_TNG_HANDBUCH_v0.4.9.pdf)

> **Version 0.4.9.** Version 0.4.5 was tested on a real NanoVNA-F V2 Rev.D, with S21, the calibration reminder, the SWR alarm tone and the start-up fanfare (only the Web App screen mirror is still being worked on). 0.4.5 makes the calibration more accurate: please calibrate again after the update. 0.4.6 adds the antenna calculator, not yet checked on a real unit. 0.4.8 fixes the sign of X and phase (cable length checked on Rev.D) and adds the battery bar and per cent, not yet checked. 0.4.9: the SWR alarm in steps (slow from 1.5, faster, steady from 3.0), checked on Rev.D. The Rev.C test build is still untested. The bootloader is never changed; SYSJOINT's stock firmware (`update.bin`) always gets you back.

![Screens of EasyVNA-TNG, drawn by the PC simulator](docs/screens.png)

## Which units

Only **Rev.D with the Artery AT32F403A** processor.
Older units with a GigaDevice processor (Rev.C) have a different memory layout and clock: this build is not for them. For Rev.C there is a **test build**, `firmware/EasyVNA-TNG-FV2-RevC-0.4.9-test.bin` (`make revc`): untested on a real unit, no USB (Rev.C runs at 84 MHz, which gives no 48 MHz USB clock), 101 points at most (64 KB RAM); install it the same way. Not for the NanoVNA-F V3 either (other synthesizers, 1 MHz – 6 GHz; a V3 build is possible once a test unit is available) nor the first NanoVNA-F (64 KB RAM is too little, other receiver).

## Install

1. Download `EasyVNA-TNG-FV2-0.4.9.bin` and rename it to **`update.bin`**. On Windows, turn on file extensions first so that you do not get `update.bin.bin`.
2. Switch the unit off. Hold the **middle key**, connect USB and switch it on. A drive appears on the computer.
3. Copy `update.bin` to the drive, wait until the copy has finished, eject the drive, then switch the unit off and on.
4. The first time it starts, it asks you to tap three crosses to calibrate the touch screen.

The bootloader is never changed. To go back, do the same with SYSJOINT's stock `update.bin`.
Settings and calibrations live in the second flash bank (0x08080000), away from the stock firmware's own data.

## What it does (0.4.9)

| Screen | What you get |
|---|---|
| Boot screen | Seal with "United Federation of Radio Operators" and your callsign, 3 s, tap to skip |
| First start | Asks for the IARU region (band edges in HAM: region 1, 2 or 3) and a ham callsign or CB skip; both have LATER and are asked again at the next start until chosen (HAM uses region 1 meanwhile) |
| Main menu | Three pages (SWR, TOOLS, EXTRA with S21, USB and the antenna calculator), tiles; **hold a tile 2 s = ★ favourite**, which starts directly after the boot screen |
| SINGLE | One frequency, continuous: SWR, Z, \|Z\|, return loss, L or C, phase; step or type the frequency; tap the SWR to change the display: digits → needle → bar |
| MULTI | All bands on one screen, HF (160–10 m with the 11 m CB band) or VHF/UHF (6 m–13 cm of the IARU region): lowest SWR per band, a short bar and the frequency of the minimum; tap a band to open it in HAM, BACK returns to MULTI |
| HAM | 15–17 bands from 160 m to 13 cm, edges of the chosen IARU region, ◀ ▶ or the BANDS picker: lowest SWR (tap it: digits → needle → bar; averaged over sweeps, so it does not jitter), its frequency, verdict (in band / below / above), SWR curve, Z, RL, SWR < 2 range; ZOOM, HOLD |
| FREE | Any range (typed in): SWR curve, Smith chart, R/X; marker by touch or keys, MARK jumps to the lowest SWR |
| ASSIST | SWR check for everyone (TOOLS → ASSIST): how to connect, pick the band, a few seconds of measuring, then a plain verdict (very good / good / partly good / too long / too short / not matched / no match) with how much to trim and the SWR at the start, middle and end of the band |
| CABLE | TOOLS → CABLE, far end open (or shorted): LENGTH from the phase slope (with velocity factor presets), LOSS one way at 8 frequencies (and dB/100 m), Z0 from open and short, FAULT distance (echoes over 15 / 50 / 150 m) |
| Battery | Footer of the main menu and SETUP: symbol with bar, per cent (typical Li-ion curve) and voltage; blue / yellow / red; on USB "USB" instead of per cent |
| RF CHECK | SETUP → INFO: receiver test with a dummy load at 3.6 / 14.2 / 50 / 145 MHz – raw reference and port level, noise of 16 readings, IF offset |
| Antenna calculator | EXTRA → ANTENNA: start lengths for DIPOLE, INV-V (apex 90°/120°), VERT (λ/4, radials 45° or flat) and EFHW (49:1, counterpoise, harmonic bands) per band or typed frequency, bare or insulated wire; TUNE measures ±20 % around the target, finds the resonance and says how much to cut or add (cm and %) |
| S21 | EXTRA → S21: transmission port 1 → port 2 in dB over 7 ranges, THRU normalisation (stored), optional ISOLATION, marker with phase, peak and −3 dB bandwidth; `data 1` / `scan … 4` over USB |
| SWR alarm | In SINGLE, HAM and ASSIST: beeps from SWR 1.5 (slow, every 1.5 s), faster from 2.0 (0.8 s) and 2.5 (0.4 s), a steady tone from 3.0; the first step is set in SETUP → SOUND (1.5 / 2.0 / 2.5 / 3.0, default 1.5); ALARM ON/OFF at the bottom left per mode; ASSIST plays one sound with the result. Passive buzzer on PA10 driven by timer 1 |
| Start sound | A short fanfare of EasyVNA's own at switch-on (three rising notes, a step back and a long clean last note at 2.9 kHz); SETUP → SOUND → START SOUND on/off |
| CALIB | Open / Short / Load wizard; one run calibrates three ranges at once (50 kHz–3 GHz, 50 kHz–60 MHz, 50–500 MHz), the best one is used automatically |
| Themes | LCARS colour, black/white, white/black (THEME corner or Setup) |
| Display | Turn screen and touch by 180° (SETUP → SCREEN, or the DISPLAY corner) |
| Setup | CALL (callsign / CB skip keyboard), IARU (region 1, 2, 3), SCREEN (theme, rotate 180°, touch calibration), BOOT (splash, favourite, ask again), INFO |
| USB | Serial port (CDC, VID/PID 0483:5740) with a NanoVNA-style command line: `info version sweep scan data frequencies pause resume callsign capture ecap easy etap ekey lcdtest touchcal reset`; screen mirror, remote control and measuring in the [Web App](https://alpineradiowaves.github.io/EasyVNA/#app) |

Keys: left / right = the arrow buttons (or the next page in the main menu), middle = the main action, middle held = back to the main menu.

### Not yet

- S21 switches the receiver to port 2 as the hardware notes describe (tested on a Rev.D unit); `s21test` over USB shows the levels at all receiver gains.
- Backlight dimming, the clock.
- USB and the screen read-back for `capture` / `ecap` (Web App mirror) are written from the data sheets and tested in the PC simulator; `lcdtest` shows what the panel hands back if the mirror stays black.

## Build

```
make            # build/EasyVNA-TNG-FV2-0.4.9.bin (needs only arm-none-eabi-gcc)
make sim        # build/sim: draws every screen into PPM pictures on a PC
make fonts      # regenerates fonts.c from fonts/*.woff (python3 + pillow)
tools/mkmanual.sh   # docs/*.md -> PDF (pandoc + wkhtmltopdf)
```

## Credits and licence

- Board support, receiver and touch code (`board/`) from **DipStick** by HamRadioDude, NanoVNA-F V2 port, GPL v3 (github.com/HamRadioDude/NanoVNA-DipStick). Small additions are marked "EasyVNA-TNG".
- Calibration maths after **NanoVNA-D** by DiSlord, from the original NanoVNA by edy555.
- Font: **Antonio**, SIL Open Font License 1.1 (fonts/Antonio-OFL.txt), converted to bitmaps; symbols from DejaVu Sans.
- EasyVNA-TNG: GPL v3 or later.
