**EasyVNA TNG 0.4.9 for the NanoVNA-F V2 (Rev.D, AT32F403A)**

> Version 0.4.5 was tested on a real NanoVNA-F V2 Rev.D, with S21, the calibration reminder, the SWR alarm tone and the start-up fanfare (the Web App screen mirror is still being worked on). **Please calibrate again after updating from 0.4.4 or older.** New in 0.4.6: the antenna calculator, not yet checked on a real unit. 0.4.7 (RF CHECK, start fanfare) was checked on Rev.D. 0.4.8: the sign fix was checked on Rev.D (cable length), the battery display not yet. 0.4.9: the SWR alarm in steps, checked on Rev.D. The Rev.C test build (`EasyVNA-TNG-FV2-RevC-0.4.9-test.bin`) is still UNTESTED: no USB, at most 101 points. The bootloader is never changed; SYSJOINT's stock `update.bin` always gets you back.

**Install:** in the Web Flasher (https://alpineradiowaves.github.io/EasyVNA/#flasher, choose "NanoVNA-F V2"), or rename the .bin to `update.bin`, hold the middle key while switching on, copy it to the drive that appears, eject, power-cycle.

**New in 0.4.9**
- **SWR alarm in steps**: slow beeps from SWR 1.5 (every 1.5 s), faster from 2.0 (every 0.8 s) and 2.5 (every 0.4 s), a steady tone from 3.0; always 2.9 kHz. SETUP → SOUND → SWR ALARM FROM sets the first step: 1.5 / 2.0 / 2.5 / 3.0 (default 1.5; 4.0 is gone)

**New in 0.4.8**
- **Fix: sign of X and of the phase.** The receiver's LO sits 150 kHz above the signal, so the IF carries the signal's phase with the sign turned and every raw reading was the complex conjugate. Calibration with OPEN/SHORT/LOAD cannot see that, so SWR, |Z|, R, return loss and S21 in dB were right, but X had the wrong sign (inductor and capacitor swapped), the Smith chart turned the wrong way, the S21 phase was mirrored and CABLE → LENGTH showed a **negative** length. The finished results are now conjugated back – existing calibrations stay valid, no need to calibrate again. Rev.D and Rev.C. The simulator now behaves like the hardware.
- **Battery** in the footer of the main menu and SETUP: symbol with a bar, per cent (from a typical Li-ion discharge curve) and voltage with two decimals; blue above 50 %, yellow from 20 %, red below; on USB "USB" with a striped symbol instead of per cent

**New in 0.4.7**
- **RF CHECK** (SETUP → INFO): receiver test with a 50 Ω load on port 1 at 3.6 / 14.2 / 50 / 145 MHz – raw reference and port level at the ADC, scatter of 16 readings, and the IF offset from the ADC clock (a Rev.D unit shows about −7 Hz at all frequencies, noise 0.000–0.001)
- Start fanfare: the last note is one clean 2.9 kHz tone (the warble sounded harsh on the buzzer)
- Rev.C test build: each reflection point is read reference half – port – reference half, so a drifting IF cancels (a Rev.C unit showed jumpy readings in HAM). Still UNTESTED.

**New in 0.4.6**
- **Antenna calculator** (EXTRA → ANTENNA): start lengths for DIPOLE, INV-V (apex 90° or 120°, how far the ends hang below the top), VERT (λ/4 with 2–4 radials, 45° or flat) and EFHW (49:1, counterpoise, the other bands the wire works on); band by tap or ◀ ▶, or a typed frequency; bare or insulated wire. **TUNE** measures −20 % … +20 % around the target, finds the real resonance and says how much to cut from or add to each leg (radiator, wire), in cm and per cent, with the SWR curve

**New in 0.4.5**
- **More accurate calibration**: the calibration now reads every point exactly like a measurement does (3 readings of the same length, averaged). Before, it used longer readings; since reference and port are read one after the other, a few hertz between the IF and the ADC clock turned the phase differently in calibration and measurement and left a small error (on Rev.C a 50 Ω load read about SWR 1.2). Same for the S21 THRU/ISOLATION normalisation. Calibrate again after updating.

**New in 0.4.x**
- **SETUP → SOUND**: a page of its own in the SETUP side bar with START SOUND, SWR ALARM FROM and the alarm on/off for SINGLE, HAM and ASSIST; the SETUP side buttons are square
- **Louder tones**: the start fanfare, the SWR alarm and the assistant sounds now sit around 2.9 kHz, where the buzzer is loudest; alarm beeps are longer (200 ms)
- **Start sound**: a short fanfare of EasyVNA's own at switch-on (three rising notes, a step back, a long clean last note at 2.9 kHz, about 1.2 s); SETUP → SOUND → START SOUND on/off
- **SWR alarm tone** in SINGLE, HAM and ASSIST: a short beep about once a second while the SWR is above the limit, higher the worse it is (HAM: the best SWR in the band); ALARM ON / OFF at the bottom left, per mode and remembered; first step in SETUP → SOUND → SWR ALARM FROM (since 0.4.9: steps, see above); ASSIST plays one sound with the result (good / partly / bad)

**New in 0.3.x**
- **Calibration reminder**: "TIME TO CALIBRATE" after the boot screen from the 10th start since the last calibration, and at every start when the unit is not calibrated at all, and in the main menu when the processor's temperature has changed by 10 °C or more since calibrating (once per power-on); CALIBRATE NOW or LATER. SETUP → INFO shows the calibration age (starts, temperature change)
- The calibration page shows THRU as "IN S21"
- Rev.C test build (untested, no USB) built from the same source: `make revc`

**New in 0.2.x**
- **S21** (EXTRA → S21): transmission from port 1 to port 2 in dB over 7 ranges, THRU normalisation (stored) and optional ISOLATION, marker with S21 and phase, peak and −3 dB bandwidth – for filters, attenuators, amplifiers and cables. Over USB, `data 1` and `scan … 4` now give real S21 values (e.g. for NanoVNA-Saver); `s21test` and `s21gain` for setting up
- **CABLE** (TOOLS → CABLE): length from the phase slope (velocity factor presets RG58 … Ecoflex, air), loss one way at 8 frequencies and per 100 m, impedance Z0 from open and short, fault distance (echoes over 15 / 50 / 150 m)
- **ASSIST** (TOOLS → ASSIST): SWR check for everyone – how to connect, tap the band, then a plain verdict (very good / good / partly good / too long / too short / not matched) with how much to trim (in % and cm per dipole side) and the SWR at the start, middle and end of the band; EXIT at the bottom of the side bar
- **MULTI**: all bands on one screen, HF (160–10 m with the 11 m CB band) or VHF/UHF (6 m–13 cm of the IARU region) – lowest SWR, a short bar and the frequency of the minimum; a short note "TAP ON A BAND FOR DETAILS" when it opens; tap a band to open it in HAM, BACK returns to MULTI
- **SWR display** in HAM and SINGLE: tap the value for digits → needle → wide bar; calmer readings (averaged, numbers change only on a real change); only the needle moves
- **Larger readouts**: Z, |Z|, RL, L/C and phase in SINGLE, FREE and HAM in a bigger font
- **HAM**: BANDS button opens a band picker; 33 cm in IARU region 2
- **Menus**: SWR · TOOLS (CALIB, ASSIST, CABLE, points per sweep) · EXTRA (S21, USB) · SETUP (CALL, IARU, SCREEN with theme, rotate 180° and touch calibration, BOOT, INFO)
- The full firmware version (e.g. V 0.3.1) in the bottom bar and on the boot screen
- USB for the Web App: `easy`, `ecap`, `ecapb`, `etap`, `ekey`, `lcdtest`; `capture` now big endian like other NanoVNAs (the screen mirror itself is still being worked on)

**Everything else**
- LCARS-style interface, 480 × 800 portrait, touch and three keys
- Boot screen with seal and your callsign or CB skip; first start asks for the IARU region and callsign (both with LATER)
- SINGLE, MULTI, HAM (15–17 bands per IARU region), FREE (SWR, Smith, R/X, marker)
- Calibration wizard (open, short, load) for three ranges at once
- Favourite tile (hold 2 s), three themes, 180° rotation
- USB serial port with NanoVNA commands

**Not for:** NanoVNA-F V3, the first NanoVNA-F. NanoVNA-F V2 Rev.C only with the separate, untested test build.

**Not yet:** brightness, clock.
