// One-time setup: USB Serial (9600) <-> ring HC-05 in AT mode (38400), so the laptop can send AT commands.
// Start the HC-05 in AT mode: hold its button while powering up (LED blinks slowly, ~2 s).
// Same wiring as ring_tx: HC-05 TXD->D10, D11->divider->RXD. Re-flash ring_tx afterwards.
#include <SoftwareSerial.h>

SoftwareSerial bt(10, 11);   // RX, TX

void setup() {
  Serial.begin(9600);
  bt.begin(38400);           // HC-05 AT mode is always 38400
  Serial.println("AT bridge ready");
}

void loop() {
  if (Serial.available()) bt.write(Serial.read());
  if (bt.available()) Serial.write(bt.read());
}
