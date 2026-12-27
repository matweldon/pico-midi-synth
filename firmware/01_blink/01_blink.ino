// Stage 1: upload test.
// Two quick flashes, then a pause, like a heartbeat. The pattern is different
// from Raspberry Pi's own blink.uf2, so you can tell that our code is running.

void flash() {
  digitalWrite(LED_BUILTIN, HIGH);
  delay(100);
  digitalWrite(LED_BUILTIN, LOW);
  delay(150);
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {
  flash();
  flash();
  delay(750);
}
