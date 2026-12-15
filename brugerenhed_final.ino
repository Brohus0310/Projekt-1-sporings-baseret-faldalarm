#include <SPI.h>
#include <LoRa.h>
#include <TinyGPS++.h>
#include <Wire.h>
#include <Adafruit_BMP280.h>
#include <math.h>

// ============================================================
// FALDALARM – SENDER
//
// MPU9250 måler acceleration og rotation.
// BMP280 måler lufttryk, som bruges til at beregne højdefald.
// GPS leverer koordinater, og LoRa sender dem til modtageren.
//
// Fald: lat,lon,1,ID. Uden GPS: ,,1,ID. Retursvar: STOP,ID og OK,ID.
// ============================================================

TinyGPSPlus gps;
Adafruit_BMP280 bmp;

// ---------------- GPS og LoRa ----------------


const unsigned long MAX_FIX_AGE_MS = 5000;
const int brugerPiezoPin = D7;  // 3,3 V styresignal til aktiv-høj buzzer/driver
const unsigned long BIP_MS = 400;
const unsigned long PAUSE_MS = 200;

unsigned long alarmNummer = 0;
char alarmId[9] = "";
bool lokalAlarm = false;
bool buzzerHoej = false;
unsigned long sidsteLydskift = 0;
bool faldSkalSendes = false;
bool gpsMangler = false;
bool okAfventer = false;
unsigned long stopModtaget = 0;
unsigned long sidsteFaldpakke = 0;
char lat[16] = "";
char lon[16] = "";
char temperatur[8] = "";

// ---------------- Sensorindstillinger ----------------

const byte MPU_ADDR = 0x68;
const int DT = 20;  // Én måling hvert 20. ms = 50 målinger i sekundet
const int N = 500;  // Plads til de seneste 10 sekunders målinger

// Jeres grænseværdier for faldregistrering
const float DIP = 0.50;        // Lav acceleration før nedslag, i g
const float IMPACT = 2.40;     // Acceleration ved nedslag, i g
const float ROTATION = 150.0;  // Rotation, i grader pr. sekund
const float HEIGHT = 0.55;     // Højdefald, i meter
const float STILL = 10.0;      // Under denne rotation tælles målingen som ro

// Point for hvert faldkriterium
const int W_DIP = 20;
const int W_IMPACT = 30;
const int W_ROTATION = 15;
const int W_HEIGHT = 25;
const int W_STILL = 10;

const int SCORE_LIMIT = 75;  // Mindst 75 af 100 point giver fald

// Målinger med samme indeks hører sammen.
// Eksempel: acc[7], gyro[7] og pressure[7] er målt ved tid[7].
float acc[N];
float gyro[N];
float pressure[N];
unsigned long tid[N];

int naeste = 0;  // Pladsen, hvor næste måling skal gemmes
int antal = 0;   // Hvor mange pladser der indeholder målinger

unsigned long sidsteMaaling = 0;
unsigned long nedslagTid = 0;
bool afventerEftermaaling = false;


// ============================================================
// GPS OG RADIO
// ============================================================

void laesGPS() {
  // GPS'en sender tegn gennem Serial1.
  // TinyGPS++ samler tegnene til bl.a. breddegrad og længdegrad.
  while (Serial1.available()) {
    char tegn = Serial1.read();
    gps.encode(tegn);
    Serial.write(tegn);
  }
}

void startRadio() {
  // CS = D10, reset = D9, DIO0 = D2
  LoRa.setPins(10, 9, 2);

  if (!LoRa.begin(433175000L)) {
    Serial.println("LoRa fejl. Tjek kabling.");
    while (true) delay(1000);
  }

  // Disse radioindstillinger passer til jeres modtager.
  LoRa.setTxPower(20);
  LoRa.setSpreadingFactor(12);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(8);
  LoRa.setPreambleLength(12);
  LoRa.setSyncWord(0x12);
  LoRa.enableCrc();
}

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

void startFald(bool test) {
  // ID følger faldet, så en forsinket STOP til et tidligere fald ignoreres.
  snprintf(alarmId, sizeof(alarmId), "%08lX", ++alarmNummer);
  lokalAlarm = true;
  buzzerHoej = true;
  digitalWrite(brugerPiezoPin, HIGH);
  sidsteLydskift = millis();
  faldSkalSendes = true;
  okAfventer = false;
  // Aflæs temperaturen fra BMP280
  float tempC = bmp.readTemperature();

  // Konverter temperaturen til tekst med én decimal
  temperatur[0] = '\0';
  if (isfinite(tempC)) {
    dtostrf(tempC, 1, 1, temperatur);
  }
  gpsMangler = !test;
  lat[0] = lon[0] = '\0';
  if (test) {
    strcpy(lat, "57.048820");
    strcpy(lon, "9.921750");
  }
  Serial.println(test ? "Testfald" : "Fald registreret");
}

void opdaterBrugerlyd() {
  if (!lokalAlarm) return;
  unsigned long varighed = buzzerHoej ? BIP_MS : PAUSE_MS;
  if (millis() - sidsteLydskift < varighed) return;
  buzzerHoej = !buzzerHoej;
  digitalWrite(brugerPiezoPin, buzzerHoej ? HIGH : LOW);
  sidsteLydskift = millis();
}

void haandterRadio() {
  char tekst[64];
  if (laesPakke(tekst, sizeof(tekst)) && alarmId[0] && strncmp(tekst, "STOP,", 5) == 0 && strcmp(tekst + 5, alarmId) == 0) {
    // Sluk først. Send derefter OK, også hvis den første kvittering gik tabt.
    lokalAlarm = false;
    buzzerHoej = false;
    digitalWrite(brugerPiezoPin, LOW);
    okAfventer = true;
    stopModtaget = millis();
  }
  if (okAfventer) {
    // Giv modparten tid til at skifte fra afsendelse til modtagelse.
    if (millis() - stopModtaget >= 200) {
      snprintf(tekst, sizeof(tekst), "OK,%s", alarmId);
      if (sendTekst(tekst)) okAfventer = false;
    }
    return;
  }

  if (gpsMangler && gps.location.isValid() && gps.location.age() <= MAX_FIX_AGE_MS) {
    dtostrf(gps.location.lat(), 1, 6, lat);
    dtostrf(gps.location.lng(), 1, 6, lon);
    gpsMangler = false;
    faldSkalSendes = true;  // Opdaterer samme fald med GPS.
  }

  // Gentag et ubesvaret fald med god afstand, hvis den første pakke gik tabt.
  if (!faldSkalSendes && !(lokalAlarm && millis() - sidsteFaldpakke >= 300000UL)) return;
  snprintf(tekst, sizeof(tekst), "%s,%s,1,%s,%s",
         lat, lon, alarmId, temperatur);
  if (!sendTekst(tekst)) return;
  faldSkalSendes = false;
  sidsteFaldpakke = millis();
  Serial.print("Sender: ");
  Serial.println(tekst);
}

// ============================================================
// MPU9250 – ACCELEROMETER OG GYROSKOP
// ============================================================

bool writeReg(byte reg, byte value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

int readReg(byte reg) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);

  if (Wire.endTransmission(false)) return -1;
  if (Wire.requestFrom(MPU_ADDR, (byte)1) != 1) return -1;

  return Wire.read();
}

bool checkMPU() {
  // Tjekker, at sensoren stadig bruger de indstillinger,
  // som omregningen til g og grader pr. sekund bygger på.
  int a = readReg(0x1C);
  int g = readReg(0x1B);

  return a >= 0 && g >= 0 && (a & 0x18) == 0x18 && (g & 0x18) == 0x18 && readReg(0x6B) == 0x01 && readReg(0x1A) == 0x04 && readReg(0x1D) == 0x04;
}

bool startMPU() {
  if (!writeReg(0x6B, 0x01)) return false;
  delay(100);

  return writeReg(0x1A, 0x04) && writeReg(0x1D, 0x04) && writeReg(0x1B, 0x18) &&  // Gyroskop: ±2000 grader/s
         writeReg(0x1C, 0x18) &&                                                  // Accelerometer: ±16 g
         checkMPU();
}

int16_t readWord() {
  // Hver akse kommer som to bytes, der samles til ét tal.
  uint8_t hi = Wire.read();
  uint8_t lo = Wire.read();

  return (int16_t)(((uint16_t)hi << 8) | lo);
}

void readIMU(int i) {
  // NAN markerer, at målingen mangler, hvis læsningen fejler.
  acc[i] = NAN;
  gyro[i] = NAN;

  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);

  if (Wire.endTransmission(false) || Wire.requestFrom(MPU_ADDR, (byte)14) != 14) {
    return;
  }

  int16_t ax = readWord();
  int16_t ay = readWord();
  int16_t az = readWord();

  readWord();  // Spring temperaturmålingen over

  int16_t gx = readWord();
  int16_t gy = readWord();
  int16_t gz = readWord();

  // Saml X, Y og Z til én samlet acceleration i g.
  acc[i] = sqrt((float)ax * ax + (float)ay * ay + (float)az * az) / 2048.0;

  // Samme princip for rotation, her i grader pr. sekund.
  gyro[i] = sqrt((float)gx * gx + (float)gy * gy + (float)gz * gz) / 16.4;
}


// ============================================================
// BMP280 – LUFTTRYK
// ============================================================

bool startBMP() {
  // BMP280 kan sidde på en af disse to I2C-adresser.
  if (!bmp.begin(0x76) && !bmp.begin(0x77)) return false;

  bmp.setSampling(
    Adafruit_BMP280::MODE_NORMAL,
    Adafruit_BMP280::SAMPLING_X2,
    Adafruit_BMP280::SAMPLING_X16,
    Adafruit_BMP280::FILTER_X16,
    Adafruit_BMP280::STANDBY_MS_1);

  Wire.setClock(100000);
  delay(500);

  float p = bmp.readPressure();
  return isfinite(p) && p > 80000 && p < 115000;
}


// ============================================================
// FALDANALYSE
// Kaldes, når vi har målinger både før og efter et muligt nedslag.
// ============================================================

void analyse(unsigned long nedslag) {
  double pFoer = 0;
  double pEfter = 0;

  int nFoer = 0, nEfter = 0;
  int nDyk = 0, nMotion = 0, nGyro = 0;
  int dyk = 0, ro = 0;
  float maxGyro = 0;

  // Start ved den ældste måling, også når arrayet er kørt rundt.
  int i = (naeste + N - antal) % N;

  for (int n = 0; n < antal; n++, i = (i + 1) % N) {
    // Negativ tid = før nedslaget. Positiv tid = efter nedslaget.
    int32_t rel = (int32_t)(tid[i] - nedslag);

    // 1–2 sekunder før nedslaget: find lufttrykket før faldet.
    if (rel >= -2000 && rel < -1000 && isfinite(pressure[i])) {
      pFoer += pressure[i];
      nFoer++;
    }

    // Sidste sekund før nedslaget: tæl målinger under 0,50 g.
    if (rel >= -1000 && rel < 0 && isfinite(acc[i])) {
      nDyk++;
      if (acc[i] < DIP) dyk++;
    }

    // Omkring nedslaget: find den højeste rotationshastighed.
    if (rel >= -1000 && rel < 500 && isfinite(acc[i]) && isfinite(gyro[i])) {
      nMotion++;
      if (gyro[i] > maxGyro) maxGyro = gyro[i];
    }

    // 1,5–3,5 sekunder efter: mål trykket og tjek for stilstand.
    if (rel >= 1500 && rel < 3500) {
      if (isfinite(pressure[i])) {
        pEfter += pressure[i];
        nEfter++;
      }

      if (isfinite(gyro[i])) {
        nGyro++;
        if (gyro[i] < STILL) ro++;
      }
    }
  }

  // Der skal være nok gyldige målinger i hvert tidsrum.
  if (nFoer < 45 || nEfter < 90 || nDyk < 45 || nMotion < 68 || nGyro < 90 || !checkMPU()) {
    return;
  }

  // Et højere tryk efter nedslaget svarer til en lavere placering.
  float deltaZ = (pEfter / nEfter - pFoer / nFoer) / (1.225 * 9.82);

  // Nedslaget har allerede givet 30 point. Læg de øvrige kriterier til.
  int score = W_IMPACT;

  if (dyk >= 3) score += W_DIP;
  if (maxGyro >= ROTATION) score += W_ROTATION;
  if (deltaZ >= HEIGHT) score += W_HEIGHT;
  if ((float)ro / nGyro >= 0.75f) score += W_STILL;

  // Her træffes afgørelsen: mindst 75 point giver et faldflag.
  if (score >= SCORE_LIMIT) {
    startFald(false);
  }
}


// ============================================================
// LØBENDE MÅLING
// ============================================================

void maalOgTjekFald() {
  unsigned long nu = millis();
  unsigned long interval = nu - sidsteMaaling;

  // Er der gået under 20 ms, kan loop() gå videre til GPS og radio.
  if (interval < DT) return;
  sidsteMaaling = nu;

  // Et hul på over 30 ms afbryder måleserien.
  if (interval > 30) {
    antal = 0;
    afventerEftermaaling = false;
  }

  int i = naeste;
  int forrige = (i + N - 1) % N;
  int foerForrige = (i + N - 2) % N;

  tid[i] = nu;
  readIMU(i);

  pressure[i] = bmp.readPressure();
  if (pressure[i] < 80000 || pressure[i] > 115000) {
    pressure[i] = NAN;
  }

  // Efter sidste plads starter vi forfra og overskriver den ældste måling.
  naeste = (i + 1) % N;
  if (antal < N) antal++;

  if (afventerEftermaaling) {
    // Vi har set et muligt nedslag. Mål videre i 3,5 sekunder,
    // så analysen også kan vurdere stilstanden bagefter.
    if (nu - nedslagTid >= 3500) {
      analyse(nedslagTid);
      afventerEftermaaling = false;
    }
  } else if (antal >= 3 && !(acc[foerForrige] >= IMPACT) && acc[forrige] >= IMPACT && acc[i] >= IMPACT) {
    // To målinger i træk på mindst 2,40 g starter analysens tidsvindue.
    nedslagTid = tid[forrige];
    afventerEftermaaling = true;
  }
}


// ============================================================
// SETUP – KØRER ÉN GANG
// ============================================================

void setup() {
  Serial.begin(115200);  // Serial Monitor
  Serial1.begin(9600);   // GPS

  pinMode(brugerPiezoPin, OUTPUT);
  digitalWrite(brugerPiezoPin, LOW);
  startRadio();
  // Variér start-ID mellem opstarter. ID'et bruges kun til at matche svar.
  alarmNummer = micros();
  for (int i = 0; i < 4; i++) alarmNummer = (alarmNummer << 8) ^ LoRa.random() ^ micros();

  Wire.begin();
  Wire.setClock(100000);
  delay(500);

  if (!startMPU() || !startBMP()) {
    Serial.println("Sensorfejl. Kontroller forbindelser.");
    while (true) delay(1000);
  }

  Serial.println("Sender klar. Automatisk faldregistrering startet.");
  Serial.println("Skriv f for at sende et testfald.");
}

// ============================================================
// LOOP – KØRER HELE TIDEN
// ============================================================

void loop() {
  maalOgTjekFald();
  laesGPS();
  static unsigned long sidsteGpsTjek = 0;
  if (millis() - sidsteGpsTjek >= 2000) {
    sidsteGpsTjek = millis();

    Serial.print("GPS-tegn: ");
    Serial.print(gps.charsProcessed());
    Serial.print(" | Gyldige GPS-beskeder: ");
    Serial.print(gps.passedChecksum());
    Serial.print(" | Frisk position: ");
    Serial.println(gps.location.isValid() && gps.location.age() <= 5000 ? "JA" : "NEJ");
  }

  if (Serial.available() && Serial.read() == 'f') startFald(true);
  opdaterBrugerlyd();
  haandterRadio();
}
