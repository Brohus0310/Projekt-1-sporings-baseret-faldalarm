#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x3F, 20, 4); // Her er vores adresse: 3X0F

void setup() {
  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("Test 20x4"); // Række 1

  lcd.setCursor(0, 1);
  lcd.print("Raekke 2");

  lcd.setCursor(0, 2);
  lcd.print("Raekke 3");

  lcd.setCursor(0, 3);
  lcd.print("Raekke 4");
}

void loop() {
}