#include <TinyGPS++.h>

TinyGPSPlus gps;

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);
}

void loop() {
  while (Serial1.available()) {
    gps.encode(Serial1.read());
  }

  Serial.print("Satellitter: ");
  Serial.println(gps.satellites.value());

  Serial.print("Fix: ");
  Serial.println(gps.location.isValid());

  delay(1000);
}