#include <Wire.h>
#include <Adafruit_BMP280.h>

Adafruit_BMP280 bmp;

const float RHO  = 1.225f; // kg/m^3
const float G_DK = 9.82f;  // m/s^2
const unsigned long SAMPLE_INTERVAL_MS = 20; // 50 Hz

// Valgfrit: Tilslut en trykknap mellem pin D2 og GND (ellers brug blot Serial Monitor)
const int BUTTON_PIN = 2;

int maalingNr = 0;

// Læser et rent gennemsnit af N samples direkte fra BMP280 (uden langsomt software-filter)
double maelGennemsnitsTryk(int antalSamples) {
  double sumP = 0.0;
  int gyldige = 0;
  float forrigeP = bmp.readPressure();

  while (gyldige < antalSamples) {
    float p = bmp.readPressure();
    // Frasorter kun deciderede I2C-glitches (> 25 Pa spring)
    if (p > 80000.0f && p < 115000.0f && fabs(p - forrigeP) <= 25.0f) {
      sumP += (double)p;
      forrigeP = p;
      gyldige++;
    }
    delay(SAMPLE_INTERVAL_MS);
  }
  return sumP / (double)antalSamples;
}

// Venter på at brugeren trykker på knappen på D2 ELLER trykker Enter i Serial Monitor
void ventPaaKlar() {
  // Tøm gammel Serial-buffer først
  while (Serial.available()) Serial.read();

  while (true) {
    // Tjek Serial Monitor (enhver tast + Enter)
    if (Serial.available()) {
      while (Serial.available()) Serial.read();
      return;
    }
    // Tjek fysisk knap på D2 (aktiv LOW)
    if (digitalRead(BUTTON_PIN) == LOW) {
      delay(50); // Debounce
      while (digitalRead(BUTTON_PIN) == LOW); // Vent til knap slippes
      return;
    }
    delay(10);
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000);

  pinMode(BUTTON_PIN, INPUT_PULLUP);

  Wire.begin();
  Wire.setClock(400000);

  if (!bmp.begin(0x76) && !bmp.begin(0x77)) {
    Serial.println("FEJL: BMP280 ikke fundet!");
    while (1);
  }

  // Samme hardware-filtrering som i faldkoden (reagerer hurtigt på 0,2-0,3 sek.)
  bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                  Adafruit_BMP280::SAMPLING_X2,
                  Adafruit_BMP280::SAMPLING_X16,
                  Adafruit_BMP280::FILTER_X16,
                  Adafruit_BMP280::STANDBY_MS_1);

  Serial.println("Varmer sensor op i 3 sekunder...");
  delay(3000);

  Serial.println("\n=== VALIDERING AF DELTA Z VED KENDT HOEJDEFALD ===");
  Serial.println("TIP: Saet evt. en knap mellem D2 og GND, eller tryk blot ENTER i Serial Monitor.");
  Serial.println("MaalingNr;P_foer_Pa;P_efter_Pa;DeltaP_Pa;Beregnet_DeltaZ_m");
}

void loop() {
  maalingNr++;

  // TRIN 1: Mål oppe i starthøjden
  Serial.print("\n[Maaling "); Serial.print(maalingNr); Serial.println("] TRIN 1: Placer sensoren helt stille i starthoejden -> Tryk ENTER (eller knap D2)...");
  ventPaaKlar();

  Serial.println("   Maaler starthoejde (1,0 sek)...");
  double pFoer = maelGennemsnitsTryk(50); // 50 samples = 1,0 sek

  // TRIN 2: Flyt sensoren ned på gulvet i dit eget tempo
  Serial.println("   OK! Flyt nu sensoren ned paa gulvet, og lad den ligge helt stille -> Tryk ENTER (eller knap D2)...");
  ventPaaKlar();

  // Vent 0,5 sek ekstra så BMP280's eget IIR-filter er faldet 100% til ro på gulvet
  delay(500);

  Serial.println("   Maaler sluthoejde paa gulvet (2,0 sek)...");
  double pEfter = maelGennemsnitsTryk(100); // 100 samples = 2,0 sek

  // Beregn trykforskel og Delta Z
  double deltaP = pEfter - pFoer;
  double deltaZ = deltaP / (RHO * G_DK);

  Serial.println("   RESULTAT (kopier linjen herunder til Excel):");
  Serial.print(maalingNr);     Serial.print(";");
  Serial.print(pFoer, 2);      Serial.print(";");
  Serial.print(pEfter, 2);     Serial.print(";");
  Serial.print(deltaP, 2);     Serial.print(";");
  Serial.println(deltaZ, 3);
}