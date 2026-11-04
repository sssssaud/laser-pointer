// Base firmware (Phase 4+5): receives "<roll>,<pitch>\n" from the ring over the HC-05, aims 2 servos, switches the laser.
// Wiring: HC-05 TXD->D2 (RXD empty) | pan servo signal->D9, tilt servo signal->D10 | laser module signal->D11
// Servos: power from 5V directly with a 470uF cap across it, NOT from a Nano I/O pin.
// Safety: laser is ON only while valid data keeps arriving; 500 ms without data -> laser OFF.
#include <SoftwareSerial.h>
#include <Servo.h>
#include <stdlib.h>

SoftwareSerial bt(2, 3);           // RX = HC-05 TXD. D3 unused: the base never sends.
Servo pan, tilt;
const byte LASER = 11;
const float RANGE = 45.0;          // +-45 deg of hand tilt -> full 0..180 servo swing
const int STEP = 4;                // max servo degrees per update (~16/s): smooth, and limits current spikes
int panPos = 90, tiltPos = 90;
char line[24];
byte len = 0;
unsigned long lastRx = 0;

// Parse "roll,pitch" strictly; garbled Bluetooth lines are dropped instead of jerking the servos.
bool parse(const char *s, float &roll, float &pitch) {
  char *end;
  roll = strtod(s, &end);
  if (end == s || *end != ',') return false;
  const char *p = end + 1;
  pitch = strtod(p, &end);
  if (end == p || *end != '\0') return false;
  return fabs(roll) <= 180 && fabs(pitch) <= 180;
}

int toServo(float deg) {
  return constrain((int)(90 + deg * 90.0 / RANGE), 0, 180);
}

// Move toward the target by at most STEP; ignore 1-degree jitter so the servos don't hum and draw current.
// Fast jumps on both servos browned out USB power and reset everything (2026-11-04).
int approach(int cur, int target) {
  if (abs(target - cur) <= 1) return cur;
  return cur + constrain(target - cur, -STEP, STEP);
}

void setup() {
  Serial.begin(9600);
  bt.begin(9600);
  pinMode(LASER, OUTPUT);
  digitalWrite(LASER, LOW);
  Serial.println("base ready");
  // Start the servos one at a time: both jumping at once drew enough current to brown out USB power.
  pan.write(90);  pan.attach(9);    // write before attach = first pulse is already 90 deg, no jump to a default
  delay(500);
  tilt.write(90); tilt.attach(10);
  delay(500);
  Serial.println("servos on");
}

void loop() {
  while (bt.available()) {
    char c = bt.read();
    if (c == '\n') {
      line[len] = '\0';
      len = 0;
      float roll, pitch;
      if (parse(line, roll, pitch)) {
        panPos = approach(panPos, toServo(roll));
        tiltPos = approach(tiltPos, toServo(pitch));
        pan.write(panPos);
        tilt.write(tiltPos);
        digitalWrite(LASER, HIGH);
        lastRx = millis();
        Serial.print("RX "); Serial.print(roll, 1); Serial.print(','); Serial.println(pitch, 1);
      }
    } else if (c != '\r' && len < sizeof(line) - 1) {
      line[len++] = c;
    } else if (len >= sizeof(line) - 1) {
      len = 0;                     // overlong garbage: start over
    }
  }
  if (millis() - lastRx > 500) digitalWrite(LASER, LOW);   // ring off / link lost -> laser off
}
