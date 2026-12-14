# EasyVNA

Alternative firmware for the NanoVNA antenna analyzer, with a user interface
modelled on the RigExpert Stick Pro: portrait display, big readable values,
and the measuring modes Single, Multi, HAM and Free (more to follow).

EasyVNA is based on [NanoVNA-D](https://github.com/DiSlord/NanoVNA-D) by
Dmitry (DiSlord), which in turn is based on the original NanoVNA firmware by
TAKAHASHI Tomohiro (edy555). It is licensed under the GNU GPL v3.

Supported hardware: NanoVNA-H (STM32F072, 2.8") and NanoVNA-H4 (STM32F303, 4").

Choose the firmware by the processor, not by the label on the case: some
4" devices sold as "H4" use the NanoVNA-H board (STM32F072, 320x240 display).
The "Board:" line in Classic -> CONFIG -> VERSION shows it.
`EasyVNA_H.bin` is for STM32F072, `EasyVNA_H4.bin` for STM32F303.

## Status

Version 0.2: main menu, SHEET (Single, Multi, HAM, Free) and
TOOLS (Bound, TDR, R&X, RLoss). CABLE (StubT, cLen, cImp, cLoss) follows.
Not yet tested on real hardware.

## Controls

The Stick Pro has six keys, the NanoVNA a jog switch and a touch screen:

| Stick Pro | NanoVNA |
|---|---|
| < / > | jog left / right (hold to repeat) |
| OK (start/stop, confirm) | jog push |
| Double OK (measure in a loop) | jog double push |
| Back / main menu | jog long push, or the BACK button top left |
| - / + | touch left / right third of the screen |
| OK | touch center of the screen |

Main menu: touch a tile to start it, touch the top or bottom tab to change the
page (SHEET, TOOLS, CABLE, SETUP). Touch the frequency at the top of Single or
Free mode to enter it digit by digit; touch the band name in HAM mode to change
the band.

SETUP page:
* **Calib** opens the classic calibration menu (50 kHz - 450 MHz).
* **Rotate** turns the portrait display by 180 degrees (saved).
* **Classic** switches to the classic NanoVNA-D user interface;
  the menu entry **EASY UI** brings you back.
* **Info** shows the version.

TOOLS:
* **Bound** shows the range where SWR stays below a limit (- / + : 1.5, 2.0,
  2.5, 3.0) with a red/green bar, lower and upper edge and bandwidth.
* **TDR** shows reflection over distance; - / + range 5 ... 500 m,
  < / > velocity factor.
* **R&X** and **RLoss** are charts with the same controls as Free mode.

Multi mode rates every HAM band from 1 to 5 stars
(5: SWR <= 1.1, 4: <= 1.15, 3: <= 1.3, 2: <= 1.7, 1: <= 3.0).
HAM bands follow IARU Region 1.

On the NanoVNA-H some classic features are left out to make room
(measure module, UART console, TIFF screenshots, remote desktop, grid values,
SD card file browser; saving to SD card still works).
USB control (NanoVNA-Saver etc.), SD card and calibration are kept.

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

