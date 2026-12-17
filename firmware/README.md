# EasyVNA firmware

| File | Processor | Device |
|---|---|---|
| `EasyVNA_H_v0.6.3.bin` | STM32F072 | NanoVNA-H (2.8" and many 4" devices) |
| `EasyVNA_H4_v0.6.3.bin` | STM32F303 | NanoVNA-H4 |
| `EasyVNA-TNG-FV2-RevC-0.4.4-test.bin` | GD32F103 | NanoVNA-F V2 **Rev.C – test build, UNTESTED**: no USB, at most 101 points; install as `update.bin`, see [tng/](../tng/) |
| `EasyVNA-TNG-FV2-0.4.4.bin` | AT32F403A | NanoVNA-F V2 Rev.D – EasyVNA TNG (0.3.1 tested; 0.4.x adds the SWR alarm tone and a start-up fanfare, not yet checked); install as `update.bin` on the update drive, see [tng/](../tng/) |

Choose by the processor, not by the label on the case (SETUP -> Info shows the board).
How to flash: see the [manual](../docs/MANUAL.md#2-installing-the-firmware)
([Deutsch](../docs/HANDBUCH.md#2-firmware-installieren)).

After flashing please calibrate again (SETUP -> Calib).
