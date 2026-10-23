#include <TinyGPS++.h>

TinyGPSPlus gps;

double latSum = 0;
double lonSum = 0;
int count = 0;

unsigned long startTime;

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);

  startTime = millis();
}

void loop() {

  while (Serial1.available()) {
    gps.encode(Serial1.read());
  }

  if (gps.location.isUpdated()) {
    latSum += gps.location.lat();
    lonSum += gps.location.lng();
    count++;
  }

  // Hvert minut
  if (millis() - startTime >= 60000) {

    if (count > 0) {
      double avgLat = latSum / count;
      double avgLon = lonSum / count;

      Serial.print("Gennemsnit over 5 sekunder");
      Serial.println();

      Serial.print("Lat: ");
      Serial.println(avgLat, 6);

      Serial.print("Lon: ");
      Serial.println(avgLon, 6);

      Serial.print("Antal maalinger: ");
      Serial.println(count);

      Serial.println();
    }

    // Nulstil til næste periode
    latSum = 0;
    lonSum = 0;
    count = 0;
    startTime = millis();
  }
}