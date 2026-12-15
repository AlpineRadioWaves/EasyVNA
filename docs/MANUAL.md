# EasyVNA – User Manual

**Version 0.6.3** · Firmware for NanoVNA-H and NanoVNA-H4 · Author: OE4JHW ·
[youtube.com/@AH6UN_OE4JHW](https://youtube.com/@AH6UN_OE4JHW)

EasyVNA turns the NanoVNA into an easy to use antenna analyzer in the style of the
RigExpert Stick Pro: portrait display, big readable values and clear measuring modes
instead of nested menus. EasyVNA is based on the NanoVNA-D firmware by DiSlord and is
licensed under the GNU GPL v3.

> Deutsche Version: [HANDBUCH.md](HANDBUCH.md) · Changes per version: [CHANGELOG.md](../CHANGELOG.md)

---

## Contents

1. [Which firmware file?](#1-which-firmware-file)
2. [Installing the firmware](#2-installing-the-firmware)
3. [Getting started](#3-getting-started)
4. [Controls](#4-controls)
5. [Main menu](#5-main-menu)
6. [Page SWR](#6-page-swr): Single, Multi, HAM, Free
7. [Page TOOLS](#7-page-tools): Bound, TDR, R&X, RLoss
8. [Page CABLE](#8-page-cable): StubT, cLen, cImp, cLoss
9. [Page EXTRA](#9-page-extra): Smith, S21, |Z|, Phase
10. [Page SETUP](#10-page-setup): Calib, Memory, Config, Info
11. [Entering a frequency](#11-entering-a-frequency)
12. [Themes](#12-themes)
13. [USB operation and PC software](#13-usb-operation-and-pc-software)
14. [Troubleshooting](#14-troubleshooting)

---

## 1. Which firmware file?

The firmware files carry the version in their name:

| File | Processor | Device |
|---|---|---|
| `EasyVNA_H_v0.6.3.bin` | STM32F072 | NanoVNA-H (2.8″ and many 4″ devices) |
| `EasyVNA_H4_v0.6.3.bin` | STM32F303 | NanoVNA-H4 |

**Choose by the processor, not by the label on the case.** Many devices with a 4″
display sold as "H4" use the NanoVNA-H board (STM32F072, 320×240 pixels). The processor
is printed on the chip on the board. With EasyVNA installed, SETUP → Info shows it in
the line "Board".

With the wrong file the screen stays white. Then just flash the other file.

## 2. Installing the firmware

### Easiest: web flasher

With Google Chrome or Microsoft Edge on a PC: open the **[EasyVNA website](https://alpineradiowaves.github.io/EasyVNA/#flasher)**, tab **Web Flasher**,
put the NanoVNA into DFU mode (see step 1 below) and click "Connect & flash". The flasher
detects the processor and picks the right file itself. Settings and calibrations in the
device are kept.

On Windows the browser may need the "WinUSB" driver for "STM32 BOOTLOADER". You can
install it with the program Zadig.

### With dfu-util or other programs

1. **Enter DFU mode:** switch the device off, **hold the jog switch pressed** and switch
   it on. The screen stays white (dark on some devices) and the PC sees a "STM32 BOOTLOADER". If EasyVNA is
   already installed you can also use SETUP → Config → DFU.
2. **Flash**, for example with `dfu-util`:

   ```
   dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D EasyVNA_H_v0.6.3.bin
   ```

   You can also use the firmware update of NanoVNA-App or STM32CubeProgrammer
   (connection "USB", start address 0x08000000).
3. Switch the device off and on.
4. **Calibrate again** (SETUP → Calib, see [chapter 10](#calib)).

> **Important on the NanoVNA-H:** EasyVNA uses the flash differently from other
> firmware. It reserves more room for the program and keeps only 3 memory slots. After
> switching from another firmware, or from EasyVNA before 0.3.5, saved calibrations are
> invalid or shifted. Please calibrate once. The settings (touch calibration etc.) are
> kept.

## 3. Getting started

1. After switching on the splash screen is shown for 3 seconds. A jog push or a touch
   skips it, Config → Splash switches it off. Then you see the main menu. Under
   A long press on a tile makes it the start screen (see [favorite](#favorite)).
2. If touch does not hit the right place: open SETUP → Config → Touch cal with the jog
   switch and tap the two crosses.
3. Calibrate: SETUP → Calib, follow the steps (OPEN, SHORT, LOAD). Set the frequency range
   before under Config → Range.
4. Connect the antenna (port 1 / CH0) and choose e.g. SWR → HAM.

<img src="images/splash.png" width="200"> <img src="images/menu_swr.png" width="200"> <img src="images/ham.png" width="200">

## 4. Controls

The Stick Pro has six keys, the NanoVNA a jog switch and a touch screen. EasyVNA maps
the keys like this:

| Stick Pro | NanoVNA |
|---|---|
| ◄ / ► | jog left / right (hold to repeat) |
| OK (start/stop, confirm) | jog push |
| Double OK (measure in a loop) | jog push twice |
| Back / main menu | jog long push, or the **BACK** button bottom left |
| − / + | touch the left / right third of the screen |
| OK | touch the center of the screen |

Also:

* **BACK** bottom left on every screen (except the main menu) goes back.
* Touching the **frequency in the title** (Single, Free & co., StubT) opens the
  [frequency entry](#11-entering-a-frequency).
* Holding − / + repeats, e.g. to change the frequency quickly.
* Any key or touch closes a message (popup).

**In the charts:**

* Orange trace: measured value
* Red dashed line: minimum (SWR) or maximum (S21)
* White solid line: marker in the middle (center frequency)
* "L" top right: measuring in a loop
* Blinking dot top right (Single): measurement running

## 5. Main menu

<img src="images/menu_swr.png" width="180"> <img src="images/menu_tools.png" width="180"> <img src="images/menu_cable.png" width="180"> <img src="images/menu_extra.png" width="180"> <img src="images/menu_setup.png" width="180">

The main menu has five pages with four entries each, shown as tiles or as a list
(see below):

| Page | Tiles |
|---|---|
| SWR | Single, Multi, HAM, Free |
| TOOLS | Bound, TDR, R&X, RLoss |
| CABLE | StubT, cLen, cImp, cLoss |
| EXTRA | Smith, S21, \|Z\|, Phase |
| SETUP | Calib, Memory, Config, Info |

* **Start a tile:** touch it (starts on release), or select it with jog ◄ ► and push.
* **Change the page:** touch the arrows **◄** / **►** bottom left and right, or jog long
  push (next page). Touching the page name does not change the page.
* **Hold the page name for 2 seconds:** turns the screen by 180° (saved, like Config → Rotate).
* **Tap the page name 5 times quickly:** switches between **tiles** and **list** (saved).
  The list shows the four entries of the page one below the other, each with a short
  description.

<img src="images/menu_swr.png" width="180"> <img src="images/menu_list.png" width="180">
* **Status line:** calibrated frequency range (or red "NO CAL") and battery.

<a id="favorite"></a>
**Favorite = start screen**

<img src="images/menu_favorite.png" width="180">

* **Press and hold** a tile (2 seconds) to make it the favorite:
  after power on the device starts directly in this mode. The tile gets a small star ★
  and "Start: …" is shown for a moment.
* **Press and hold** the favorite tile again to remove it. The device starts with the main
  menu again ("Start: Menu").
* Works in the tile and in the list view, for all entries of the pages SWR, TOOLS, CABLE
  and EXTRA. With the jog switch use
  Config → Start.

## 6. Page SWR

### Single – all values at one frequency

<img src="images/single_1.png" width="160"> <img src="images/single_2.png" width="160"> <img src="images/single_3.png" width="160"> <img src="images/single_4.png" width="160"> <img src="images/single_5.png" width="160">

Measures continuously at one frequency (default 7.100 MHz). Five pages:

| Page | Values |
|---|---|
| 1 | SWR (big) and return loss (dB) |
| 2 | \|Z\|, R and X as series circuit (Ω) |
| 3 | \|Z\|, L and C as series circuit |
| 4 | \|Γ\| (reflection coefficient), Rp and Xp as parallel circuit |
| 5 | phase, Lp and Cp as parallel circuit |

* **◄ ►** or touching ◄ / ► at the bottom: change the page
* **− / +**: change the frequency by 1 kHz. Holding speeds up to 10 kHz, 100 kHz and 1 MHz.
* **Touch the frequency:** enter it directly
* **OK**: pause / continue the measurement

> **Negative L or C values** show, like on the Stick Pro, how much inductance or
> capacitance you have to add to compensate the reactance.

### Multi – all bands at a glance

<img src="images/multi_scan.png" width="180"> <img src="images/multi.png" width="180"> <img src="images/multi_none.png" width="180">

Measures all amateur radio bands one after the other and rates each band with stars:

| Stars | SWR |
|---|---|
| ★★★★★ | 1.0 – 1.1 |
| ★★★★ | 1.1 – 1.15 |
| ★★★ | 1.15 – 1.3 |
| ★★ | 1.3 – 1.7 |
| ★ | 1.7 – 3.0 |

Bands with SWR above 3 are not shown. Each result shows the band, the stars, the lowest
SWR and its frequency.

* **◄ ►**: browse the bands found
* **− / +**: open the selected band in HAM mode
* **OK**: measure again

If no resonance is found, the SWR is above 3 everywhere. Check the antenna and the cable.

### HAM – SWR chart of a band

<img src="images/ham.png" width="180"> <img src="images/ham_long.png" width="180"> <img src="images/ham_short.png" width="180">

SWR chart of an amateur radio band (IARU Region 1): 2200 m, 630 m, 160 m, 80 m, 60 m,
40 m, 30 m, 20 m, 17 m, 15 m, 12 m, 11 m (CB), 10 m, 6 m, 2 m, 70 cm.

* The dark stripes on the left and right are outside the band, so you see a resonance
  just next to the band.
* The bottom line shows the lowest SWR (∧) and its frequency, marked by the red line.
* **Length hint** below the title, from the resonance (lowest SWR):
  * **OK** (green): resonance in the middle half of the band
  * **too long, shorten by x %** (orange): resonance below the band center, shorten the
    antenna by about x %
  * **too short, lengthen by x %** (red): resonance above the band center, make the
    antenna about x % longer
  * Without a percentage: the resonance is outside the chart, only the direction is known.

  The percentage assumes that length and resonance frequency are inversely proportional.
  It holds for simple dipoles and ground planes. With loading coils, traps or capacity hats
  the needed change is often different: shorten in small steps and measure again.
* **◄ ►** or the **arrows top left / right**: change the band
* **− / +**: switch to Free mode with this band
* **OK**: measure once. **Double OK**: measure in a loop ("L"), OK stops it.

### Free – any frequency range

<img src="images/free.png" width="200">

Classic SWR chart over a range you choose. The title shows center ± half span,
e.g. "10.100±5M".

* **◄ ►**: move the center (by 1/10 of the span; hold = faster)
* **− / +**: change the span (10 kHz … 1 GHz)
* **Touch the title:** enter the center frequency
* **OK** / **Double OK**: measure once / in a loop
* Bottom line: SWR at the marker (white line in the middle) and lowest SWR (∧, red line)

Free, Bound, R&X, RLoss, cLoss, Smith, S21, |Z| and Phase share **the same center and
span**, so you can switch between these views without setting it again.

## 7. Page TOOLS

### Bound – bandwidth below an SWR limit

<img src="images/bound.png" width="180"> <img src="images/bound_fail.png" width="180">

Shows the range where the SWR stays below a limit.

* Color bar over the measured range: **green** = SWR below the limit, **red** = above,
  white mark = center frequency
* **Lo / Hi**: lower and upper edge ("<" or ">" = beyond the measured range, increase
  the span)
* **BW**: usable bandwidth, **SWR**: lowest SWR
* **− / +**: limit 1.5 · 2.0 · 2.5 · 3.0
* **◄ ►**: move the center. Set the span in Free mode.
* If the SWR is above the limit everywhere, a red message is shown.

### TDR – fault location on a cable

<img src="images/tdr.png" width="200">

Time domain reflectometry: reflection over distance. The red line and the bottom value
show the distance of the strongest reflection, usually the cable end, a connector or a
fault.

* **− / +**: range 5, 10, 25, 50, 100, 200, 500 m
* **◄ ►**: velocity factor (VF) of the cable, e.g. 66 % for RG-58/RG-213 (solid PE),
  82 – 85 % for foam dielectric (e.g. Aircell, Ecoflex)
* **OK** / **Double OK**: measure once / in a loop

### R&X – resistance and reactance

<img src="images/rx.png" width="200">

R (orange) and X (white) over frequency, scaled automatically. The bottom line shows R
and X at the marker. Controls like Free.

### RLoss – return loss

<img src="images/rloss.png" width="200">

S11 in dB (0 to −40 dB) over frequency. The bottom line shows the return loss at the
marker and the best value. Controls like Free.

## 8. Page CABLE

For StubT, cLen and cImp EasyVNA searches the first λ/4 resonance of the cable. The
cable end may be **open or shorted**. A green result means the measurement worked. The
red message "No resonance" means no resonance was found in the range. **OK** measures again.

### StubT – stub tuning

<img src="images/stubt.png" width="200">

For λ/4 stubs (traps, filters).

* **Target**: target frequency. Touch the title to enter it, ◄ ► / − / + change it by
  0.1 %. Then push OK to measure.
* **Res**: measured resonance of the stub (searched in target ± 40 %)
* Result:
  * **OK** (green): within 0.5 % of the target
  * **cut x %** (orange): stub too long, shorten by x %
  * **add x %** (red): stub too short, make it x % longer

### cLen – cable length

<img src="images/clen.png" width="200">

Length from the λ/4 resonance: length = VF · c / (4 · f).

* **◄ ► / − / +**: set the velocity factor (VF). The result updates at once.
* Range about 0.5 m to 400 m (with VF 66 %)

### cImp – cable impedance

<img src="images/cimp.png" width="200">

Characteristic impedance Z0 of the cable: at λ/8 (half the resonance frequency) the
magnitude of the input impedance equals Z0. Typically 50 Ω or 75 Ω.

### cLoss – cable loss

<img src="images/closs.png" width="200">

Loss of the cable (one way) over frequency, measured with open or shorted end:
loss = return loss / 2. The bottom line shows the value at the marker. Controls like Free.

## 9. Page EXTRA

All four views use the controls of Free.

| | |
|---|---|
| <img src="images/smith.png" width="180"> | **Smith** – Smith chart of S11. The white square is the marker in the middle of the range, the bottom line shows R and X. |
| <img src="images/s21.png" width="180"> | **S21** – transmission port 1 → port 2 in dB (filters, attenuators, amplifiers). The bottom line shows the value at the marker and the maximum. Calibrate with THRU for exact values. |
| <img src="images/zabs.png" width="180"> | **\|Z\|** – magnitude of the impedance over frequency |
| <img src="images/phase.png" width="180"> | **Phase** – phase of S11 in degrees |

## 10. Page SETUP

<a id="calib"></a>
### Calib – calibration assistant

<img src="images/calib_1.png" width="160"> <img src="images/calib_2.png" width="160"> <img src="images/calib_3.png" width="160"> <img src="images/calib_4.png" width="160">

The assistant guides you step by step:

1. **Connect OPEN** – open standard on port 1, then **OK**
2. **Connect SHORT** – short on port 1, then **OK**
3. **Connect LOAD** – 50 Ω load on port 1, then **OK**
4. **Connect THRU** – connect port 1 to port 2, then **OK**. Use **Skip** if you only
   measure antennas.
5. **Calibration saved** – the calibration is saved automatically in the current memory
   slot (slot 1 if none was used yet). **OK** goes back to the main menu.

* The bar **O S L T** shows the progress: green = done.
* **BACK** aborts and loads the previously saved calibration again.
* Set the frequency range under **Config → Range** (50 kHz to 60, 200, 450, 900 or
  1500 MHz). A smaller range gives more exact values for HF.
* Outside the calibrated range the values are not exact. The status line of the main
  menu shows the range.

### Memory – memory slots

<img src="images/memory.png" width="200">

Saves and loads calibration and settings. The NanoVNA-H has 3 slots, the NanoVNA-H4
has 7.

* **Load n**: load a slot, **Save n**: save the current state
* On the right you see the calibrated range of the slot or "empty". The star (*) marks
  the current slot, where the calibration assistant saves too.

### Config – settings

<img src="images/config.png" width="180"> <img src="images/config_2.png" width="180"> <img src="images/datetime.png" width="180">

| Row | Function |
|---|---|
| Range | frequency range of the calibration |
| Theme | color scheme (see [Themes](#12-themes)) – saved at once |
| Rotate | turn the screen by 180° – saved at once (also: hold the page name in the main menu for 2 s) |
| IF BW | measuring bandwidth: smaller = more exact and less noise, but slower |
| VF | velocity factor for TDR and cLen |
| Start | screen after power on: Menu or a tile (like the [favorite](#favorite)) – saved at once |
| Splash | splash screen (3 s) on / off – saved at once |
| Date/Time | sub menu for year, month, day, hour, minute |
| Bright | brightness (NanoVNA-H4 only) |
| Touch cal | touch calibration: tap the two crosses |
| DFU | firmware update mode (restart the device to leave it) |
| Save | save IF BW, VF and brightness (VF together with the current memory slot) |

Lists: **◄ ►** select a row, **OK** runs it or steps the value, **− / +** change the
value. Touching a row selects it. Touching the selected row again works as − on the
left, OK in the middle and + on the right. Small arrows at the top or bottom show more rows.

### Info

<img src="images/info.png" width="200">

Version, board (processor) and author.

## 11. Entering a frequency

<img src="images/freq_edit.png" width="200">

Opens when you touch the frequency in the title. The frequency has 7 digits
(MHz.kHz, e.g. 0007.100 = 7.100 MHz).

* **Touch a digit** to select it, **push the jog switch** for the next digit.
* **◄ ►**, **− / +** or touching above / below the digits: change the value
* **OK** (bottom right) or **Double OK**: accept
* **BACK**: cancel

## 12. Themes

<img src="images/menu_swr.png" width="160"> <img src="images/theme_bw.png" width="160"> <img src="images/theme_wb.png" width="160"> <img src="images/theme_green.png" width="160">

Under Config → Theme:

| Theme | Look |
|---|---|
| Orange | orange on black (default) |
| Black/White | black on white – easy to read in sunlight |
| White/Black | white on black |
| Green | light green on black, like the original Stick Pro display |

Red (minimum, warnings) and green (good results) stay in all themes.

## 13. USB operation and PC software

### Web App (in the browser)

The **[EasyVNA website](https://alpineradiowaves.github.io/EasyVNA/#app)** has the tab
**Web App**: the same functions as EasyVNA Desktop (screen mirror and measure) without
installation. It runs in Google Chrome, Microsoft Edge and other Chromium browsers on a PC
(Web Serial). Click **Connect** and choose the NanoVNA; **Demo device** shows everything
without a device. Data (.s1p, .s2p, .csv) and pictures go to the download folder.

### EasyVNA Desktop

**EasyVNA Desktop** runs on Windows, macOS and Linux (folder [`desktop/`](../desktop/)).
Remote control needs **EasyVNA firmware 0.6.3 or later**; with other NanoVNA-D firmware
it only shows the screen.

**Screen Mirror** – the NanoVNA screen live on the PC:

![Screen mirror](images/desktop_mirror.png)

- **Click** on the picture = tap on the device. **Hold the mouse button** = press and hold
  (e.g. 2 s for the favorite tile; a ring shows the hold time).
- **Mouse wheel** = + / −, buttons **◀ OK ▶ − BACK +** like the jog switch.
  Keyboard: arrow keys, Enter = OK, Esc = BACK.
- **Zoom** 1×–4×, **Save PNG** saves the screen (sharp pixels, at the zoom size),
  **Copy** puts it on the clipboard – handy for videos and guides.
- The PC sends the tap when the mouse button is released, with the time it was held.

**Measure** – measuring and analysing on the PC:

![Measurement on the PC](images/desktop_ham.png)

- Choose the range with **Start / Stop** (e.g. `7.1M`, `7100k`, `145M`) or a **HAM band**;
  the band is shaded in the chart. **Points** up to 2001 (measured in pieces of 101).
  **Sweep** (F5) measures once, **Continuous** all the time.
- Charts: **SWR, Return loss, R + jX, |Z|, Phase, Smith, S21** (S21 only with
  "Measure S21" and port 2).
- **Marker**: click into the chart or drag the line; shows SWR, RL, Z, |Z|, L or C,
  phase, |Γ| and S21. "At min SWR" puts it on the SWR minimum.
- **Result**: minimum, range with SWR < 2 and – with a HAM band – the same hint as the
  device: *too long, shorten* / *too short, lengthen* / *OK*.
- **Keep as reference** shows the current trace grey and dashed to compare
  (e.g. before and after shortening the antenna).
- **Save…** as Touchstone **.s1p / .s2p** or **.csv** (separator `;`),
  **Open…** loads .s1p/.s2p, **Save chart as PNG** saves the chart.
- After a measurement the program restores the range of the device; the device then
  goes on measuring by itself.

![SWR over 1–30 MHz](images/desktop_swr.png)

**Demo:** the port list always has "Demo device" – a simulated NanoVNA to try the
program without hardware.

**Installation:** ready programs (Windows .exe, macOS .app, Linux) are built with
GitHub Actions, see [desktop/README.md](../desktop/README.md). Or with Python 3.9+:

```
cd desktop
pip install -r requirements.txt
python run.py
```

Linux: the user needs access to `/dev/ttyACM0` (`sudo usermod -aG dialout $USER`,
then log in again).

### Other programs

The USB interface of NanoVNA-D is kept. **NanoVNA-Saver** or **NanoVNA-App** can measure,
read data and manage calibrations. Only **one** program can have the port open at a time.

Extra commands of EasyVNA (0.6.3 and later): `easy` (version and screen size),
`capture` (screen in portrait, RGB565), `etap x y [ms]` (tap),
`ekey left|right|minus|plus|ok|back|double` (keys), `ecap [n]` (packed screen, only when changed).

## 14. Troubleshooting

| Problem | Solution |
|---|---|
| Screen stays white after flashing | Wrong file: flash the other one (_H or _H4), see [chapter 1](#1-which-firmware-file) |
| Touch hits the wrong place | Open SETUP → Config → Touch cal with the jog switch and tap the crosses |
| "NO CAL" in the status line | Run SETUP → Calib |
| Values look wrong | Is the frequency inside the calibrated range (status line)? Change Range and calibrate again |
| Multi finds nothing | SWR is above 3 everywhere: check antenna, cable and connectors |
| cLen / StubT / cImp: "No resonance" | Cable too long or too short for the range, or the end is neither open nor shorted |
| Screen upside down | In the main menu hold the page name at the bottom for 2 seconds, or SETUP → Config → Rotate |
| Main menu shows a list instead of tiles (or the other way round) | Tap the page name at the bottom 5 times quickly |
| Touching the page name does not change the page | Pages change only with the arrows ◄ / ► left and right of it |
| PC program: "No connection" | Device on and not in DFU mode? Close other programs (NanoVNA-Saver …). Linux: group `dialout` |
| PC program: clicks do nothing | Flash firmware 0.6.3 or later; older versions only show the picture |

---

EasyVNA © 2026 OE4JHW · based on [NanoVNA-D](https://github.com/DiSlord/NanoVNA-D)
by Dmitry (DiSlord) and the NanoVNA firmware by TAKAHASHI Tomohiro (edy555) ·
license GNU GPL v3
