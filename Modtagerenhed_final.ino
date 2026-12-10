#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

const int piezoPin = D3;
const int alarmKnap = A1;
LiquidCrystal_I2C lcd(0x3F, 20, 4);

// Modtageren kan vente, bippe eller vise positionen med lyden stoppet.
enum AlarmTilstand { VENTER,
                     BIPPER,
                     LYD_STOPPET };
AlarmTilstand tilstand = VENTER;

unsigned long sidsteBip = 0;
unsigned long faldStart = 0;
unsigned long sidstVistSekund = 0;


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


// ---------------- Alarm og knap ----------------

void bip() {
  tone(piezoPin, 4000, 400);  // 4000 Hz i 400 ms
  sidsteBip = millis();
}

// Et langt tryk tæller kun én gang.
// Knappen skal have været sluppet i 30 ms, før næste tryk tæller.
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

char alarmId[9] = "";
bool stopAfventer = false;
bool stopSendt = false;
unsigned long sidsteStop = 0;

// parsePacket() kan skifte radioen til modtagelse. Kald den først efter TX.
// beginPacket() returnerer 0, mens radioen sender. Når den er færdig,
// klargør kaldet FIFO'en; derefter kan vi trygt gå tilbage til modtagelse.
bool radioSender = false;
unsigned long sidsteTxTjek = 0;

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


void opdaterAlarm() {
  if (nytKnaptryk()) {
    if (tilstand == BIPPER) {
      noTone(piezoPin);
      tilstand = LYD_STOPPET;
      stopAfventer = true;
      stopSendt = false;
      skrivLinje(3, "Afventer STOP-svar");
    } else if (tilstand == LYD_STOPPET) {
      tilstand = VENTER;
      visStartskaerm();
      if (stopAfventer) skrivLinje(3, "Afventer STOP-svar");
    }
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

void modtagBesked() {
  char tekst[64];
  if (!laesPakke(tekst, sizeof(tekst))) return;
  if (strncmp(tekst, "OK,", 3) == 0) {
    if (stopAfventer && strcmp(tekst + 3, alarmId) == 0) {
      stopAfventer = false;
      skrivLinje(3, "Begge stoppet: OK");
    }
    return;
  }

  // Forvent lat,lon,1,ID. Begge koordinater kan være tomme før GPS-fix.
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
  if (strlen(id) != 8 || strspn(id, "0123456789ABCDEF") != 8) return;

  if (strcmp(id, alarmId) != 0) {
    strcpy(alarmId, id);
    stopAfventer = false;
    tilstand = BIPPER;
    bip();
    faldStart = millis();
    sidstVistSekund = 0;
    skrivLinje(0, "FALD!  00:00");
    skrivLinje(3, "Tryk for at stoppe");
  }
  // Gentagne pakker for samme ID må ikke genstarte lyd eller tæller.
  if (tilstand != VENTER) visPosition(lat, lon);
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

  // LoRa: CS på D10, reset på D9 og DIO0 på D2.
  LoRa.setPins(10, 9, 2);

  if (!LoRa.begin(433175000L)) {
    skrivLinje(0, "LoRa-fejl");
    skrivLinje(1, "Tjek kabling");
    while (true) delay(1000);
  }

  LoRa.setSpreadingFactor(12);
  LoRa.setSignalBandwidth(62500);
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
