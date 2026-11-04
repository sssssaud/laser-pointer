// Diagnostic: proves Serial works (readable baud reveals the real clock), then scans I2C
// with a timeout so a stuck bus cannot hang the sketch. Prints SDA/SCL levels (1 = idle, 0 = held low).
#include <Wire.h>

void setup() {
  Serial.begin(9600);
  Wire.begin();
  Wire.setWireTimeout(25000, true);   // 25 ms; reset the bus on timeout instead of hanging
}

void loop() {
  Serial.print("alive ms="); Serial.println(millis());
  byte found = 0;
  for (byte a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    byte e = Wire.endTransmission();
    if (e == 0) { Serial.print(" I2C device at 0x"); Serial.println(a, HEX); found++; }
    if (e == 5) { Serial.println(" I2C TIMEOUT (bus stuck: check SDA/SCL/VCC/GND)"); break; }
  }
  if (!found) Serial.println(" no I2C devices found");
  Serial.print(" SDA(A4)="); Serial.print(digitalRead(A4));
  Serial.print(" SCL(A5)="); Serial.println(digitalRead(A5));
  delay(1000);
}
