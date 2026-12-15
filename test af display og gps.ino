#include <TinyGPS++.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

TinyGPSPlus gps;
LiquidCrystal_I2C lcd(0x3F, 20, 4);

double latSum = 0;
double lonSum = 0;
int count = 0;

unsigned long startTime;

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("Venter paa GPS...");
  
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

  // Beregn gennemsnit hvert minut
  if (millis() - startTime >= 60000) {

    if (count > 0) {
      double avgLat = latSum / count;
      double avgLon = lonSum / count;

      // Til Serial Monitor
      Serial.println("Gennemsnit over 1 minut");
      Serial.print("Lat: ");
      Serial.println(avgLat, 6);
      Serial.print("Lon: ");
      Serial.println(avgLon, 6);
      Serial.print("Antal maalinger: ");
      Serial.println(count);

      // Til display
      lcd.clear();

      lcd.setCursor(0, 0);
      lcd.print("Lat:");
      lcd.setCursor(6, 0);
      lcd.print(avgLat, 6);

      lcd.setCursor(0, 1);
      lcd.print("long:");
      lcd.setCursor(6, 1);
      lcd.print(avgLon, 6);

    }

    // Nulstil til næste minut
    latSum = 0;
    lonSum = 0;
    count = 0;
    startTime = millis();
  }
}
