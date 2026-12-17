# EasyVNA TNG – Manual

**Version 0.4.9** · Firmware for the NanoVNA-F V2 (Rev.D, AT32F403A) · Author: OE4JHW ·
[youtube.com/@AH6UN_OE4JHW](https://youtube.com/@AH6UN_OE4JHW)

EasyVNA TNG turns the NanoVNA-F V2 into an easy antenna analyzer with an LCARS-style interface:
portrait 480 × 800, big values, tiles instead of nested menus, operated by touch or with the three
keys. EasyVNA TNG is licensed under the GNU GPL v3.

> **Version 0.4.9.** Version 0.4.5 was tested on a real NanoVNA-F V2 Rev.D, with S21, the calibration
> reminder, the SWR alarm tone and the start-up fanfare (only the Web App screen mirror is still being
> worked on). 0.4.5 makes the calibration more accurate: **please calibrate again after the update.** New in 0.4.6
> is the antenna calculator – not yet checked on a real unit. 0.4.7 (RF CHECK, start fanfare) was checked on Rev.D.
> 0.4.8 fixes the sign of X and of the phase (cable length checked on Rev.D); the new battery
> display is not yet checked on a real unit. 0.4.9: the SWR alarm in steps, checked on Rev.D.
> The Rev.C test build is still untested. The bootloader is never changed – the stock firmware
> (`update.bin` from SYSJOINT) always gets you back.

> Deutsche Version: [HANDBUCH.md](HANDBUCH.md) · For NanoVNA-H and H4 there is
> [EasyVNA H & H4](../../docs/MANUAL.md).

<img src="images/splash.png" width="200"> <img src="images/main.png" width="200"> <img src="images/ham_analog.png" width="200">

---

## Contents

1. [Which device?](#1-which-device)
2. [Installing](#2-installing)
3. [First start](#3-first-start)
4. [Operation](#4-operation)
5. [Main menu](#5-main-menu)
6. [SINGLE – one frequency](#6-single--one-frequency)
7. [MULTI – all bands on one screen](#7-multi--all-bands-on-one-screen)
8. [HAM – amateur bands](#8-ham--amateur-bands)
9. [SWR display: digits, needle, bar](#9-swr-display-digits-needle-bar)
10. [FREE – any range](#10-free--any-range)
11. [ASSIST – SWR check for everyone](#11-assist--swr-check-for-everyone)
12. [CABLE – measuring cables](#12-cable--measuring-cables)
13. [S21 – transmission](#13-s21--transmission)
14. [ANTENNA CALCULATOR – working out antennas](#14-antenna-calculator--working-out-antennas)
15. [Calibration](#15-calibration)
16. [Entering a frequency](#16-entering-a-frequency)
17. [SETUP](#17-setup)
18. [Themes and rotation](#18-themes-and-rotation)
19. [USB](#19-usb)
20. [Troubleshooting](#20-troubleshooting)

---

## 1. Which device?

Only the **NanoVNA-F V2, revision D, with the Artery AT32F403A processor** (4.3″ touch screen,
480 × 800, 50 kHz – 3 GHz).

| Device | Runs EasyVNA TNG? |
|---|---|
| NanoVNA-F V2 **Rev.D** (AT32F403A) | **yes**, tested |
| NanoVNA-F V2 Rev.C (GigaDevice processor) | no – other processor, other memory layout |
| NanoVNA-F **V3** (1 MHz – 6 GHz) | no – other frequency synthesizers, other frequency range, other backlight. A V3 version is possible once a test unit is available. |
| first NanoVNA-F (STM32F103) | no – 64 KB is too little memory, and it measures differently |

Do **not** put the V2 file on other devices.

For NanoVNA-H and NanoVNA-H4 there is the separate firmware **EasyVNA H & H4**.

## 2. Installing

The NanoVNA-F V2 has its own bootloader: it appears on the PC as a USB drive and takes a file
`update.bin`. **The bootloader itself is never changed.**

### Easiest: Web Flasher

1. Open <https://alpineradiowaves.github.io/EasyVNA/#flasher> in Chrome or Edge on a PC.
2. Under **Device** choose "NanoVNA-F V2 (Rev.D) – EasyVNA TNG".
3. On the NanoVNA **hold the middle key**, connect USB and switch on – a drive appears.
4. Click **"Save update.bin to the drive …"**, choose the NanoVNA's drive in the dialog and save.
   The file name must stay `update.bin`.
5. Eject the drive, switch the unit off and on again.

### By hand

1. Download `EasyVNA-TNG-FV2-0.4.9.bin` and rename it to **`update.bin`**
   (on Windows, turn on file extensions first, otherwise you get `update.bin.bin`).
2. Hold the middle key, connect USB, switch on.
3. Copy `update.bin` to the drive, eject it, switch off and on.

### Back to the stock firmware

The same way, with SYSJOINT's `update.bin`. EasyVNA TNG keeps its settings and calibrations in a
memory area of its own, away from the stock firmware.

## 3. First start

1. **Touch calibration:** tap the three yellow crosses one after the other, exactly in the middle
   (fingernail or stylus). Any key skips.
2. **Boot screen** (3 s, tap to skip): a seal "United Federation of Radio Operators" with your
   callsign, the start bar and what comes next.
3. **IARU region:** choose region 1, 2 or 3 – it sets the band edges in HAM.
4. **"Who are you?":** enter a HAM CALLSIGN or a CB SKIP – it then appears on the boot screen.

<img src="images/splash_callsign.png" width="200"> <img src="images/region.png" width="200"> <img src="images/first_start.png" width="200">

Both questions have **LATER**: the same question then comes back at the next start; until then
HAM uses region 1. Both can be changed at any time in [SETUP](#17-setup).

Next: **calibrate** (TOOLS → CALIB, see [chapter 15](#15-calibration)).

## 4. Operation

**Touch:** tap tiles, side buttons and values. The side bar on the left changes with the screen;
its top button is nearly always **BACK**.

**Keys:**

| Key | Action |
|---|---|
| left / right | like the arrow buttons of the side bar; in the main menu: previous / next page |
| middle, short | the screen's main action (e.g. HOLD, MEASURE, next view); in the main menu: open the favourite |
| middle, long (0.6 s) | back to the main menu |

**Corners of the main menu:**
- top left **DISPLAY**: turn the screen by 180° (with a confirmation)
- bottom left **THEME**: choose the colour scheme

## 5. Main menu

<img src="images/main.png" width="200"> <img src="images/main_tools.png" width="200"> <img src="images/main_extra.png" width="200">

The side bar chooses the page:

| Page | Tiles |
|---|---|
| **SWR** | SINGLE · MULTI · HAM · FREE |
| **TOOLS** | CALIB (calibration assistant) · [ASSIST](#11-assist--swr-check-for-everyone) (SWR check step by step) · [CABLE](#12-cable--measuring-cables) (length, loss, Z0, fault distance) · points per sweep (51/101/201, tap to change) |
| **EXTRA** | [S21](#13-s21--transmission) (transmission port 1 → port 2) · USB status · [ANTENNA](#14-antenna-calculator--working-out-antennas) (antenna calculator) |
| **SETUP** | opens [SETUP](#17-setup) |

Below the tiles: the device's sweep range and the calibration status (which ranges are
calibrated). At the very bottom (also in SETUP) the **battery**: a symbol with a bar, the charge in per cent and the
voltage. Blue above 50 %, yellow from 20 %, red below. The per cent figure comes from a typical Li-ion
discharge curve (4.2 V = 100 %, 3.3 V = 0 %), a guide only. On USB it shows "USB" and a striped symbol
instead of per cent, as the voltage reads higher than the charge while charging.

### Favourite

<img src="images/hold_bar.png" width="200"> <img src="images/favorite_set.png" width="200">

**Hold a tile for 2 seconds** – a white bar runs along. Then the tile carries a **★** and opens
at every start, right after the boot screen. Holding it again for 2 s removes the favourite.
Possible for SINGLE, MULTI, HAM, FREE, CALIB and ASSIST.

## 6. SINGLE – one frequency

<img src="images/single.png" width="200"> <img src="images/single_analog.png" width="200">

Measures continuously at one frequency: big **SWR**, below it a bar (blue up to 1.5, yellow up
to 2, red above), **Z** (R ± jX), **|Z|**, **RL** (return loss), **L or C** and **phase**.
Readouts use a large font; if a value is very long (a high impedance, say), the display
switches to the next smaller font so nothing runs over the edge.

| Button | Action |
|---|---|
| ◀ / ▶ | change the frequency by one step |
| STEP | step: 100 Hz · 1 kHz · 10 kHz · 100 kHz · 1 MHz |
| ENTER | type the frequency (or tap the frequency at the top) |

Tapping the SWR value changes the [display](#9-swr-display-digits-needle-bar): digits → needle → bar. The value is averaged over several measurements and only changes on a real change – the digits do not dance.

### SWR alarm tone (SINGLE, HAM, ASSIST)

<img src="images/single.png" width="200"> <img src="images/single_alarm_off.png" width="200">

From the chosen limit (default **1.5**) the unit beeps – the worse the SWR, the faster. So while
tuning you hear whether it gets better:

| SWR | Tone |
|---|---|
| 1.5 – 2.0 | slow, every 1.5 s |
| 2.0 – 2.5 | every 0.8 s |
| 2.5 – 3.0 | every 0.4 s |
| from 3.0 | steady tone |

As soon as the SWR drops below the limit it is quiet. In **HAM** the best SWR in the band counts.

The **ALARM ON / ALARM OFF** button at the bottom left switches the tone on or off in that mode
(SINGLE, HAM and ASSIST each on their own, remembered); the same is in SETUP → **SOUND**.
From which step it beeps is set in SETUP → SOUND → **SWR ALARM FROM**: 1.5 / 2.0 / 2.5 / 3.0 (3.0: only
the steady tone). In **ASSIST**
there is one sound with the result instead: two rising tones when good, one longer tone when partly
good, three short ones when bad. All tones sit around 2.9 kHz, where the buzzer is loudest.

## 7. MULTI – all bands on one screen

<img src="images/multi.png" width="200"> <img src="images/multi_vhf.png" width="200">

All bands on one screen, switched with the two buttons at the bottom:

- **HF:** 160 · 80 · 60 · 40 · 30 · 20 · 17 · 15 · 12 · **11** · 10 m – the 11 m CB band
  (26.965–27.405 MHz, channels 1–40) is included and marked yellow.
- **VHF / UHF:** all amateur bands from 6 m to 3 GHz of the chosen IARU region –
  region 1: 6 m · 4 m · 2 m · 70 cm · 23 cm · 13 cm; region 2: 6 m · 2 m · 1.25 m · 70 cm ·
  33 cm · 23 cm · 13 cm; region 3: 6 m · 2 m · 70 cm · 23 cm · 13 cm.

Each band is measured in turn with 21 points; its row shows the **lowest SWR in the band** (blue
up to 1.5, yellow up to 2, red above), a short **bar** and the **frequency** of that minimum.
Ideal for multiband antennas.

When MULTI opens, a short note "TAP ON A BAND FOR DETAILS" reminds you. **Tap a band** to open it in HAM with the curve and details. **BACK** returns from there to
MULTI; only another BACK goes to the main menu. **HOLD** (or the middle key) stops measuring.
The HF or VHF/UHF choice is remembered.

## 8. HAM – amateur bands

<img src="images/ham_40m.png" width="200"> <img src="images/ham_bands.png" width="200"> <img src="images/ham_20m.png" width="200">

Sweeps a whole amateur band (with a little margin) and shows:

- the **SWR** at the lowest point and its frequency
- the **verdict**: ANTENNA OK · IN BAND, RESONANCE BELOW BAND (antenna too long), RESONANCE
  ABOVE BAND (antenna too short), IN BAND · SWR HIGH or NO MATCH IN RANGE
- the **SWR curve** 1 … 3 with the band shaded
- **Z** and **RL** at the minimum, **SWR<2**: the range with an SWR below 2

| Button | Action |
|---|---|
| ◀ / ▶ | previous / next band |
| **BANDS** (top right) | band picker: every band of the region as a tile, tap to choose (or tap "BAND …") |
| ZOOM | wide view (band ± one band width) on / off |
| HOLD | stop / continue measuring |

The bands follow the **IARU region** (SETUP → IARU). The edges are the allocations shared by
most countries of the region; some countries differ.

| Band | Region 1 | Region 2 | Region 3 |
|---|---|---|---|
| 160 m | 1.810–2.000 | 1.800–2.000 | 1.800–2.000 |
| 80 m | 3.500–3.800 | 3.500–4.000 | 3.500–3.900 |
| 60 m | 5.3515–5.3665 | 5.3515–5.3665 | 5.3515–5.3665 |
| 40 m | 7.000–7.200 | 7.000–7.300 | 7.000–7.200 |
| 30 / 20 / 17 / 15 / 12 / 10 m | same | same | same |
| 6 m | 50–52 | 50–54 | 50–54 |
| 4 m / 1.25 m | 4 m: 70.0–70.5 | 1.25 m: 222–225 | – |
| 2 m | 144–146 | 144–148 | 144–148 |
| 70 cm | 430–440 | 420–450 | 430–440 |
| 33 cm | – | 902–928 | – |
| 23 cm / 13 cm | same | same | same |

(Frequencies in MHz.) Region 1 has 16 bands, region 2 has 17, region 3 has 15.

## 9. SWR display: digits, needle, bar

<img src="images/ham_40m.png" width="200"> <img src="images/ham_analog.png" width="200"> <img src="images/ham_bar.png" width="200">

In **HAM** and **SINGLE**, tap the SWR value – the display changes in turn:

1. **Digits** – big and digital
2. **Needle** – like a classic SWR bridge; scale 1 · 1.2 · 1.5 · 2 · 3 · 5 · ∞, coloured (blue up
   to 1.5, yellow up to 2, red above). The scale stands still, only the needle moves.
3. **Bar** – a wide segment display across the whole screen, same scale and colours; only the
   segments that change are redrawn.

Needle and bar move evenly with the reflection coefficient – the important range from 1 to 2 is
wide, high values crowd together on the right. The value is always shown small as well.

<img src="images/single_bar.png" width="200">

The choice applies to HAM and SINGLE together and is remembered.

**Calm values:** HAM averages every point over several sweeps, SINGLE over many single readings.
The numbers shown and the frequency of the minimum only change when the reading really changes
(about 1 %), not with every bit of noise.

## 10. FREE – any range

<img src="images/free_swr.png" width="200"> <img src="images/free_smith.png" width="200"> <img src="images/free_rx.png" width="200">

A sweep over a range of your choice. **Tap "FREE · … MHZ" at the top**, then enter the start and
stop frequencies.

| Button | View |
|---|---|
| SWR | SWR curve 1 … 5 |
| SMITH | Smith chart |
| R / X | resistance (orange) and reactance (blue), automatic scale |
| MARK | marker to the lowest SWR |

Move the **marker** (yellow) by tapping the chart or with the ◀ / ▶ keys; the middle key changes
the view. Below, for the marker: frequency, Z, SWR, RL, L or C.

## 11. ASSIST – SWR check for everyone

<img src="images/assist_intro.png" width="200"> <img src="images/assist_bands.png" width="200"> <img src="images/assist_40m.png" width="200"> <img src="images/assist_17m.png" width="200">

For everyone who just wants to know: **is my antenna all right?** TOOLS → **ASSIST**.

1. The first screen says what to do: **transmitter off** (never transmit into the device!),
   antenna cable to **port 1** (left socket on top), hands off the antenna. **NEXT**.
2. Tap the **band** – all bands of the IARU region and the 11 m CB band (yellow).
3. The device measures for a few seconds: the band itself and ±22 % around it (there it finds
   the resonance of an antenna that is too long or too short). Each twice, averaged.
4. The **result** in plain words:

| Shown | Meaning |
|---|---|
| **VERY GOOD** (blue) | SWR below 1.5 in the whole band |
| **GOOD** (blue) | SWR below 2 in the whole band – you can transmit everywhere |
| **PARTLY GOOD** (yellow) | only part of the band below 2; shows from where to where, and whether longer or shorter helps |
| **ANTENNA TOO LONG / TOO SHORT** (red) | the best point is beside the band: by how many % to shorten or lengthen, for a half-wave dipole roughly how many cm per side, and where the best point is now. Off by more than 10 %, it asks whether it is an antenna for another band |
| **NOT MATCHED** (red) | no good point nearby: use a tuner, check cable, plugs, radials or ground |
| **NO MATCH** / **SHORT CIRCUIT?** (red) | SWR very high everywhere: wrong antenna, cable not connected, or a short |

Below: the SWR at the **start, middle and end** of the band, coloured like a traffic light, and a
short note on what the numbers mean. **AGAIN** measures again (e.g. after trimming),
**OTHER BAND** picks another band, **BACK** goes one step back, **EXIT** (bottom button of the side bar, from the second screen on) straight to the main menu.

Without calibration the first screen reminds you; for exact values
[calibrate](#15-calibration) first. The cm figure is a guide – better trim in small steps and
measure again.

## 12. CABLE – measuring cables

<img src="images/cable_length.png" width="200"> <img src="images/cable_loss.png" width="200"> <img src="images/cable_z0.png" width="200"> <img src="images/cable_fault.png" width="200">

TOOLS → **CABLE**. The cable goes to **port 1**, the **far end stays open** (or is shorted) – then
the whole signal comes back. Choose the measurement on the left, **MEASURE** (or the middle key)
measures. Top right **VF**, the velocity factor of the cable: tap to step through
RG58/RG213/RG174 (0.66), H155/RG8X (0.79), Aircell 7/H2000 (0.83), LMR400/Aircom (0.85),
Ecoflex 10/15 (0.86) and air (1.00 = electrical length).

| Button | What it measures |
|---|---|
| **LENGTH** | length from the delay (phase over a wide sweep), plus the electrical length and the frequency at which the cable is λ/4 long. A wrong VF gives a wrong length. |
| **LOSS** | loss one way (half the return loss) at 1.8 / 3.6 / 7.1 / 14 / 29 / 50 / 145 / 435 MHz; after a length measurement also in dB per 100 m |
| **Z0** | characteristic impedance: first measure with the end **open**, then with the end **shorted** (inner to shield). Z0 = √(Z open · Z short) over many frequencies, the median; plus "looks like a 50 Ω cable". |
| **FAULT** | fault location: how much comes back from which distance. **RANGE** 15 / 50 / 150 m (shorter = finer). The open end is the biggest peak; plugs, kinks or wet spots before it show as smaller peaks. With a 50 Ω load at the end only the faults show. The list gives the peaks in order. |

For exact values [calibrate](#15-calibration) first, over the whole range (FULL).

## 13. S21 – transmission

<img src="images/s21_no_thru.png" width="200"> <img src="images/s21_thru_ask.png" width="200"> <img src="images/s21_thru_done.png" width="200"> <img src="images/s21_filter.png" width="200">

EXTRA → **S21** measures what comes through from **port 1 to port 2** – for filters, attenuators,
amplifiers or cables. New since 0.2.9.

1. **RANGE** picks the range: 1–30 MHz, 1–60 MHz, 50–200 MHz, 100–500 MHz, 400 MHz–1 GHz,
   50 kHz–1.5 GHz, 50 kHz–3 GHz.
2. **THRU:** join port 1 and port 2 with the cable (or adapter) you will measure with → MEASURE.
   That becomes 0 dB for this range (stored, also after switching off). Without THRU the footer
   says "NO THRU FOR THIS RANGE" and the values are raw.
3. Optional **ISO** (isolation): 50 Ω loads on both ports → MEASURE. Takes away what leaks inside
   the unit – only needed for very deep notch filters. After THRU.
4. Put the device under test between port 1 and port 2.

Shown: the curve in dB, the **marker** (tap or ◀ ▶) with **S21** in dB and the **phase**, the
**peak** (highest value and frequency) and the **−3 dB bandwidth** around the peak. **HOLD** (or
the middle key) stops measuring.

Over USB, `data 1` and `scan … 4` now give real S21 values (e.g. for NanoVNA-Saver). `s21test`
prints the levels of the reference and of port 2 at all four receiver gains, `s21gain 0…3` sets
the gain (default 0; a THRU only counts for the gain it was taken with).

## 14. ANTENNA CALCULATOR – working out antennas

<img src="images/ant_dipole.png" width="200"> <img src="images/ant_invv.png" width="200"> <img src="images/ant_vertical.png" width="200"> <img src="images/ant_efhw.png" width="200">
<img src="images/ant_tune_ready.png" width="200"> <img src="images/ant_tune_result.png" width="200">

EXTRA → **ANTENNA** works out the start lengths of simple wire antennas and then helps tuning
them. New in 0.4.6.

At the top choose the **band** (tap, or ◀ ▶ = next band, middle of the band) or type the
**frequency**. The **WIRE** switch picks bare wire (factor 0.95) or insulated wire (0.93; the
insulation slows the wave on the wire a little).

| Antenna | shows |
|---|---|
| **DIPOLE** | total length, each leg, feed impedance (50–75 Ω, depending on height), half a wavelength in air |
| **INV-V** | inverted V with an apex of 90° or 120° (tap): total, each leg, how far the ends hang below the top |
| **VERT** | λ/4 vertical: radiator, 2–4 radials; radials 45° down (about 50 Ω) or flat (about 36 Ω) |
| **EFHW** | end-fed half wave with a 49:1 transformer: wire, counterpoise, the other bands the same wire works on |

The formulas give a **start value**. Height, wire, trees and roofs move the resonance, so cut a bit
long and then tune with **TUNE**.

**TUNE** (or **TUNE THIS ANTENNA**) takes the antenna and the target frequency:

1. Calibrate first (TOOLS → CALIB).
2. The antenna, built with the calculator's lengths, to port 1 → **MEASURE**.
3. The unit measures from −20 % to +20 % around the target and looks for the SWR minimum, the real
   resonance.
4. It shows how much to cut from (or add to) **each leg** (vertical: the radiator, EFHW: the wire),
   in cm and in per cent, with the SWR curve, resonance (red) and target (blue). The per cent figure
   holds even if the antenna was built to another length.
5. Cut a little less, then **MEASURE AGAIN**. Within 0.5 % of the target it shows **OK**.

If there is no clear SWR dip in the range (check the connection, or the antenna is far off), it says
"NO CLEAR SWR DIP". FREE with a wider range helps then.

## 15. Calibration

<img src="images/cal_start.png" width="200"> <img src="images/cal_after_open.png" width="200">

TOOLS → **CALIB**. The assistant leads through **OPEN**, **SHORT** and **LOAD** (50 Ω) on port 1:

1. Connect the standard, tap **OK · MEASURE** (or the middle key). Measuring takes a few seconds;
   the button shows the progress.
2. The next standard is shown. Any step can be repeated on its own from the side bar or the rows.
3. After the last step, **SAVE · FINISH**.

One run calibrates **three ranges at once**: full (50 kHz – 3 GHz), HF (50 kHz – 60 MHz, fine
steps for 160 m to 6 m) and VHF/UHF (50 – 500 MHz). Every measurement uses the best fitting one
automatically. THRU for port 2 belongs to the [S21 measurement](#13-s21--transmission) and is done
there.

Calibrate at the end of the cable that the antenna will be connected to.

### Reminder: calibrate regularly

<img src="images/calhint_starts.png" width="200"> <img src="images/calhint_temp.png" width="200">

A calibration does not last for ever: **temperature**, **another cable or adapter** and **worn
plugs** shift the readings over time. So EasyVNA TNG reminds you:

- **From the 10th start** since the last calibration, "TIME TO CALIBRATE" appears after the boot
  screen. If the unit is **not calibrated at all**, the note comes at every start.
- When the **temperature** inside the unit has changed by **10 °C or more** since calibrating –
  e.g. calibrated indoors, measuring outdoors in winter. The unit checks this in the main menu
  every 30 seconds (from 90 seconds after switching on); the note comes once per power-on. It uses
  the processor's own temperature sensor; the value shows the change, not the room temperature.

**CALIBRATE NOW** starts the calibration wizard, **LATER** carries on as usual (the note after
starts comes back at the next start). SETUP → INFO shows under **CAL AGE** how many starts old the
calibration is and how the temperature has changed since.

## 16. Entering a frequency

<img src="images/keypad.png" width="200">

Type the number (with a point for decimals), then the unit **KHZ** or **MHZ** – that completes
the entry. **DEL** deletes the last digit, **BACK** cancels. Allowed: 50 kHz to 3000 MHz.

## 17. SETUP

<img src="images/setup_call_page.png" width="200"> <img src="images/setup_iaru.png" width="200"> <img src="images/setup_screen.png" width="200"> <img src="images/setup_sound.png" width="200"> <img src="images/setup_boot.png" width="200">

| Button | Content |
|---|---|
| **CALL** | keyboard for the callsign; switch at the top between **HAM CALLSIGN** and **CB SKIP** (CB has a space key instead of "/"). Up to 10 characters. **SAVE** stores it and shows the boot screen as a check. |
| **IARU** | IARU region 1, 2 or 3 (band edges in HAM) |
| **SCREEN** | colour scheme · **ROTATE 180°** (turn picture and touch) · **TOUCH** (calibrate the touch screen again, 3 targets) |
| **SOUND** | **START SOUND** (a short fanfare of its own at switch-on, on/off) · **SWR ALARM FROM** (from which step the alarm sounds: 1.5 / 2.0 / 2.5 / 3.0) · **ALARM IN SINGLE / HAM / ASSIST** (alarm tone per mode on/off) |
| **INFO** | version, device, display ID, battery, calibration status, USB, licences · **RF CHECK** (receiver test, see below) |
| **BOOT** | splash on/off · favourite (tap to clear) · ASK AT START (forget the callsign, ask again at the next start) |

**INFO** (SETUP → INFO, bottom button of the side bar): version, device, display ID, battery, calibration status, USB.

<img src="images/info.png" width="200">

### RF CHECK (receiver test)

<img src="images/info_rfcheck.png" width="200">

SETUP → INFO → **RF CHECK** tests the receiver at 3.6, 14.2, 50 and 145 MHz. Put a 50 Ω dummy load
on port 1 first. The table shows:

| Column | Meaning | good unit (Rev.D) |
|---|---|---|
| **REF** | strength of the reference signal at the ADC (raw peak to peak, full scale 4095) | about 290–570 |
| **PORT** | what comes back from the dummy load | small, about 15–70 |
| **NOISE** | how much 16 readings in a row scatter | 0.000–0.001 |
| **IF HZ** | how far the IF is off the ADC clock | a fixed value, e.g. −7, the same at all frequencies |

If readings jump, a photo of this table helps finding out why.

## 18. Themes and rotation

<img src="images/theme_dialog.png" width="200"> <img src="images/main_bw.png" width="200"> <img src="images/main_wb.png" width="200">

Three colour schemes: **LCARS COLOR**, **BLACK / WHITE** (white on black) and **WHITE / BLACK**
(black on white, good in sunlight). Choose with the THEME corner at the bottom left,
or SETUP → SCREEN.

<img src="images/rotate_dialog.png" width="200">

**Rotation:** SETUP → SCREEN → ROTATE 180°, or the DISPLAY corner at the top left → ROTATE. Picture and touch turn upside down, and
the left and right keys swap too – handy when the connectors should point up. Tapping it again
turns it back.

## 19. USB

On the PC, EasyVNA TNG appears as a serial port (VID/PID 0483:5740, like every NanoVNA) with a
NanoVNA-style command line (prompt `ch> `):

| Command | Action |
|---|---|
| `info`, `version` | firmware and calibration status |
| `sweep start stop [points]` | range for `data` / `frequencies` |
| `data 0` / `data 1` | S11 / S21 as real and imaginary part (S21 normalised with THRU if there is one) |
| `frequencies` | the frequencies of the range |
| `scan start stop [points] [mask]` | measure and print (mask 1 = frequency, 2 = S11, 4 = S21) |
| `pause`, `resume` | stop / continue measuring on the device |
| `callsign [text]` | read / set the callsign |
| `capture` | the screen as 480 × 800 RGB565, big endian |
| `ecapb last y0 n` | rows y0 … y0+n−1, each with its length (the Web App checks every row and asks again on errors) |
| `ecap [frame]` | the screen packed, only when something changed (for the Web App) |
| `easy` | answers `EasyVNA-TNG <version> 480 800` (how the Web App knows the device) |
| `etap x y [ms]` | tap the screen (remote control) |
| `ekey left\|mid\|right\|long` | press a key (`long` = middle key held) |
| `s21test` | levels of the reference and port 2 at 9 frequencies and 4 gains |
| `s21gain [0…3]` | read / set the receiver gain for port 2 |
| `lcdtest` | checks how the screen hands pixels back (for screen copy trouble) |
| `touchcal`, `reset` | touch calibration / restart |

### Web App: the screen on the PC, and measuring

At https://alpineradiowaves.github.io/EasyVNA/#app (Chrome or Edge) choose
"EasyVNA TNG (NanoVNA-F V2)" (or "Auto") under **Device** and click **Connect**:

- **Screen Mirror** shows the screen live (480 × 800). Click = tap, press and hold = hold
  (2 s = favourite). The buttons ◀ / MIDDLE / ▶ / MIDDLE LONG are the three keys.
- **Measure** measures over USB (up to 2001 points, in pieces of 101) and shows SWR, Smith, Z,
  return loss; save as S1P, S2P, CSV or PNG.

For the screen copy the firmware reads the screen back. The first time it checks with four
pixels in the top left corner how the screen hands them back; the screen is drawn again after.
If the picture in the Web App stays black, please send the answer to `lcdtest`.

The USB part is the least tried part of this version.

## 20. Troubleshooting

| Problem | Solution |
|---|---|
| No drive for the update | switch off, hold the middle key and only then switch on; keep holding until the drive appears |
| The save dialog does not save to the drive | download `update.bin` and copy it to the drive by hand |
| Touch misses | SETUP → SCREEN → TOUCH |
| "NO CAL" at the bottom | run TOOLS → CALIB |
| Values jump / look wrong | calibrate again, check the connectors; SETUP → INFO → RF CHECK with a dummy load, photo to OE4JHW |
| Red message "RECEIVER …" or "CLOCK …" at start | send a photo to OE4JHW; back to the stock firmware: see [chapter 2](#2-installing) |
| Screen stays black | back to the stock firmware (chapter 2), and please report it |

Feedback and photos please via GitHub or YouTube to OE4JHW.
