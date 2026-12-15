#include <Wire.h>
#include <Adafruit_BMP280.h>
#include <math.h>
#include <ctype.h>

// KONFIGURATION
// Arduino Nano Matter + GY-91
const uint8_t MPU_ADDR = 0x68;
const float RHO = 1.225f;
const float G_DK = 9.82f;

// Tidsindstillinger
const uint32_t DT = 20;
const uint32_t RELEASE = 3000;
const uint32_t END_MS = 10000;
const int N = END_MS / DT;
const int TRIALS = 10;

// Foreloebige taerskelvaerdier
const float DIP = 0.50f;
const float IMPACT = 2.40f;
const float STILL = 35.0f;
Adafruit_BMP280 bmp;
bool bmpOK = false;

// DATASTRUKTUR
struct Sample {
  uint32_t t;
  float a;
  float w;
  float p;
  bool satA;
  bool satW;
};
Sample data[N];
int n = 0;
int trial = 0;
char series = 0;
bool rawOutput = true;

// I2C SCANNING

void scanI2C() {
  Serial.println("# Scanner I2C-enheder...");
  int devices = 0;
  for (uint8_t address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.print("# Fundet I2C-enhed: 0x");
      if (address < 16) Serial.print("0");
      Serial.println(address, HEX);
      devices++;
    }
  }
  if (devices == 0) {
    Serial.println("# Ingen I2C-enheder fundet.");
  }
  Serial.print("# Antal fundne enheder: ");
  Serial.println(devices);
}

int readRegister(uint8_t address, uint8_t reg) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(address, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

void checkBMPid(uint8_t address) {
  int id = readRegister(address, 0xD0);
  Serial.print("# BMP-adresse 0x");
  Serial.print(address, HEX);
  Serial.print(" - Chip-ID: ");
  if (id < 0) {
    Serial.println("INTET SVAR");
  } else {
    Serial.print("0x");
    Serial.println(id, HEX);
    if (id == 0x58) {
      Serial.println("# Chip-ID svarer til BMP280.");
    }
    if (id == 0x60) {
      Serial.println("# Chip-ID svarer til BME280.");
    }
  }
}

bool startBMP() {
  Serial.println("# Initialiserer BMP280...");
  checkBMPid(0x76);
  checkBMPid(0x77);
  for (int attempt = 1; attempt <= 5; attempt++) {
    Serial.print("# BMP280 opstartsforsoeg ");
    Serial.print(attempt);
    Serial.println("/5");
    bool found = false;
    if (bmp.begin(0x76)) {
      Serial.println("# BMP280 fundet paa 0x76.");
      found = true;
    } else if (bmp.begin(0x77)) {
      Serial.println("# BMP280 fundet paa 0x77.");
      found = true;
    }
    if (found) {
      bmp.setSampling(
        Adafruit_BMP280::MODE_NORMAL,
        Adafruit_BMP280::SAMPLING_X2,
        Adafruit_BMP280::SAMPLING_X16,
        Adafruit_BMP280::FILTER_X16,
        Adafruit_BMP280::STANDBY_MS_1
      );
      delay(500);
      float pressure = bmp.readPressure();
      if (isfinite(pressure) &&
          pressure >= 80000.0f &&
          pressure <= 115000.0f) {
        Serial.print("# BMP280 tryk: ");
        Serial.print(pressure, 2);
        Serial.println(" Pa");
        Serial.println("# BMP280 fungerer.");
        return true;
      }
      Serial.println("# Ugyldig trykmaaling.");
    }
    delay(500);
  }
  Serial.println("# FEJL: BMP280 kunne ikke initialiseres.");
  scanI2C();
  Serial.println("# Acc og gyro kan stadig maales.");
  Serial.println("# DeltaZ vil vaere NA.");
  return false;
}

// KOMMUNIKATION MED MPU9250

bool writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

int16_t readWord() {
  uint16_t hi = (uint8_t)Wire.read();
  uint16_t lo = (uint8_t)Wire.read();
  return (int16_t)((hi << 8) | lo);
}

bool nearLimit(int16_t v) {
  return v >= 32760 || v <= -32760;
}

// AFLAESNING AF MPU9250

bool readIMU(Sample &s) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)MPU_ADDR, (uint8_t)14) != 14) return false;
  int16_t ax = readWord();
  int16_t ay = readWord();
  int16_t az = readWord();
  readWord(); // Temperatur
  int16_t gx = readWord();
  int16_t gy = readWord();
  int16_t gz = readWord();

  // Accelerometer +/-16 g
  float x = ax / 2048.0f;
  float y = ay / 2048.0f;
  float z = az / 2048.0f;
  s.a = sqrtf(x*x + y*y + z*z);

  // Gyroskop +/-2000 grader/s
  x = gx / 16.4f;
  y = gy / 16.4f;
  z = gz / 16.4f;
  s.w = sqrtf(x*x + y*y + z*z);

  // Kontrol af maetning pr. akse
  s.satA = nearLimit(ax) || nearLimit(ay) || nearLimit(az);
  s.satW = nearLimit(gx) || nearLimit(gy) || nearLimit(gz);
  return true;
}

const char* seriesName() {
  switch (series) {
    case 'f':
      return "Fald";
    case 'r':
      return "Stationaer";
    default:
      return "Ukendt";
  }
}

void menu() {
  Serial.println("# -----------------------");
  Serial.println("# VAELG FORSOEGSSERIE");
  Serial.println("# f = Fald");
  Serial.println("# r = Stationaer reference");
  Serial.println("# s = Start naeste forsoeg");
  Serial.println("# x = Raadata til/fra");
  Serial.println("# h = Kolonneoverskrifter");
  Serial.println("# b = Genstart BMP280");
  Serial.println("# i = Scan I2C");
  Serial.println("# q = Afslut serie");
  Serial.println("# -----------------------");
}

void header() {
  Serial.println(
    "Type;Serie;Nr;Ref_ms;"
    "MinAcc_g;DipSamples_050;"
    "MaxAcc_g;ImpactRun_240;"
    "MaxGyro_dps;"
    "Pfoer_Pa;Pefter_Pa;DeltaZ_m;"
    "PostMaxGyro_dps;PostMeanGyro_dps;"
    "RoAndel_35;"
    "Npre;Ndip;NpostP;NpostGyro;Ntotal;"
    "IMUfejl;Trykfejl;"
    "SatAcc;SatGyro;MaxGap_ms;Status"
  );
}

// DATAOPSAMLING

void capture() {
  // Genforsoeg BMP280 inden ny maaling
  if (!bmpOK) {
    Serial.println("# Forsoeger at genstarte BMP280.");
    bmpOK = startBMP();
  }
  n = 0;
  Serial.println("# Hold helt stille. SLIP NU kommer om 3 sekunder.");
  uint32_t start = millis();
  uint32_t next = 0;
  bool signal = false;
  bool pressureFailed = false;
  while (millis() - start < END_MS && n < N) {
    uint32_t t = millis() - start;
    if (!signal && t >= RELEASE) {
      if (series == 'r') {
        Serial.println("# FORTSAET I RO");
      } else {
        Serial.println("# SLIP NU");
      }
      signal = true;
    }
    if (t < next) {
      delay(1);
      continue;
    }
    Sample &s = data[n++];
    s.t = millis() - start;
    s.a = NAN;
    s.w = NAN;
    s.p = NAN;
    s.satA = false;
    s.satW = false;

    // Accelerometer og gyroskop
    readIMU(s);

    // Barometer
    if (bmpOK) {
      s.p = bmp.readPressure();
      if (!isfinite(s.p) || s.p < 80000.0f || s.p > 115000.0f) {
        s.p = NAN;
        pressureFailed = true;
      }
    }

    // Spring eventuelt mistede tidspladser over
    next = (s.t / DT + 1) * DT;
  }
  Serial.println("# MAALING FAERDIG. Du maa nu flytte opstillingen.");

  // Geninitialisering foretages foerst
  // inden naeste forsoeg, saa sampling
  // ikke forstyrres under faldet.
  if (pressureFailed) {
    bmpOK = false;
    Serial.println("# ADVARSEL: Ugyldige trykmaalinger.");
  }
}

void field(float v, int decimals) {
  Serial.print(';');
  if (isfinite(v)) {
    Serial.print(v, decimals);
  } else {
    Serial.print("NA");
  }
}

void number(long v) {
  Serial.print(';');
  Serial.print(v);
}

// ANALYSE AF MAALINGER

void analyze() {
  int peak = -1;
  int badI = 0;
  int badP = 0;
  int satA = 0;
  int satW = 0;
  uint32_t gap = 0;

  // Find maksimal acceleration
  // og kontroller datakvaliteten
  for (int i = 0; i < n; i++) {
    Sample &s = data[i];
    if (!isfinite(s.a) || !isfinite(s.w)) badI++;
    if (!isfinite(s.p)) badP++;
    satA += s.satA;
    satW += s.satW;
    if (i && s.t - data[i-1].t > gap) gap = s.t - data[i-1].t;

    // Find stoerste acceleration inden
    // for 2,5 sekunder efter SLIP NU.
    if (s.t >= RELEASE &&
        s.t < RELEASE + 2500 &&
        isfinite(s.a) &&
        (peak < 0 || s.a > data[peak].a)) {
      peak = i;
    }
  }

  // Referencetidspunkt
  long ref = series == 'r' ? RELEASE : (peak < 0 ? RELEASE : data[peak].t);
  float minA = INFINITY;
  float maxA = -INFINITY;
  float maxW = -INFINITY;
  float postMax = -INFINITY;
  double preP = 0;
  double postP = 0;
  double postW = 0;
  int nPre = 0;
  int nPostP = 0;
  int nPostW = 0;
  int nDip = 0;
  int nPreA = 0;
  int still = 0;
  int run = 0;
  int longest = 0;
  long lastImpact = -1000;
  for (int i = 0; i < n; i++) {
    Sample &s = data[i];
    long t = (long)s.t - ref;

    // TRYK FOER FALD
    if (t >= -2000 && t < -1500 && isfinite(s.p)) {
      preP += s.p;
      nPre++;
    }

    // ACCELERATIONSDYK FOER NEDSLAG
    if (t >= -1000 && t < 0 && isfinite(s.a)) {
      nPreA++;
      if (s.a < minA) minA = s.a;
      if (s.a < DIP) nDip++;
    }

    // MAKSIMAL ACCELERATION OG ROTATION
    if (t >= -1000 && t <= 500) {
      if (isfinite(s.a) && s.a > maxA) maxA = s.a;
      if (isfinite(s.w) && s.w > maxW) maxW = s.w;
      if (isfinite(s.a) && s.a >= IMPACT) {
        if (lastImpact >= 0 &&
            (long)s.t - lastImpact <= 30) {
          run++;
        } else {
          run = 1;
        }
        lastImpact = s.t;
        if (run > longest) longest = run;
      } else {
        run = 0;
      }
    }

    // STABILISERING OG EFTERMAALING
    // 1,5 til 3,5 sekunder efter nedslag
    if (t >= 1500 && t < 3500) {
      if (isfinite(s.p)) {
        postP += s.p;
        nPostP++;
      }
      if (isfinite(s.w)) {
        postW += s.w;
        nPostW++;
        if (s.w < STILL) still++;
        if (s.w > postMax) postMax = s.w;
      }
    }
  }
  float before = nPre ? preP / nPre : NAN;
  float after = nPostP ? postP / nPostP : NAN;
  float deltaZ = (after - before) / (RHO * G_DK);
  Serial.print("RES;");
  Serial.print(seriesName());
  number(trial);
  number(ref);
  field(minA, 3);
  number(nDip);
  field(maxA, 3);
  number(longest);
  field(maxW, 2);
  field(before, 2);
  field(after, 2);
  field(deltaZ, 3);
  field(postMax, 2);
  field(nPostW
        ? postW / nPostW
        : NAN, 2);
  field(nPostW
        ? (float)still / nPostW
        : NAN, 3);
  number(nPre);
  number(nPreA);
  number(nPostP);
  number(nPostW);
  number(n);
  number(badI);
  number(badP);
  number(satA);
  number(satW);
  number(gap);

  // KONTROL AF DATAKVALITET
  Serial.print(';');
  if ((peak < 0 && series != 'r') ||
      nPre < 24 ||
      nPreA < 48 ||
      nPostP < 95 ||
      nPostW < 95 ||
      badI ||
      badP ||
      gap > 30 ||
      n < 490) {
    Serial.println("KONTROLLER_DATA");
  } else if (satA || satW) {
    Serial.println("MULIG_MAETNING");
  } else {
    Serial.println("OK");
  }
  if (rawOutput) {
    Serial.println("# RAW;Serie;Nr;Tid_ms;Rel_ref_ms;" "Acc_g;Gyro_dps;Tryk_Pa;SatAcc;SatGyro");
    for (int i = 0; i < n; i++) {
      Sample &s = data[i];
      Serial.print("RAW;");
      Serial.print(seriesName());
      number(trial);
      number(s.t);
      number((long)s.t - ref);
      field(s.a, 4);
      field(s.w, 3);
      field(s.p, 2);
      number(s.satA);
      number(s.satW);
      Serial.println();
    }
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}
  Wire.begin();

  // Lavere I2C-hastighed for mere
  // stabil kommunikation.
  Wire.setClock(100000);
  delay(500);
  scanI2C();
  if (!writeReg(0x6B, 0x01)) {
    Serial.println("# FEJL MPU9250 paa 0x68");
    while (true) delay(100);
  }
  delay(100);

  // MPU9250:
  // 0x1A = Gyroskopfilter
  // 0x1D = Accelerometerfilter
  // 0x1B = Gyroskopets maaleomraade
  // 0x1C = Accelerometerets maaleomraade
  if (!writeReg(0x1A, 0x04) ||
      !writeReg(0x1D, 0x04) ||
      !writeReg(0x1B, 0x18) ||
      !writeReg(0x1C, 0x18)) {
    Serial.println("# FEJL MPU konfiguration.");
    while (true) delay(100);
  }
  Serial.println("# MPU9250 fungerer.");
  bmpOK = startBMP();
  Serial.println("# Accelerometer: +/-16 g");
  Serial.println("# Gyroskop: +/-2000 deg/s");
  Serial.println("# Samplingfrekvens: 50 Hz");
  Serial.println("# I2C-hastighed: 100 kHz");
  Serial.println("# Stabilisering 180 sekunder. Hold opstillingen stille.");
  for (int i = 180; i > 0; i--) {
    if (i % 30 == 0 || i <= 5) {
      Serial.print("# Resterende sekunder: ");
      Serial.println(i);
    }
    delay(1000);
  }
  Serial.println("# Stabilisering faerdig.");
  while (Serial.available()) Serial.read();
  menu();
  header();
}

void loop() {
  if (!Serial.available()) return;
  char c = tolower((unsigned char)Serial.read());
  if (c == '\r' || c == '\n' || c == ' ') return;
  if (c == 'h') {
    header();
    return;
  }
  if (c == 'i') {
    scanI2C();
    checkBMPid(0x76);
    checkBMPid(0x77);
    return;
  }
  if (c == 'b') {
    bmpOK = startBMP();
    return;
  }
  if (c == 'x') {
    rawOutput = !rawOutput;
    Serial.println(rawOutput ? "# RAW til" : "# RAW fra");
    return;
  }
  if (c == 'q') {
    series = 0;
    trial = 0;
    menu();
    return;
  }
  if (c == 'f' || c == 'r') {
    if (series && trial < TRIALS) {
      Serial.println("# Afslut aktiv serie med q foer ny serie.");
      return;
    }
    series = c;
    trial = 0;
    Serial.println("# Ny serie. Placer opstilling og skriv s.");
    return;
  }
  if (c != 's') {
    menu();
    return;
  }
  if (!series || trial >= TRIALS) {
    Serial.println("# Vaelg en ny serie foerst.");
    return;
  }
  trial++;
  Serial.print("# Forsoeg ");
  Serial.print(trial);
  Serial.println("/10");
  capture();
  analyze();
  while (Serial.available()) Serial.read();
  if (trial == TRIALS) {
    Serial.println("# SERIE FAERDIG. Vaelg naeste serie.");
    menu();
  } else {
    Serial.println("# Placer i startposition. Skriv s naar klar.");
  }
}
