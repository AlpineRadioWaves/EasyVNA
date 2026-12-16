**EasyVNA TNG 0.2.8 for the NanoVNA-F V2 (Rev.D, AT32F403A)**

> Version 0.2.8 was tested on a real NanoVNA-F V2 Rev.D (the Web App screen mirror is still being worked on). The bootloader is never changed; SYSJOINT's stock `update.bin` always gets you back.

**Install:** in the Web Flasher (https://alpineradiowaves.github.io/EasyVNA/#flasher, choose "NanoVNA-F V2"), or rename the .bin to `update.bin`, hold the middle key while switching on, copy it to the drive that appears, eject, power-cycle.

**New in 0.2.x**
- CABLE (TOOLS → CABLE): cable length from the phase slope (velocity factor presets RG58 … Ecoflex, air), loss one way at 8 frequencies and per 100 m, impedance Z0 from open and short, and fault distance (echoes over 15 / 50 / 150 m)
- ASSIST (TOOLS → ASSIST): SWR check for everyone – how to connect, tap the band, and a plain verdict with how much to trim (in % and cm per dipole side) and the SWR at the start, middle and end of the band; EXIT (bottom of the side bar, on every screen after the first) goes straight back to the main menu
- Menus: TOOLS now has CALIB, ASSIST, CABLE and points per sweep; the CABLE page is gone and SETUP moved up one place in the side bar; TOUCH and ROTATE moved to SETUP → SCREEN (with the theme)
- MULTI: all bands on one screen, HF (160–10 m with the 11 m CB band) or VHF/UHF (6 m–13 cm of the IARU region) – lowest SWR, a short bar and the frequency of the minimum per band; tap a band to open it in HAM, BACK returns to MULTI
- HAM: 33 cm in IARU region 2
- Screen mirror more robust: the Web App fetches the screen in bands of 100 rows, checks every row and asks again for a damaged band (new USB command `ecapb`); the device waits up to 2 s for the PC instead of 0.5 s
- MULTI: a short note "TAP ON A BAND FOR DETAILS" when it opens
- The full firmware version (e.g. V 0.2.8) in the bottom bar and on the boot screen
- Web App: screen mirror and remote control work with EasyVNA TNG (choose "EasyVNA TNG" under Device, or Auto); new USB commands `easy`, `ecap`, `etap`, `ekey`, `lcdtest`; `capture` now big endian like other NanoVNAs
- Larger readouts: Z, |Z|, RL, L/C and phase in SINGLE, FREE and HAM are shown in a bigger font
- SWR display in HAM and SINGLE: tap the value to change digits → needle → wide bar
- Calmer readings: HAM averages every point over several sweeps, SINGLE over many readings; the numbers only change on a real change
- HAM: BANDS button opens a band picker (since 0.1.4); the needle meter moves only the needle

**Everything else**
- LCARS-style interface, 480 × 800 portrait, touch and three keys
- Boot screen with seal and your callsign or CB skip; first start asks for the IARU region and callsign (both with LATER)
- SINGLE, MULTI, HAM (15–17 bands per IARU region), FREE (SWR, Smith, R/X, marker)
- Calibration wizard (open, short, load) for three ranges at once
- Favourite tile (hold 2 s), three themes, 180° rotation
- Setup: CALL, IARU, THEME, BOOT
- USB serial port with NanoVNA commands

**Not yet:** port 2 (S21), brightness, clock.
