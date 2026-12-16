**EasyVNA TNG 0.1.4 – tested on a real unit for the NanoVNA-F V2 (Rev.D, AT32F403A)**

> Early version: the first tests on a real NanoVNA-F V2 Rev.D went well. Keep SYSJOINT's stock `update.bin` at hand – it always gets you back. The bootloader is never changed.

**Install:** in the Web Flasher (https://alpineradiowaves.github.io/EasyVNA/#flasher, choose "NanoVNA-F V2"), or rename the .bin to `update.bin`, hold the middle key while switching on, copy it to the drive that appears, eject, power-cycle.

**What's in it**
- LCARS-style interface, 480 × 800 portrait, touch and three keys
- Boot screen with seal and your callsign or CB skip
- First start: IARU region (band edges), then callsign / CB skip – both with LATER
- SINGLE, MULTI (5 points), HAM (15–16 bands per IARU region), FREE (SWR, Smith, R/X, marker)
- Tap the SWR value in HAM or SINGLE for an analog needle meter (and back); only the needle moves
- HAM: BANDS button opens a band picker
- Calibration wizard (open, short, load) for three ranges at once
- Favourite tile (hold 2 s), three themes, 180° rotation
- Setup: CALL, IARU, THEME, BOOT
- USB serial port with NanoVNA commands (untested)

**Not yet:** port 2 (S21), cable tools, brightness, clock.
