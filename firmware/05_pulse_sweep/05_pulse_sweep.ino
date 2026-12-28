// Stage 5: pulse width sweep.
// Plays a square wave on GP15 from a USB MIDI keyboard plugged into the USB-A
// socket (D+ GP2, D- GP3). One note at a time: the newest held key wins, and
// letting go of it returns to the key held before it.
//
// How much of each wave is "on" (the pulse width) sets the sound, from full and
// hollow to thin and nasal. A button between GP14 and ground controls it:
//   quick press  turns a slow, automatic sweep on or off
//   hold         turns the sweep off and steps through six fixed sounds
//
// The Pico's onboard LED shows the connection:
//   heartbeat      program running, no keyboard found
//   fast blinking  a USB device was found, but it is not usable as MIDI
//   steady on      keyboard ready
// The LED on GP16 lights while a note is playing.
// Notes are also printed to the serial monitor.
//
// Core 1 runs the USB host. Core 0 does everything else.

#include "pio_usb.h"
#include "Adafruit_TinyUSB.h"
#include "hardware/clocks.h"
#include "hardware/pwm.h"
#include "pico/util/queue.h"

#if !defined(USE_TINYUSB)
#error "Set USB Stack to Adafruit TinyUSB"
#endif
#if F_CPU != 120000000L && F_CPU != 240000000L
#error "Set CPU Speed to 120 MHz or 240 MHz"
#endif

const uint8_t PIN_USB_DP = 2;  // D- must be the next pin, GP3
const uint8_t PIN_BUTTON = 14;
const uint8_t PIN_AUDIO = 15;
const uint8_t PIN_NOTE_LED = 16;

// The wave is on for 1/2, 1/4, 1/8... of its length. To change the sounds, edit
// this list; the button steps through however many there are.
const uint8_t PULSE_DIVISORS[] = {2, 4, 8, 16, 24, 32};
const uint8_t PULSE_COUNT = sizeof(PULSE_DIVISORS);

// The sweep goes from SWEEP_WIDE to SWEEP_NARROW and back every SWEEP_MS.
const float SWEEP_WIDE = 0.5f;
const float SWEEP_NARROW = 0.05f;
const uint32_t SWEEP_MS = 3000;

const uint32_t BOUNCE_MS = 20;  // ignore button changes closer together than this
const uint32_t HOLD_MS = 500;   // holding this long moves to the next sound

struct MidiMessage {
  uint8_t status, data1, data2;
};

Adafruit_USBH_Host USBHost;
bool core1_separate_stack = true;  // gives each core a full 8 KB stack

// Shared between the cores
queue_t midiQueue;
volatile bool queueReady = false;
volatile bool deviceAttached = false;
volatile bool midiReady = false;

// ---------- Core 1: USB host ----------

void setup1() {
  while (!queueReady) delay(1);

  pio_usb_configuration_t config = PIO_USB_DEFAULT_CONFIG;
  config.pin_dp = PIN_USB_DP;
  USBHost.configure_pio_usb(1, &config);
  USBHost.begin(1);
}

void loop1() {
  USBHost.task();
}

void tuh_mount_cb(uint8_t address) {
  deviceAttached = true;
}

void tuh_umount_cb(uint8_t address) {
  deviceAttached = false;
}

void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t *info) {
  midiReady = true;
}

void tuh_midi_umount_cb(uint8_t idx) {
  midiReady = false;
}

void tuh_midi_rx_cb(uint8_t idx, uint32_t bytes) {
  uint8_t packet[4];
  while (tuh_midi_packet_read(idx, packet)) {
    // packet[0] is USB bookkeeping; its low half is 0x8-0xE for the ordinary
    // messages we want (notes, controls, pitch bend).
    uint8_t type = packet[0] & 0x0F;
    if (type < 0x8 || type > 0xE) continue;
    MidiMessage message = {packet[1], packet[2], packet[3]};
    queue_try_add(&midiQueue, &message);
  }
}

// ---------- Core 0: sound, LEDs and serial ----------

// Held keys, oldest first. The last one is the note that sounds.
uint8_t heldNotes[128];
uint8_t heldCount = 0;

uint8_t pulseChoice = 0;  // position in PULSE_DIVISORS
bool sweepOn = false;
uint32_t sweepStartedAt = 0;
uint32_t wavePeriod = 0;  // length of the current wave, in PWM counts

void startAudio() {
  gpio_set_function(PIN_AUDIO, GPIO_FUNC_PWM);
  pwm_set_gpio_level(PIN_AUDIO, 0);
  pwm_set_enabled(pwm_gpio_to_slice_num(PIN_AUDIO), true);
}

// The share of each wave that is on right now, from 0 to 1.
float pulseWidth() {
  if (!sweepOn) return 1.0f / PULSE_DIVISORS[pulseChoice];

  // Follow a cosine curve, so the sweep slows gently at each end.
  float progress = ((millis() - sweepStartedAt) % SWEEP_MS) / (float)SWEEP_MS;
  float height = 0.5f + 0.5f * cosf(2.0f * PI * progress);
  return SWEEP_NARROW + (SWEEP_WIDE - SWEEP_NARROW) * height;
}

void updatePulse() {
  uint32_t level = heldCount > 0 ? lroundf(wavePeriod * pulseWidth()) : 0;
  pwm_set_gpio_level(PIN_AUDIO, level);
}

// The PWM hardware makes the square wave: one PWM cycle is one sound wave.
void playNote(uint8_t note) {
  float frequency = 440.0f * powf(2.0f, (note - 69) / 12.0f);
  float clock = clock_get_hz(clk_sys);

  // Slow the counter just enough for one wave to fit in its 16 bits. The
  // divider works in sixteenths.
  float divider = ceilf(clock / (frequency * 65536.0f) * 16.0f) / 16.0f;
  if (divider < 1.0f) divider = 1.0f;
  wavePeriod = lroundf(clock / (divider * frequency));

  uint slice = pwm_gpio_to_slice_num(PIN_AUDIO);
  pwm_set_clkdiv(slice, divider);
  pwm_set_wrap(slice, wavePeriod - 1);
}

void updateSound() {
  if (heldCount > 0) playNote(heldNotes[heldCount - 1]);
  updatePulse();
}

void removeNote(uint8_t note) {
  uint8_t kept = 0;
  for (uint8_t i = 0; i < heldCount; i++) {
    if (heldNotes[i] != note) heldNotes[kept++] = heldNotes[i];
  }
  heldCount = kept;
}

void releaseAllKeys() {
  heldCount = 0;
  updateSound();
}

void handleMessage(const MidiMessage &m) {
  uint8_t kind = m.status & 0xF0;
  uint8_t note = m.data1 & 0x7F;

  if (kind == 0x90 && m.data2 > 0) {
    removeNote(note);
    heldNotes[heldCount++] = note;
    updateSound();
    Serial.printf("Note on   %3u  velocity %3u\r\n", note, m.data2);
  } else if (kind == 0x80 || kind == 0x90) {  // note-on at velocity 0 = off
    removeNote(note);
    updateSound();
    Serial.printf("Note off  %3u\r\n", note);
  } else {
    Serial.printf("Other     %02X %02X %02X\r\n", m.status, m.data1, m.data2);
  }
}

void toggleSweep() {
  sweepOn = !sweepOn;
  sweepStartedAt = millis();
  updatePulse();
  Serial.println(sweepOn ? "Sweep on" : "Sweep off");
}

void nextSound() {
  sweepOn = false;
  pulseChoice = (pulseChoice + 1) % PULSE_COUNT;
  updatePulse();
  Serial.printf("Pulse     1/%u\r\n", PULSE_DIVISORS[pulseChoice]);
}

void checkButton() {
  static bool wasPressed = false;
  static bool wasHeld = false;
  static uint32_t changedAt = 0;
  static uint32_t steppedAt = 0;
  uint32_t now = millis();

  // The pin is held high by the pull-up, and the button connects it to ground.
  bool pressed = digitalRead(PIN_BUTTON) == LOW;

  // A button's contacts bounce for a few milliseconds, so ignore changes that
  // come too soon after the last one.
  if (pressed != wasPressed && now - changedAt >= BOUNCE_MS) {
    wasPressed = pressed;
    changedAt = now;
    if (pressed) {
      wasHeld = false;
      steppedAt = now;
    } else if (!wasHeld) {
      toggleSweep();  // let go quickly, so it was a quick press
    }
  }

  if (wasPressed && now - steppedAt >= HOLD_MS) {
    wasHeld = true;
    steppedAt = now;
    nextSound();
  }
}

void showStatus() {
  uint32_t now = millis();
  bool on;
  if (midiReady) {
    on = true;
  } else if (deviceAttached) {
    on = now % 200 < 100;
  } else {
    uint32_t t = now % 1250;
    on = t < 100 || (t >= 250 && t < 350);
  }
  digitalWrite(LED_BUILTIN, on);
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(PIN_NOTE_LED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  startAudio();
  Serial.begin(115200);
  queue_init(&midiQueue, sizeof(MidiMessage), 64);
  queueReady = true;
}

void loop() {
  static bool wasReady = false;
  bool ready = midiReady;
  if (ready != wasReady) {
    wasReady = ready;
    releaseAllKeys();
    Serial.println(ready ? "Keyboard ready" : "Keyboard unplugged");
  }

  MidiMessage message;
  while (queue_try_remove(&midiQueue, &message)) handleMessage(message);
  checkButton();
  if (sweepOn) updatePulse();

  digitalWrite(PIN_NOTE_LED, heldCount > 0);
  showStatus();
}
