#include <Wire.h>
#include <Adafruit_BMP280.h>

Adafruit_BMP280 bmp;  // I2C

void setup() {
  Serial.begin(9600);

  Serial.println(F("BMP280 temperatur test"));

  if (!bmp.begin(0x76)) {
    Serial.println(F("BMP280 blev ikke fundet. Tjek ledninger og I2C-adresse."));
    while (1) {
      delay(10);
    }
  }
}
void loop() {
  Serial.print(F("Temperature = "));
  Serial.print(bmp.readTemperature());
  Serial.println(" *C");

  Serial.println();
  delay(30000);
}
