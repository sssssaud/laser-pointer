// Ring firmware (Phase 3b): MPU6050 roll/pitch -> HC-05 over Bluetooth, Pro Mini 5V / 16 MHz.
// Sends "<roll>,<pitch>\n" ~18 times/s to the HC-05 and the same line to USB Serial (9600).
// Wiring: MPU SDA->A4, SCL->A5 | HC-05 TXD->D10, D11->10k->RXD, RXD->10k->10k->GND | all VCC 5V, GND common
// Keep the sensor still for the first 2 s: the gyro offset is measured then.
#include <Wire.h>
#include <SoftwareSerial.h>

SoftwareSerial bt(10, 11);   // RX, TX

const uint8_t MPU = 0x68;
float roll = 0, pitch = 0;
float gxOff = 0, gyOff = 0;
unsigned long lastTime;

int16_t read16() {
  uint8_t h = Wire.read();
  uint8_t l = Wire.read();
  return (int16_t)(((uint16_t)h << 8) | l);
}

// Accelerometer + temperature + gyro: 14 bytes from register 0x3B
void readMPU(int16_t &ax, int16_t &ay, int16_t &az, int16_t &gx, int16_t &gy) {
  Wire.beginTransmission(MPU);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU, (uint8_t)14);
  ax = read16(); ay = read16(); az = read16();
  read16();                                  // temperature (not used)
  gx = read16(); gy = read16();
  read16();                                  // gz: yaw not used (drifts without magnetometer)
}

float accRollOf(int16_t ay, int16_t az) { return atan2(ay, az) * 180.0 / PI; }
float accPitchOf(int16_t ax, int16_t ay, int16_t az) {
  return atan2(-ax, sqrt((float)ay * ay + (float)az * az)) * 180.0 / PI;
}

void setup() {
  Serial.begin(9600);
  bt.begin(9600);
  Wire.begin();

  // Wake the MPU6050 (it starts in sleep mode)
  Wire.beginTransmission(MPU);
  Wire.write(0x6B);
  Wire.write(0);
  if (Wire.endTransmission() != 0) {
    Serial.println("MPU6050 NOT FOUND - check wiring (A4/A5, VCC, GND)");
    while (1);
  }
  Serial.println("MPU6050 OK");

  // Gyro offset: average 200 samples (~2 s) while still. A gyro reads a few deg/s even when
  // not moving; uncorrected, that bias shifts the filtered angle by several degrees.
  Serial.println("Calibrating gyro - keep still");
  int16_t ax, ay, az, gx, gy;
  long sx = 0, sy = 0;
  for (int i = 0; i < 200; i++) {
    readMPU(ax, ay, az, gx, gy);
    sx += gx; sy += gy;
    delay(10);
  }
  gxOff = sx / 200.0;
  gyOff = sy / 200.0;
  Serial.print("Gyro offset (raw) X: "); Serial.print(gxOff, 1);
  Serial.print("  Y: ");                 Serial.println(gyOff, 1);

  // Start from the accelerometer's angle instead of 0, so there is no slow climb at startup
  roll  = accRollOf(ay, az);
  pitch = accPitchOf(ax, ay, az);
  lastTime = millis();
}

void loop() {
  int16_t ax, ay, az, gx, gy;
  readMPU(ax, ay, az, gx, gy);

  float dt = (millis() - lastTime) / 1000.0;
  lastTime = millis();

  // Complementary filter: gyro for smooth motion, accelerometer to cancel drift
  roll  = 0.96 * (roll  + ((gx - gxOff) / 131.0) * dt) + 0.04 * accRollOf(ay, az);
  pitch = 0.96 * (pitch + ((gy - gyOff) / 131.0) * dt) + 0.04 * accPitchOf(ax, ay, az);

  bt.print(roll, 1);     bt.print(',');     bt.println(pitch, 1);
  Serial.print(roll, 1); Serial.print(','); Serial.println(pitch, 1);
  delay(50);
}
