# Temps Utile — Padbangers Edition 1.4

A modified firmware for the [Temps Utile](https://github.com/mxmxmx/temps_utile-) 6x clock generator (Teensy 3.2).
It adds a big bar/beat counter with a selectable time signature, an outputs overview, an LFO, an envelope and a noise voice on the DAC output (channel 4), and O_C-style full-screen editors.
Everything the original firmware does is still there.

**Download:** [`utile_temps_padbangers1.4.hex`](https://github.com/padbangers/temps-utile-padbangers/releases/latest) (see *Releases*)

**Beat Counter manual:** [English](docs/manual/Padbangers-Beat-Counter-1.0-Manual-EN.pdf) · [Deutsch](docs/manual/Padbangers-Beat-Counter-1.0-Handbuch.pdf). It covers this firmware and the matching [BeatCount applet for O.R.N.8](https://github.com/padbangers/O_C-Phazerville/tree/octopus).

### New in 1.4
- **Noise on channel 4** (DAC mode `NOISE`): white, pink, brown, blue, crackle and metal noise with a built-in AR envelope, so your clock patterns can play hats and snares without an external VCA. See [Noise](#noise-channel-4-dac-mode-noise).
- **Easier channel 4 menu:** `DAC: mode` is now always in the second row, so the cursor stays on it while you turn through the modes. In `LFO`, `ENV` and `NOISE`, the CV page has the same rows as the parameter page.
- **CV1 to CV4 as gate source** for the envelope and the noise.
- Settings saved with 1.0 to 1.3 are kept.

### New in 1.3
- **Beat circles:** the counter screen shows one circle per beat of the bar in a column next to the phrase boxes, as in the BeatCount applet. The current beat is filled and flashes a bit bigger as it starts, beat 1 carries a dot. In 4/4 there is one circle next to each phrase box.
- **Any time signature from 1 to 16 beats per bar** (`beat: beats/bar` in the Conf menu): 3/4, 4/4, 5/4, 7/8, 12/8 … the counter and the beat circles follow it. Up to 8 beats sit in one column, more are split over two.
- **Tempo page** (press UP once): beat circles left of the counter line, phrase boxes right of it.
- Settings saved with 1.0 to 1.2 are kept.

| Time signatures (phrase count) | Tempo page |
|---|---|
| ![Beat counter in 4/4, 7/8, 12/8 and 16/16](docs/images/beatcounter_time_signatures.png) | ![Tempo page](docs/images/tempo_page.png) |

### New in 1.2
- **Fix: TR1 global div after power-up.** With `TR1 global div` set (24/48/96 PPQ), the module ran far too fast after power-up, because the saved divisor was only applied after the next change in the Conf menu. It is now applied as soon as the preset loads.
- Settings saved with 1.0 and 1.1 are kept.

### New in 1.1
- **Clock stop resets the counter:** when the clock stops, the beat counter goes back to 1:1:1, and the next clock is the downbeat. The timeout is four times the last pulse interval, at least 2 s.
- **Count mode** `beat: count` in the Conf menu: `endless`, or `phrase` (bars 1–32, then 1 again).
- `beat: clocks/beat` now defaults to 24 PPQN.
- Settings saved with 1.0 are kept.

| Beat counter | Outputs |
|---|---|
| ![Beat counter, animated](docs/images/beatcounter.gif) | ![Outputs](docs/images/outputs.png) |
| **Envelope editor** | **LFO editor** |
| ![Envelope editor](docs/images/envelope_editor.png) | ![LFO editor](docs/images/lfo_editor.png) |
| **Noise editor** | |
| ![Noise editor](docs/images/noise_editor.png) | |

*These screenshots are pixel-accurate emulations: they are rendered with the firmware's own graphics code on a desktop (see [`tools/screensaver_preview`](tools/screensaver_preview)).*

## What's new

### Beat counter (screensaver page 1)
- Large `bars:beats:quarters` display that fills the screen, with the beat circles and phrase boxes down the left edge. The digits are monospaced in fixed fields, so the counter never jumps in width. The `1` has a flag and a foot, so it is as wide as every other digit.
- It follows **channel 1's clock source** (TR1, TR2 or the internal clock) and **channel 1's reset** (`reset/mute` = RST1 or RST2). A reset that arrives up to 5 ms after the clock still counts as the downbeat.
- The left button (sync) also resets the counter.
- **Time signature:** set the beats per bar from 1 to 16 in the global **Conf** menu (long-press the right encoder, turn the left encoder to the *Conf* page). There is no denominator: 7/8 is 7 beats per bar, and how long a beat is follows from `beat: clocks/beat`.
  - `beat: beats/bar` sets the beats per bar (1–16, default 4).
  - `beat: clocks/beat` sets the clock pulses per beat (1–96 PPQN, default 24).
  - `beat: count` counts bars `endless` or by `phrase` (1–32, then 1 again).
- **Clock stop:** if no clock arrives for four times the last pulse interval (at least 2 s), the counter goes back to 1:1:1 and the next clock is the downbeat. The internal clock always runs, so it never stops.
- The quarters field subdivides each beat into four. With fewer than 4 PPQN, it is interpolated from the measured beat length.
- **Phrase boxes for phrase mixing:** four boxes down the left edge, one per 8 bars, 32 bars in all. Finished phrases are filled, the current one blinks, the ones still to come are empty. So you can see at a glance where you are in a 32-bar phrase and when the next one starts, which is when to bring in or drop the next track. While the counter waits for the first clock after a reset, all four boxes are empty.
- **Beat circles:** one circle per beat of the bar, in a column right of the phrase boxes. The current beat is filled and flashes a bit bigger for about 100 ms as it starts; beat 1 carries a dot when it isn't current. Up to 8 beats sit in one column (in 4/4 one next to each phrase box), more are split over two columns; the circles get smaller the more beats a bar has. They are all empty while the counter waits for the first clock.
- In `phrase` mode the bar needs only two digits, so the counter is a bit bigger.
- In `endless` mode, the counter goes up to bar 9984 and then starts again at 1. 9984 is a multiple of 32, so the phrase boxes stay in step.

### Outputs overview (screensaver page 2)
Turn the **left encoder** while the screensaver is showing to switch between the counter and the outputs page. This does not wake the screen.

The outputs page has one cell per channel, and each cell shows what that channel is doing:

| Channel mode | Cell shows |
|---|---|
| clock / div / burst | a flashing gate circle |
| euclidean | a ring of steps with the playhead |
| trigger sequencer | a step grid with the current step |
| LFSR | the shift-register bits |
| random | a rolling die |
| logic | the operator |
| DAC: LFO, random, binary, Turing, logistic | a bipolar or unipolar level bar |
| DAC: sequencer | a pitch lane |
| DAC: envelope, noise | the envelope curve, with a dot that follows the output |

### Tempo page
- Press **UP** once to open the tempo page (the clock overview). Below the channel activity squares it shows the beat counter as a text line, the **beat circles** left of it and the **phrase boxes** right of it.
- Press **UP** a second time to jump straight into the screensaver.

### LFO (channel 4, DAC mode `LFO`)
- Shapes:
  - sine
  - triangle
  - ramp
  - saw
  - square
  - S&H
  - smooth random
- **Free running:** 0.01 Hz to 50 Hz.
- **Clocked:** phase-locked to the channel clock, with mult/div and reset.
- Settings:
  - phase
  - level
  - unipolar or bipolar
  - offset
- CV-modulatable:
  - rate (or mult/div)
  - shape
  - phase
  - level
  - offset

### Envelope (channel 4, DAC mode `ENV`)
- **AD, AR and ADSR**, with exponential (analog-style) curves. Times run from 1 ms to 10 s.
- **Gate source:**
  - TR1 or TR2
  - the outputs of channels 1, 2, 3, 5 or 6, so a channel's pattern can drive the envelope
  - CV1 to CV4: opens above about 1.2 V, closes below about 0.6 V. The CV inputs are smoothed, so they react slightly later than TR1 and TR2 and can miss triggers shorter than about 1 ms.
- CV-modulatable:
  - attack
  - decay
  - sustain
  - release
  - level
  - offset

### Noise (channel 4, DAC mode `NOISE`)
Noise through a built-in **AR envelope**.

| `noise type` | Sound |
|---|---|
| `white` | bright, neutral |
| `pink` | warmer, balanced |
| `brown` | dark rumble |
| `blue` | thin, sharp |
| `crackle` | sparse random clicks |
| `metal` | short looping digital noise with a pitched, metallic tone |

- **Gate source:** TR1, TR2, the outputs of channels 1, 2, 3, 5 or 6, or CV1 to CV4, as for the envelope. Set it to `on` for continuous noise.
- **Short triggers** always get the full attack, so every hit is equally loud whatever the pulse width. A long gate holds the noise at full level.
- **Attack, release and gate are shared** with the `ENV` mode: change them in one mode and they change in the other. If you leave the gate `on` and switch to `ENV`, the envelope sees a gate that never closes, so pick another gate there.
- CV-modulatable:
  - attack
  - release
  - level
  - offset
- If a CV controls the DAC mode, `NOISE` is now the highest mode, after `ENV`. A 1.3 patch that relied on `ENV` being the last one can now reach noise.
- The output runs at 16.7 kHz, so the sound reaches up to about 8 kHz: more lo-fi than hi-fi.

### Full-screen editors (O_C style)
In the channel 4 menu, choose `edit envelope -->`, `edit LFO -->` or `edit noise env -->` and press the right encoder to open the editor.
1. Turn the right encoder to move the cursor.
2. Push it to start editing. The footer turns inverted.
3. Turn it to change the value.
4. Push again to go back to moving the cursor.

Any other button closes the editor.

The editor shows the live curve, with a dot that follows the output.

## Notes
- **Clock resolution:** if your clock runs at 96 PPQN, use **either** `beat: clocks/beat = 96` **or** `TR1 global div = 96PPQ` with `clocks/beat = 1`. Don't set both.
- **Reset:** the counter only resets if channel 1's `reset/mute` is set to RST1 or RST2. The default is `-`.
- **Presets:** the preset format has changed, so presets from the original firmware are not loaded. They start from the defaults. Your **calibration is kept**.
- Save a preset to keep the Conf settings.
- Only hardware revision `t_u_REV` (Teensy 3.2) is built.

## Flashing
1. Install the [Teensy Loader](https://www.pjrc.com/teensy/loader.html).
2. Open `utile_temps_padbangers1.4.hex` in the Teensy Loader.
3. Connect the Teensy by USB and press its program button.
4. The splash screen should now show **padbangers 1.4**.

⚠️ Do not power the module from USB and the Eurorack bus at the same time, unless the Teensy's VUSB/VIN trace is cut.

## Building
```sh
cd soft/t_u_REV
pio run            # output: .pio/build/teensy32/firmware.hex
```

## Credits
This is a fork of the **Temps Utile** firmware by **Max Stadler ([mxmxmx](https://github.com/mxmxmx))** and **Patrick Dowling**. The original firmware is at [github.com/mxmxmx/temps_utile-](https://github.com/mxmxmx/temps_utile-). It shares a lot of its framework with [Ornament & Crime](https://github.com/mxmxmx/O_C).

All credit for the module, the hardware and the original firmware goes to them. The Padbangers changes were made by [padbangers](https://github.com/padbangers).

- **Firmware:** MIT license (see the source file headers).
- **Hardware:** CC BY-NC-SA 4.0 (see [LICENSE.md](LICENSE.md)).

---

# Original README

temps_utile-
============

# 6 x clock generator.

![](https://c1.staticflickr.com/1/628/20400765240_149a3ea220_b.jpg)

... a fairly simple breakout board for teensy 3.1/3.2, focused on **clock sequencing** 

(the name may suggest as much ... it was stolen from M. **[Louis Lapicque](https://en.wikipedia.org/wiki/Louis_Lapicque)** (see: idem, 1907: Sur l'excitation par décharge de condensateurs; détermination directe de la durée et de la quantité utiles. _Comptes Rendus Soc. Biol._ (Paris) 62, 701-704).


### hardware basics, in brief:

- **teensy 3.1/3.2** @ 120MHz, w/ 128x64 OLED
- trigger-to-output **latency** < 100us.
- **2 clock inputs** (> 100k input impedance; threshold ~ 2.5V)
- **4 CV inputs** (100k input impedance, -/+ 5V, assignable to (almost) any parameter)
- **6 clock outputs** (5 digital, **1 DAC** (12 bit): 10V (GPIO), -/+ 5V (DAC))
- two encoders w/ switches; 2 tactile buttons.
- 14HP, ~ 25 mm Depth

### firmware: 

- **7 modes, selectable per channel:** 

  - trigger sequencer/sequence editor
  - clock division/multiplication
  - LFSR
  - random w/ threshold
  - euclidian
  - logic (AND, OR, XOR, NAND, NOR, XNOR)
  - burst
  - DAC (channel #4 only): random, binary, lfsr ("Turing"), logistic, sequencer/arpeggiator


### build guide: [see here](https://github.com/mxmxmx/temps_utile-/wiki/build-it)

