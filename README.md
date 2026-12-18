# EasyVNA

Alternative firmware for the NanoVNA antenna analyzer, with a user interface
modelled on the RigExpert Stick Pro: portrait display, big readable values,
and the measuring modes Single, Multi, HAM and Free (more to follow).

**Website: [alpineradiowaves.github.io/EasyVNA](https://alpineradiowaves.github.io/EasyVNA/)** (Chrome / Edge)
– overview in 9 languages, **Web Flasher** (flash EasyVNA from the browser) and
**Web App** (screen mirror and measurements in the browser, no installation).

**Download:** firmware in [firmware/](firmware/) ·
manual as PDF: [English](docs/EasyVNA_MANUAL_v0.6.3.pdf) · [Deutsch](docs/EasyVNA_HANDBUCH_v0.6.3.pdf)

**Editions:** **EasyVNA Classic** (this page, NanoVNA-H and H4) ·
**EasyVNA XP** – task menu (ANTENNA, CABLE, PARTS, EXPERT, DEVICE), key bar BACK | action | MORE,
colored verdicts, HAM HOLD and "cut / add cm" hint; NanoVNA-H (tested) and NanoVNA-H4 (not yet tested):
[`firmware/`](firmware/) `EasyVNA_XP_H_v0.2.0.bin`, `EasyVNA_XP_H4_v0.2.0.bin`, source `vna_modules/xp_ui.c`,
build `tools/release_xp.sh` (or `EDITION=XP TARGET=F072|F303 make`)

<img src="docs/images/xp_menu.png" width="160"> <img src="docs/images/xp_single.png" width="160"> <img src="docs/images/xp_ham.png" width="160">

**New:** [EasyVNA-TNG](tng/) – LCARS-style firmware for the NanoVNA-F V2 (4.3", 480 × 800) · manual: [English](tng/docs/MANUAL.md) · [Deutsch](tng/docs/HANDBUCH.md)

**Manual:** [English](docs/MANUAL.md) · [Deutsch](docs/HANDBUCH.md) · [Release notes](CHANGELOG.md)

<img src="docs/images/menu_swr.png" width="160"> <img src="docs/images/ham.png" width="160"> <img src="docs/images/single_1.png" width="160"> <img src="docs/images/smith.png" width="160">

EasyVNA is based on [NanoVNA-D](https://github.com/DiSlord/NanoVNA-D) by
Dmitry (DiSlord), which in turn is based on the original NanoVNA firmware by
TAKAHASHI Tomohiro (edy555). It is licensed under the GNU GPL v3.

Supported hardware: NanoVNA-H (STM32F072, 2.8") and NanoVNA-H4 (STM32F303, 4").

Choose the firmware by the processor, not by the label on the case: some
4" devices sold as "H4" use the NanoVNA-H board (STM32F072, 320x240 display).
SETUP -> Info shows the board (from EasyVNA 0.3.0 on).
`EasyVNA_H.bin` is for STM32F072, `EasyVNA_H4.bin` for STM32F303.

## Status

Version 0.5.0. The classic NanoVNA-D user interface is removed; everything is
done in the Stick style user interface. Not yet tested on all hardware.

Firmware files are named with the version: `EasyVNA_H_v0.6.3.bin`,
`EasyVNA_H4_v0.6.3.bin`. Build them with `tools/release.sh` (output in `release/`).

## Menu

| Page  | Tiles |
|---|---|
| SWR   | Single, Multi, HAM, Free |
| TOOLS | Bound, TDR, R&X, RLoss |
| CABLE | StubT, cLen, cImp, cLoss |
| EXTRA | Smith, S21, \|Z\|, Phase |
| SETUP | Calib, Memory, Config, Info |

## Controls

The Stick Pro has six keys, the NanoVNA a jog switch and a touch screen:

| Stick Pro | NanoVNA |
|---|---|
| < / > | jog left / right (hold to repeat) |
| OK (start/stop, confirm) | jog push |
| Double OK (measure in a loop) | jog double push |
| Back / main menu | jog long push, or the BACK button bottom left |
| - / + | touch left / right third of the screen |
| OK | touch center of the screen |

Main menu: touch a tile to start it, press and hold a tile (2 s) to make it the
start screen (favorite, marked with a star; hold again to remove it); the tab at the bottom shows the page; touch the arrows < / > (or jog long push) to change
the page. Hold the page name for 2 s to turn the screen by 180 degrees, tap it 5 times
quickly to switch between tiles and list view.

Lists (Calib, Memory, Config): < / > select a row, push runs it,
touch a row to select it, touch it again: left - / middle OK / right +.

## Modes

* **Single**: 5 pages (SWR/RL, |Z| R X, L C series, parallel, phase).
* **Multi**: rates every HAM band from 1 to 5 stars
  (5: SWR <= 1.1, 4: <= 1.15, 3: <= 1.3, 2: <= 1.7, 1: <= 3.0). IARU Region 1.
* **HAM**: SWR chart of a band with antenna length hint (OK / too long, shorten /
  too short, lengthen, with percentage); the arrows top left / right (or < / >)
  change the band, - / + switches to Free mode.
* **Free**, **R&X**, **RLoss**, **cLoss**, **Smith**, **S21**, **|Z|**, **Phase**:
  charts with center and span; < / > move the center, - / + change the span.
  They share center and span.
* **Bound**: range where SWR stays below a limit (- / + : 1.5 ... 3.0),
  red/green bar, edges and bandwidth.
* **TDR**: reflection over distance; - / + range 5 ... 500 m, < / > velocity factor.
* **cLen**: cable length from the lambda/4 resonance (open or shorted end),
  < / > velocity factor.
* **StubT**: lambda/4 stub tuning: target frequency, resonance and how much to cut.
* **cImp**: cable impedance (|Z| at lambda/8).
* **Calib**: assistant "Connect OPEN -> OK", SHORT, LOAD, THRU (Skip possible).
  The calibration is saved automatically in the current slot (slot 1 if none).
  BACK aborts and restores the saved calibration. The range is set in Config.
* **Memory**: load / save calibration and settings slots
  (NanoVNA-H: 3 slots, the area of slots 4 and 5 is used for program code;
  after updating from older versions calibrate again and save).
* **Config**: Range for calibration (50 kHz to 60 ... 1500 MHz),
  Theme (Orange, Black/White, White/Black, Green; saved at once), rotate 180 degrees,
  IF bandwidth, velocity factor, Start (screen after power on: Menu or any
  measuring tile; saved at once), Splash (3 s splash screen on / off),
  Date/Time (sub menu), brightness (H4),
  touch calibration, DFU mode, save settings.
  Touch calibration runs in portrait: tap the two crosses.

USB control (NanoVNA-Saver, NanoVNA-App via console commands) is kept.

## EasyVNA Desktop (PC program)

Screen mirror with mouse control and measurements on Windows, macOS and Linux:
see [desktop/](desktop/README.md) and chapter 13 of the manual.

![EasyVNA Desktop](docs/images/desktop_mirror.png)

## Screen preview on the PC

`tools/stick_sim/build.sh` renders all screens for both displays with gcc.

---

## Original NanoVNA-D README

NanoVNA - Very tiny handheld Vector Network Analyzer
==========================================================
[release]: https://github.com/DiSlord/NanoVNA-D/releases

<div align="center">
<img src="/doc/nanovna.jpg" width="480px">
</div>

# About

**NanoVNA-H** and **NanoVNA-H4** are very tiny handheld Vector Network Analyzers (VNA).
They are standalone portable devices withLCD and battery.
This project aims to provide improved firmware for this useful instrument for enthusiast.

This repository contains the source code of the improved NanoVNA-H and NanoVNA-H4 firmware.

The documentation describes the build and flash process on a MacOS or a Linux (Debian or Ubuntu) system, other Linux (or even BSD) systems may behave similar.

## Prepare ARM Cross Tools

**UPDATE**: Recent gcc version works to build NanoVNA, no need to use old version.

### MacOSX

Install cross tools and firmware updating tool.

    brew tap px4/px4
    brew install gcc-arm-none-eabi-80
    brew install dfu-util

### Linux (ubuntu)

Download arm cross tools from [here](https://developer.arm.com/tools-and-software/open-source-software/developer-tools/gnu-toolchain/gnu-rm/downloads).

    wget https://developer.arm.com/-/media/Files/downloads/gnu-rm/8-2018q4/gcc-arm-none-eabi-8-2018-q4-major-linux.tar.bz2
    sudo tar xfj gcc-arm-none-eabi-8-2018-q4-major-linux.tar.bz2 -C /usr/local
    PATH=/usr/local/gcc-arm-none-eabi-8-2018-q4-major/bin:$PATH
    sudo apt install -y dfu-util

### Debian

    sudo apt install gcc-arm-none-eabi
    sudo apt install -y dfu-util

## Fetch Source Code

Fetch the firmware source and the submodule, do this once to initialize your local clone from GitHub:

    git clone https://github.com/DiSlord/NanoVNA-D.git
    cd NanoVNA-D
    git submodule update --init --recursive

## Update Source Code

To get updates from the GitHub repository, go to your `NanoVNA-D` directory and type:

    git pull

## Build the NanoVNA-H Firmware

Go to your `NanoVNA-D` directory and type:

    export TARGET=F072
    make clean
    make

## Build the NanoVNA-H4 Firmware

Go to your `NanoVNA-D` directory and type:

    export TARGET=F303
    make clean
    make

## Flash Firmware

When the build of your firmware is finished, you can flash it onto your NanoVNA device.
First, let the device enter DFU mode by one of following methods.

* Open the device and jumper `BOOT0` pin to `Vdd` pin when powering the device.
* Select menu Config->DFU (needs recent firmware).
* Press the jog switch on your -H4 when powering the device.

Then, flash the firmware using `dfu-util` via USB.

#### For NanoVNA-H:

Go to your `NanoVNA-D` directory and type:

    dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D build/H.bin

#### For NanoVNA-H4:

Go to your `NanoVNA-D` directory and type:

    dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D build/H4.bin

#### Or simply type directly after building the firmware (for both variants).

Go to your `NanoVNA-D` directory and type:

    make flash

#### Ignore the apparent error message during flashing

The low-level tool `dfu-util` displays a lot of information that is very useful especially for developers, but can confuse the user.
In particular, please ignore the message about corrupt firmware, this is the normal behaviour of the unit before clearing the status.
It is important to note that after clearing the status, there is no longer an error condition present.

```
...
Determining device status...
DFU state(10) = dfuERROR, status(10) = Device's firmware is corrupt. It cannot return to run-time (non-DFU) operations
Clearing status
Determining device status...
DFU state(2) = dfuIDLE, status(0) = No error condition is present
...
```

## Companion Tools

There are several numbers of great companion PC tools from third-party.

* [NanoVNA-App software](https://github.com/OneOfEleven/NanoVNA-H/blob/master/Release/NanoVNA-App.rar) by OneOfEleven
* [NanoVNASharp Windows software](https://drive.google.com/drive/folders/1IZEtx2YdqchaTO8Aa9QbhQ8g_Pr5iNhr) by hugen79
* [NanoVNA WebSerial/WebUSB](https://github.com/cho45/NanoVNA-WebUSB-Client) by cho45
* [Android NanoVNA app](https://play.google.com/store/apps/details?id=net.lowreal.nanovnawebapp) by cho45
* [NanoVNASaver](https://github.com/NanoVNA-Saver/nanovna-saver) by mihtjel and the members of NanoVNA-Saver
* [TAPR VNAR4](https://groups.io/g/nanovna-users/files/NanoVNA%20PC%20Software/TAPR%20VNA) supports NanoVNA by erikkaashoek
* [The NanoVNA toolbox](https://github.com/Ho-Ro/nanovna-tools) by Ho-Ro
* see [python](/python/README.md) directory to use NanoVNA with Python and Jupyter Notebook.

## Documentation

* [NanoVNA User Guide(ja)](https://cho45.github.io/NanoVNA-manual/) by cho45. [(en:google translate)](https://translate.google.com/translate?sl=ja&tl=en&u=https%3A%2F%2Fcho45.github.io%2FNanoVNA-manual%2F)
* [NanoVNA user group](https://groups.io/g/nanovna-users/topics) on groups.io.

## Reference

* [Schematics](/doc/nanovna-sch.pdf)
* [PCB Photo](/doc/nanovna-pcb-photo.jpg)
* [Block Diagram](/doc/nanovna-blockdiagram.png)
* Kit available from https://ttrf.tk/kit/nanovna

## Note

Hardware design material is disclosed to prevent bad quality clone. Please let me know if you would have your own unit.

## Credit
* [@DiSlord](https://github.com/DiSlord/)

## Based on code from:
* [@edy555](https://github.com/edy555)

### Contributors
* [@OneOfEleven](https://github.com/OneOfEleven)
* [@hugen79](https://github.com/hugen79)
* [@cho45](https://github.com/cho45)

