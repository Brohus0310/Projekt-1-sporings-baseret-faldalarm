#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x3F, 20, 4);

void setup() {
  Serial.begin(115200);

  lcd.init();
  lcd.backlight();
}

void loop() {
  // ASCII 32-126: mellemrum, tegn, tal,
  // store bogstaver A-Z og smaa bogstaver a-z.
  for (int tegn = 32; tegn <= 126; tegn++) {

    for (int raekke = 0; raekke < 4; raekke++) {
      lcd.setCursor(0, raekke);

      for (int kolonne = 0; kolonne < 20; kolonne++) {
        lcd.write((uint8_t)tegn);
      }
    }

    delay(1000);  // Vis hele skaermen i et sekund
  }
}
