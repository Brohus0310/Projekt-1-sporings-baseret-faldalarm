#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

const int piezoPin = D3;
const int alarmKnap = A1;
LiquidCrystal_I2C lcd(0x3F, 20, 4);

enum AlarmTilstand { VENTER, BIPPER, LYD_STOPPET };
AlarmTilstand tilstand = VENTER;

unsigned long sidsteBip = 0;
unsigned long faldStart = 0;
unsigned long sidstVistSekund = 0;

// Nederste linje på displayet
char temperaturLinje[21] = "Temperatur: --";
bool visStopBesked = false;
unsigned long stopTid = 0;

char alarmId[9] = "";
bool stopAfventer = false;
bool stopSendt = false;
unsigned long sidsteStop = 0;

bool radioSender = false;
unsigned long sidsteTxTjek = 0;

// ---------------- Display ----------------

void skrivLinje(int raekke, const char *tekst) {
  char linje[21];
  snprintf(linje, sizeof(linje), "%-20.20s", tekst);
  lcd.setCursor(0, raekke);
  lcd.print(linje);
}

void visStartskaerm() {
  skrivLinje(0, "GPS-modtager");
  skrivLinje(1, "Venter paa fald...");
  skrivLinje(2, "");
  skrivLinje(3, "");
}

void visPosition(const char *lat, const char *lon) {
  if (!*lat) {
    skrivLinje(1, "Afventer GPS...");
    skrivLinje(2, "");
    return;
  }

  char linje[21];
  snprintf(linje, sizeof(linje), "Lat: %s", lat);
  skrivLinje(1, linje);
  snprintf(linje, sizeof(linje), "Lon: %s", lon);
  skrivLinje(2, linje);
}

// ---------------- Alarm og knap ----------------

void bip() {
  tone(piezoPin, 4000, 400);
  sidsteBip = millis();
}

// Et langt tryk tæller kun én gang.
bool nytKnaptryk() {
  static bool klar = true;
  static unsigned long sidstNede = 0;

  if (digitalRead(alarmKnap) == LOW) {
    sidstNede = millis();
    if (klar) {
      klar = false;
      return true;
    }
  } else if (millis() - sidstNede >= 30) {
    klar = true;
  }
  return false;
}

void opdaterAlarm() {
  if (nytKnaptryk()) {
    if (tilstand == BIPPER) {
      // Første tryk stopper lyden og gør STOP-pakken klar.
      noTone(piezoPin);
      tilstand = LYD_STOPPET;
      stopAfventer = true;
      stopSendt = false;

      skrivLinje(3, "Alarm stoppet");
      stopTid = millis();
      visStopBesked = true;

    } else if (tilstand == LYD_STOPPET) {
      // Andet tryk går direkte tilbage til startskærmen.
      tilstand = VENTER;
      visStopBesked = false;
      visStartskaerm();
    }
  }

  // Gendan temperaturen efter 3 sekunder uden at blokere radioen.
  if (visStopBesked && millis() - stopTid >= 3000UL) {
    visStopBesked = false;
    skrivLinje(3, temperaturLinje);
  }

  if (tilstand == BIPPER && millis() - sidsteBip >= 600) bip();

  if (tilstand != VENTER) {
    unsigned long sek = (millis() - faldStart) / 1000;
    if (sek != sidstVistSekund) {
      sidstVistSekund = sek;
      char tid[16];
      snprintf(tid, sizeof(tid), "%02lu:%02lu", sek / 60, sek % 60);
      lcd.setCursor(7, 0);
      lcd.print(tid);
    }
  }
}

// ---------------- LoRa ----------------

bool radioKlar() {
  if (!radioSender) return true;
  if (millis() - sidsteTxTjek < 5) return false;
  sidsteTxTjek = millis();
  if (!LoRa.beginPacket()) return false;
  radioSender = false;
  return true;
}

bool sendTekst(const char *tekst) {
  if (!radioKlar() || !LoRa.beginPacket()) return false;
  LoRa.print(tekst);
  if (!LoRa.endPacket(true)) return false;
  radioSender = true;
  sidsteTxTjek = millis();
  return true;
}

bool laesPakke(char *tekst, int kapacitet) {
  if (!radioKlar()) return false;
  int n = LoRa.parsePacket();
  if (n <= 0 || n >= kapacitet) return false;
  for (int i = 0; i < n; i++) {
    int c = LoRa.read();
    if (c <= 0) return false;
    tekst[i] = (char)c;
  }
  tekst[n] = '\0';
  return true;
}

void modtagBesked() {
  char tekst[64];
  if (!laesPakke(tekst, sizeof(tekst))) return;

  // Kvitteringen stopper gensendelse uden at ændre displayet.
  if (strncmp(tekst, "OK,", 3) == 0) {
    if (stopAfventer && strcmp(tekst + 3, alarmId) == 0) {
      stopAfventer = false;
    }
    return;
  }

  // Faldpakke: lat,lon,1,ID,temperatur
  char *lat = tekst;
  char *komma = strchr(lat, ',');
  if (!komma) return;
  *komma = '\0';

  char *lon = komma + 1;
  komma = strchr(lon, ',');
  if (!komma) return;
  *komma = '\0';

  char *rest = komma + 1;
  if (strncmp(rest, "1,", 2) != 0 || (!*lat != !*lon)) return;

  char *id = rest + 2;
  char *temperatur = strchr(id, ',');
  if (temperatur) {
    *temperatur = '\0';
    temperatur++;
  }
  if (strlen(id) != 8 || strspn(id, "0123456789ABCDEF") != 8) return;

  // Kun et nyt fald starter alarmen og nulstiller tælleren.
  if (strcmp(id, alarmId) != 0) {
    strcpy(alarmId, id);
    stopAfventer = false;
    visStopBesked = false;
    strcpy(temperaturLinje, "Temperatur: --");
    tilstand = BIPPER;
    bip();
    faldStart = millis();
    sidstVistSekund = 0;
    skrivLinje(0, "FALD!  00:00");
  }

  // Ignorer gentagelser af et fald efter andet knaptryk.
  if (tilstand == VENTER) return;

  visPosition(lat, lon);

  // Gem temperaturen, også hvis der står "Alarm stoppet".
  if (temperatur && *temperatur) {
    snprintf(temperaturLinje, sizeof(temperaturLinje),
             "Temperatur: %.5s %cC", temperatur, 223);
  }
  if (!visStopBesked) skrivLinje(3, temperaturLinje);
}

void sendStopHvisNoedvendigt() {
  if (!stopAfventer) return;
  if (stopSendt && millis() - sidsteStop < 15000UL) return;

  char tekst[16];
  snprintf(tekst, sizeof(tekst), "STOP,%s", alarmId);
  if (sendTekst(tekst)) {
    stopSendt = true;
    sidsteStop = millis();
  }
}

// ---------------- Opstart ----------------

void setup() {
  pinMode(piezoPin, OUTPUT);
  digitalWrite(piezoPin, LOW);
  pinMode(alarmKnap, INPUT_PULLUP);

  // Display: SDA på A3, SCL på A4.
  arduino_i2c_config->sdaPort = SL_GPIO_PORT_C;
  arduino_i2c_config->sdaPin = 0;
  arduino_i2c_config->sclPort = SL_GPIO_PORT_A;
  arduino_i2c_config->sclPin = 6;

  lcd.init();
  lcd.backlight();
  visStartskaerm();

  LoRa.setPins(10, 9, 2);
  if (!LoRa.begin(433175000L)) {
    skrivLinje(0, "LoRa-fejl");
    skrivLinje(1, "Tjek kabling");
    while (true) delay(1000);
  }

  LoRa.setSpreadingFactor(12);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(8);
  LoRa.setPreambleLength(12);
  LoRa.setSyncWord(0x12);
  LoRa.enableCrc();
}

void loop() {
  opdaterAlarm();
  modtagBesked();
  sendStopHvisNoedvendigt();
}
