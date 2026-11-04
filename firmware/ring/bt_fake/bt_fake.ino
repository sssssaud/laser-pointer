// Phase 3a: send FAKE angles over the HC-05 (no MPU involved), to test the Bluetooth link alone.
// Wiring: HC-05 TXD -> D10 | Pro Mini D11 -> 1k -> HC-05 RXD, HC-05 RXD -> 2k -> GND (5V -> 3.3V)
// Format, 20 lines/s: "<roll>,<pitch>\n", e.g. "12.3,-4.5". Same line also goes to USB Serial.
#include <SoftwareSerial.h>

SoftwareSerial bt(10, 11);   // RX, TX: pins 0/1 stay free for uploading and debugging

void setup() {
  Serial.begin(9600);
  bt.begin(9600);            // HC-05 data-mode default; some modules ship at 38400
  Serial.println("BT fake angles");
}

void loop() {
  float t = millis() / 1000.0;
  float roll  = 45 * sin(t);          // sweeps -45..+45 every ~6 s (the base maps +-45 deg to the servo range)
  float pitch = 30 * cos(t * 0.5);
  bt.print(roll, 1);     bt.print(',');     bt.println(pitch, 1);
  Serial.print(roll, 1); Serial.print(','); Serial.println(pitch, 1);
  delay(50);
}
