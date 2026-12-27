// Stage 2: keyboard test.
// Reads a USB MIDI keyboard plugged into the USB-A socket (D+ GP2, D- GP3).
//
// The Pico's onboard LED shows the connection:
//   heartbeat      program running, no keyboard found
//   fast blinking  a USB device was found, but it is not usable as MIDI
//   steady on      keyboard ready
// The LED on GP16 lights while any key is held.
// Notes are also printed to the serial monitor.
//
// Core 1 runs the USB host. Core 0 does everything else.

#include "pio_usb.h"
#include "Adafruit_TinyUSB.h"
#include "pico/util/queue.h"

#if !defined(USE_TINYUSB)
#error "Set USB Stack to Adafruit TinyUSB"
#endif
#if F_CPU != 120000000L && F_CPU != 240000000L
#error "Set CPU Speed to 120 MHz or 240 MHz"
#endif

const uint8_t PIN_USB_DP = 2;  // D- must be the next pin, GP3
const uint8_t PIN_NOTE_LED = 16;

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

// ---------- Core 0: LEDs and serial ----------

bool keyDown[128];

void releaseAllKeys() {
  memset(keyDown, 0, sizeof(keyDown));
}

bool anyKeyDown() {
  for (bool down : keyDown) {
    if (down) return true;
  }
  return false;
}

void handleMessage(const MidiMessage &m) {
  uint8_t kind = m.status & 0xF0;
  uint8_t note = m.data1 & 0x7F;

  if (kind == 0x90 && m.data2 > 0) {
    keyDown[note] = true;
    Serial.printf("Note on   %3u  velocity %3u\r\n", note, m.data2);
  } else if (kind == 0x80 || kind == 0x90) {  // note-on at velocity 0 = off
    keyDown[note] = false;
    Serial.printf("Note off  %3u\r\n", note);
  } else {
    Serial.printf("Other     %02X %02X %02X\r\n", m.status, m.data1, m.data2);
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

  digitalWrite(PIN_NOTE_LED, anyKeyDown());
  showStatus();
}
