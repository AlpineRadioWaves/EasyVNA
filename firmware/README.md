# EasyVNA firmware

| File | Processor | Device |
|---|---|---|
| `EasyVNA_H_v0.6.3.bin` | STM32F072 | NanoVNA-H (2.8" and many 4" devices) – EasyVNA Classic |
| `EasyVNA_H4_v0.6.3.bin` | STM32F303 | NanoVNA-H4 – EasyVNA Classic |
| `EasyVNA_XP_H_v0.2.0.bin` | STM32F072 | NanoVNA-H – EasyVNA XP (task menu, new look; tested) |
| `EasyVNA_XP_H4_v0.2.0.bin` | STM32F303 | NanoVNA-H4 – EasyVNA XP (same code, not yet tested on a device) |
| `EasyVNA-TNG-FV2-RevC-0.4.9-test.bin` | GD32F103 | NanoVNA-F V2 **Rev.C – test build, UNTESTED**: no USB, at most 101 points; install as `update.bin`, see [tng/](../tng/) |
| `EasyVNA-TNG-FV2-0.4.9.bin` | AT32F403A | NanoVNA-F V2 Rev.D – EasyVNA TNG (0.4.5 tested; 0.4.6 adds the antenna calculator, not yet checked; 0.4.7 RF CHECK; 0.4.8 sign of X / phase fixed, battery per cent; 0.4.9 SWR alarm in steps; calibrate again after updating from 0.4.4 or older); install as `update.bin` on the update drive, see [tng/](../tng/) |

Choose by the processor, not by the label on the case (SETUP -> Info shows the board).
How to flash: see the [manual](../docs/MANUAL.md#2-installing-the-firmware)
([Deutsch](../docs/HANDBUCH.md#2-firmware-installieren)).

After flashing please calibrate again (SETUP -> Calib).
