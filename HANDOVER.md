# Pico MIDI synth: project handover

Written 25 December 2026, last updated 27 December 2026.

## Current status

- All the kit has been bought.
- **Stage 1 (upload test) is done.** Our own blink sketch runs on the real Pico, uploaded by drag and drop from a Windows PC.
- **Stage 2 (keyboard test) is done.** On the real hardware, the LPK25 is found, the LED follows the keys, and the arpeggiator's notes come through.
- **Stage 3 (first sound) is done.** Keys play through the Anker speaker, and the tone and volume knobs work. The volume knob is plugged straight into the breadboard, because jumper wires kept popping off its pins.
- **Stage 4 is now a pulse width button instead of a knob.** It works on the real hardware with 1/2, 1/4, 1/8 and 1/16. The newer 1/24 and 1/32 settings are untested. The owner likes changing the sound while a note is playing. Glide and vibrato have not been started.
- **An automatic pulse width sweep is written and compiles, but is untested on hardware.** A click-on, click-off toggle switch on GP13 turns it on, and the push button still steps through the six fixed sounds. The toggle switch has not been wired up yet.
- The tone knob kept disconnecting, so the owner is replacing it with a fixed 2.2 k resistor.
- Development happens in Claude Code in the cloud, to keep build tools off the owner's main computer. The owner flashes the Pico from a separate Windows PC and types the addresses in by hand, so give short, full download addresses.

**Next steps**

1. Wire the toggle switch between i17 (GP13) and i18 (ground), then test `uf2/05_pulse_sweep.uf2`, including the 1/24 and 1/32 settings.
2. Decide with the owner whether to add glide, vibrato or sustain. Knobs should plug straight into the breadboard, with pins two rows apart, because jumper wires pop off them.

## Goal

A simple standalone synthesizer for a parent and son to build together.

- Played from an Akai LPK25 USB MIDI keyboard
- Sound comes out of an Anker speaker through its 3.5 mm aux input
- **No computer in use.** A computer is only for uploading code
- **No soldering.** Everything is on a breadboard with jumper wires and screw terminals
- Simple first, with room to add samples and effects later

Signal path: `LPK25 -> USB-A socket -> Pico -> tone filter -> DC block -> volume -> 3.5 mm -> Anker`

## Hardware

**Already owned**

- Raspberry Pi Pico H (original RP2040, 2 MB flash, headers fitted)
- Akai LPK25 and its USB cable
- Anker speaker with aux input
- LEDs, resistors, some jumper wires, a half-size breadboard, a piezo buzzer
- Focusrite Scarlett interface (not needed, but useful for recording)

**Bought for this project**

- OFNMY 1628-piece kit: resistors, capacitors, LEDs, transistors, 2 full-size and 2 half-size breadboards, 40 each of male-male, male-female and female-female wires
- BOJACK B10K potentiometers with knobs (10; 5 needed)
- VooGenzek USB-A female to 5-way screw terminal, marked `S + D- D+ -`
- RUNCCI-YUN 3.5 mm screw terminal adapters, marked `L R` and ground (use one female)

**Confirm these are to hand**

- Tactile push button (for sample modes)
- 3.5 mm male-to-male aux lead
- 5 V USB charger

A micro-USB cable that carries data has been found and works. The first one tried did not, and was probably power-only. A USB-A adapter for the Mac is due on 28 December 2026.

## Pin map

| Pico pin | Physical pin | Use |
|---|---|---|
| GP2 | 4 | USB host D+ (through 22 ohm) |
| GP3 | 5 | USB host D- (through 22 ohm) |
| GP13 | 17 | Sweep toggle switch to GND, internal pull-up |
| GP14 | 19 | Pulse width button to GND, internal pull-up (the sample mode button will need to share it or move) |
| GP15 | 20 | Audio out (PWM) |
| GP16 | 21 | Note/mode LED through 220-300 ohm |
| GP26 / ADC0 | 31 | Vibrato knob |
| GP27 / ADC1 | 32 | Glide knob |
| GP28 / ADC2 | 34 | Pulse width knob |
| 3V3 OUT | 36 | Knob supply (+ rail) |
| GND | 38 | Ground rails |
| VBUS | 40 | 5 V to the USB-A socket |

The USB host library uses consecutive pins, with D- = D+ + 1. Keep GP2/GP3 in that order.

## Wiring

**USB-A socket**

| Terminal | Goes to |
|---|---|
| `+` | VBUS, pin 40 |
| `D-` | 22 ohm, then GP3 |
| `D+` | 22 ohm, then GP2 |
| `-` | GND |
| `S` | Leave empty, or GND |

**Control knobs (3):** outer pins to 3V3 and GND, middle pin to the ADC pin. If a knob works backwards, swap its outer pins. Male-female wires push onto the pot pins.

**Audio path**

1. GP15 -> 1 k resistor
2. 1 k -> tone pot, wired as a variable resistor (one outer pin in; middle pin joined to the other outer pin as the output)
3. Tone pot output -> filter capacitor -> GND
4. Tone pot output -> 10 uF electrolytic, + leg towards the Pico (the stripe marks the - leg)
5. 10 uF -> volume pot outer pin; other outer pin to GND
6. Volume pot middle pin -> both `L` and `R` on the 3.5 mm socket
7. 3.5 mm ground terminal -> GND

**Filter capacitor: aim for about 22 nF.** The kit has no 22 nF (223) capacitors, so start with two 10 nF (103) side by side, which gives 20 nF. Earlier drawings said 100 nF, but that would sound muffled even with the knob fully open. Calculated cutoff range, including the load of the 10 k volume pot:

| Capacitor | Brightest | Darkest |
|---|---|---|
| 100 nF (104) | about 1.8 kHz | about 300 Hz |
| 47 nF (473) | about 3.7 kHz | about 650 Hz |
| **22 nF (223)** | about 8 kHz | about 1.4 kHz |

The owner has 103, 473, 104 and 222, but not 223. 222 (2.2 nF) is too small for the tone knob to do much. Choose by ear.

**Watch out for**

- Never put 5 V on 3V3 or any GPIO pin
- Never swap `+` and `-` on the USB socket; it could damage the keyboard
- Full-size breadboards appear to have a gap in the power rails near row 30. Bridge every rail in use
- Link the left and right ground rails
- Unplug the power before changing wiring
- Start with the volume low: the output is loud for an aux input

**Layout:** one full-size breadboard, Pico at one end with its USB port facing off the edge. Audio parts down one side, LED and control knobs down the other. Knobs could go in a box using their nuts and washers.

**The board as built**

The owner's breadboard has its letters reversed. With row 1 and the Pico's USB port at the top, column j is on the left and column a is on the right. The Pico is in columns h (left) and c (right), rows 1 to 20. The rails do have a gap near row 30. The printed row numbers count in opposite directions on the two sides, so every row here uses the right-hand numbers, which start at 1 by the Pico.

Stage 2, built and working:

- a3 to the right-hand - rail (ground)
- 220 ohm from a20 to a24; LED long leg d24, short leg d25; a25 to the - rail
- j4 to j30, then 22 ohm from h30 to c30, then a30 to `D+`
- j5 to j28, then 22 ohm from h28 to c28, then a28 to `D-`
- a1 to `+`; `-` to the - rail; `S` empty

Stage 3, built and working:

- Bridge the right-hand - rail across the gap; a39 to the rail below the gap; e39 to f41
- j20 to j34, then 1 k from h34 to c34
- Tone: 2.2 k resistor from a34 to a37, replacing the tone knob
- Two 10 nF (103) capacitors: c37 to c39, and d37 to d39
- 10 uF from e37 (+) to f37 (stripe)
- Volume knob, plugged into the left side: outer pins in rows 37 (signal) and 41 (ground), middle pin in row 39
- 3.5 mm socket: `L` to g39, `R` to f39, ground to b39

Knob pins are named as seen from the front, with the pins pointing down. If a knob works backwards, swap its outer connections.

Stage 4, built and working:

- Button across the middle gap, legs in rows 46 and 48, columns f and e
- i19 (GP14) to j46; a48 to the right-hand - rail

## Software plan

Arduino C++ on the `arduino-pico` core (Earle Philhower). MicroPython was ruled out because of the USB host requirement.

The Pico's own USB port stays free for power and uploads. The keyboard uses a second USB port made in software with **Pico-PIO-USB**.

**Libraries and versions**

Pinned in `firmware/02_keyboard_test/sketch.yaml`:

- `arduino-pico` 6.5.0
- Adafruit TinyUSB 3.8.0, which comes bundled with `arduino-pico`
- Pico PIO USB 0.7.3

TinyUSB now has its own MIDI host driver, enabled by default in this version. `usb_midi_host`, `EZ_USB_MIDI_HOST` and the Arduino MIDI Library are therefore not needed for stage 2. The `usb_midi_host` README itself recommends the TinyUSB driver.

That README also reports problems with Pico PIO USB 0.7.2 and recommends 0.7.1. Version 0.7.3 has later fixes to the USB host code, so we chose it. If the keyboard misbehaves, try 0.7.1.

**Board settings** (also in `sketch.yaml`)

- CPU speed: 120 MHz (240 MHz should also work)
- USB stack: "Adafruit TinyUSB"
- Optimisation: `-O3`. The `usb_midi_host` example refuses to build with the default `-Os`

**Building**

`arduino-cli` 1.6.1 was used. From the repo root:

```
arduino-cli compile --output-dir <folder> firmware/02_keyboard_test
```

In the cloud, `arduino-cli` comes from its GitHub releases page, and the environment must allow `downloads.arduino.cc`. It ignores the usual proxy setting, so run `export ARDUINO_NETWORK_PROXY="$HTTPS_PROXY"` first.

Compiler warnings from lwIP networking code can be ignored, as we don't use it.

**Uploading**

1. Download the `.uf2` file from the `uf2/` folder on GitHub.
2. Hold BOOTSEL while plugging the Pico into a computer. A drive called `RPI-RP2` appears.
3. Drag the `.uf2` file onto it. The drive disappears and the program starts.

The cloud can't reach the Pico, so status needs to be visible on the LEDs.

**Design notes**

- Keep USB host work and audio from blocking each other. Stage 2 runs the USB host on core 1 and everything else on core 0, with a queue passing MIDI messages between them
- Treat note-on with velocity 0 as note-off
- Smooth the knob readings and ignore tiny changes, or the pitch will jitter

## Build order

Get each stage working before starting the next.

1. **Upload test (done).** Blink the Pico's onboard LED.
2. **Keyboard test (done).** Wire only the USB socket and one LED. The LED on GP16 lights while a key is held; notes print to the serial monitor. The onboard LED shows the connection: heartbeat means no keyboard found, fast blinking means a USB device was found but isn't usable as MIDI, and steady on means the keyboard is ready.
3. **First sound (done).** Add the audio path. Keys play a square wave at the right pitch, newest note wins.
4. **Sound controls.** A button steps the pulse width through 1/2, 1/4, 1/8, 1/16, 1/24 and 1/32. Glide and vibrato knobs are optional.
5. **LPK25 features.** Octave buttons and arpeggiator work. Sustain is still to do: the code ignores it so far.
6. **Sample modes.** Add the mode button and built-in samples.
7. **Extras.** See below.

**If the keyboard stops working:** check D+/D- order, 5 V at the socket, CPU speed and USB stack first. The fallback is a micro-USB OTG adapter on the Pico's own port, with 5 V fed into VBUS from elsewhere. Never connect that supply and a computer at the same time.

## Synth behaviour

Monophonic square/pulse wave, one note at a time.

| Control | Effect |
|---|---|
| Keys | Pitch: `440 * 2^((note - 69) / 12)` |
| Pulse width knob | Hollow (50%) to thin and nasal (about 5-10%) |
| Glide knob | Slides between notes |
| Vibrato knob | Vibrato depth |
| Tone knob | Analogue low-pass filter |
| Volume knob | Output level |

Tone and volume are analogue, so the code does not read them.

## Sample modes

The button cycles Synth -> Sample 1 -> Sample 2 -> Sample 3 -> Synth. The LED blinks the mode number.

- Samples are converted on a computer and compiled into the program: mono, 8-bit, about 22 kHz, about 22 KB per second
- Needs a converter script (WAV to C header)
- Needs PWM used as a simple DAC at a high carrier frequency
- Keys set the playback speed, so pitch and length change together
- In sample mode the knobs become start point (GP28), bitcrush (GP27) and wobble (GP26)

**Keeping length constant while pitch changes**

- *Pre-made versions:* pitch-shift on the computer, one version every third note, with small speed changes in between. Best sound, uses more flash
- *Granular, live on the Pico:* overlapping slices of about 50 ms. More flexible, rougher sound
- Agreed starting suggestion: speed-based playback first, then granular as an extra mode

## Later ideas

- Sawtooth, triangle and sine waves
- Volume envelopes, then 3-4 note chords
- FM sounds
- Microphone for a live sampler or robot voice. All three ADC inputs are in use, so this needs an external ADC or giving up a knob
- Analogue filter kit
- Vocoder: likely needs a Pico 2 or Daisy Seed

## Repo layout

Folders marked "planned" don't exist yet.

```
README.md
HANDOVER.md
firmware/
  01_blink/
  02_keyboard_test/
  03_first_sound/
  04_pulse_button/
  05_pulse_sweep/
  synth/      # planned
uf2/          # compiled files, ready to drag onto the Pico
tools/        # planned: WAV-to-header converter
samples/      # planned: source audio
docs/         # planned: wiring notes and photos
```

## Next prompt for Claude Code

> Read HANDOVER.md and carry on from "Next steps". Work on a feature branch, and don't use tables in Markdown files. Stages 1 to 4 work.
