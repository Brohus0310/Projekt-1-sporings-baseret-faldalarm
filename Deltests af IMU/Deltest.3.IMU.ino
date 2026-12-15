
#include <Wire.h>
#include <Adafruit_BMP280.h>
#include <math.h>

Adafruit_BMP280 bmp;

const byte MPU_ADDR = 0x68;
const int N = 500;
const int DT = 20;

// Stabilisering ved opstart
const unsigned long START_DELAY = 10000;

// ---------- Taerskelvaerdier ----------

const float DIP = 0.50;
const float IMPACT = 2.40;
const float ROTATION = 150.0;
const float HEIGHT = 0.55;
const float STILL = 10.0;

// ---------- Vaegtning ----------

const int W_DIP = 20;
const int W_IMPACT = 30;
const int W_ROTATION = 15;
const int W_HEIGHT = 25;
const int W_STILL = 10;

const int SCORE_LIMIT = 75;

// ---------- Data og statistik ----------

float acc[N], gyro[N], pressure[N];
unsigned long tid[N];

int forsog = 0;
int registrerede = 0, falske = 0;
int korrekte = 0, fejl = 0;

int imuFejl = 0, trykFejl = 0;
int satAcc = 0, satGyro = 0;

// ---------- Sensorfunktioner ----------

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

  if (Wire.requestFrom(MPU_ADDR, (byte)1) != 1)
    return -1;

  return Wire.read();
}

bool checkMPU() {
  int a = readReg(0x1C);
  int g = readReg(0x1B);

  return a >= 0 && g >= 0 &&
         (a & 0x18) == 0x18 &&
         (g & 0x18) == 0x18 &&
         readReg(0x6B) == 0x01 &&
         readReg(0x1A) == 0x04 &&
         readReg(0x1D) == 0x04;
}

bool startMPU() {
  if (!writeReg(0x6B, 0x01)) return false;

  delay(100);

  return writeReg(0x1A, 0x04) &&
         writeReg(0x1D, 0x04) &&
         writeReg(0x1B, 0x18) &&
         writeReg(0x1C, 0x18) &&
         checkMPU();
}

int16_t readWord() {
  uint8_t hi = Wire.read();
  uint8_t lo = Wire.read();

  return (int16_t)(((uint16_t)hi << 8) | lo);
}

bool maettet(int16_t v) {
  return v >= 32760 || v <= -32760;
}

void readIMU(int i) {
  acc[i] = gyro[i] = NAN;

  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);

  if (Wire.endTransmission(false) ||
      Wire.requestFrom(MPU_ADDR, (byte)14) != 14) {
    imuFejl++;
    return;
  }

  int16_t ax = readWord();
  int16_t ay = readWord();
  int16_t az = readWord();

  readWord(); // Temperatur

  int16_t gx = readWord();
  int16_t gy = readWord();
  int16_t gz = readWord();

  // Accelerometer +/-16 g

  acc[i] = sqrt((float)ax * ax +
                (float)ay * ay +
                (float)az * az) / 2048.0;

  // Gyroskop +/-2000 grader/s

  gyro[i] = sqrt((float)gx * gx +
                 (float)gy * gy +
                 (float)gz * gz) / 16.4;

  if (maettet(ax) || maettet(ay) || maettet(az))
    satAcc++;

  if (maettet(gx) || maettet(gy) || maettet(gz))
    satGyro++;
}

bool startBMP() {
  if (!bmp.begin(0x76) && !bmp.begin(0x77))
    return false;

  bmp.setSampling(
    Adafruit_BMP280::MODE_NORMAL,
    Adafruit_BMP280::SAMPLING_X2,
    Adafruit_BMP280::SAMPLING_X16,
    Adafruit_BMP280::FILTER_X16,
    Adafruit_BMP280::STANDBY_MS_1
  );

  Wire.setClock(100000);
  delay(500);

  float p = bmp.readPressure();

  return isfinite(p) && p > 80000 && p < 115000;
}

// ---------- Udskriv datakontrol ----------

void kontrol(const char* navn, int antal, int krav) {

  Serial.print(navn);
  Serial.print(": ");
  Serial.print(antal);
  Serial.print(" (krav >= ");
  Serial.print(krav);
  Serial.print(") - ");
  Serial.println(antal >= krav ? "OK" : "FEJL");
}

// ---------- Analyse ----------

void analyse(bool forventetFald) {

  int ref = -1, run = 0;

  // Find foerste nedslag med mindst
  // 2 sammenhaengende maalinger >= 2,40 g.

  for (int i = 100; i < 325; i++) {

    if (tid[i] - tid[i-1] > 30)
      run = 0;

    if (isfinite(acc[i]) && acc[i] >= IMPACT)
      run++;
    else
      run = 0;

    if (run >= 2) {
      ref = i - 1;
      break;
    }
  }

  bool kImpact = ref >= 0;

  // Diagnostisk reference uden nedslag

  if (!kImpact) ref = 300;

  long tRef = tid[ref];

  float minAcc = INFINITY;
  float maxAcc = 0;
  float maxGyro = 0;

  double pFoer = 0;
  double pEfter = 0;

  int dyk = 0, ro = 0;
  int nFoer = 0, nEfter = 0, nGyro = 0;
  int nDyk = 0, nMotion = 0;

  unsigned long maxGap = 0;

  for (int i = 0; i < N; i++) {

    long t = (long)tid[i];
    long rel = t - tRef;

    if (i > 0 && tid[i] - tid[i-1] > maxGap)
      maxGap = tid[i] - tid[i-1];

    // Tryk foer fald

    bool foer = kImpact
      ? (rel >= -2000 && rel < -1000)
      : (t >= 2000 && t < 3000);

    // Accelerationsdyk

    bool dykVindue = kImpact
      ? (rel >= -1000 && rel < 0)
      : (t >= 3000 && t < 6000);

    // Acceleration og rotation

    bool motion = kImpact
      ? (rel >= -1000 && rel < 500)
      : (t >= 3000 && t < 6000);

    if (foer && isfinite(pressure[i])) {
      pFoer += pressure[i];
      nFoer++;
    }

    if (dykVindue && isfinite(acc[i])) {
      nDyk++;

      if (acc[i] < DIP) dyk++;
      if (acc[i] < minAcc) minAcc = acc[i];
    }

    if (motion && isfinite(acc[i]) &&
                  isfinite(gyro[i])) {

      nMotion++;

      if (acc[i] > maxAcc) maxAcc = acc[i];
      if (gyro[i] > maxGyro) maxGyro = gyro[i];
    }

    // Stabilisering i 1,5 sekunder
    // Derefter evaluering i 2 sekunder

    if (rel >= 1500 && rel < 3500) {

      if (isfinite(pressure[i])) {
        pEfter += pressure[i];
        nEfter++;
      }

      if (isfinite(gyro[i])) {
        nGyro++;

        if (gyro[i] < STILL)
          ro++;
      }
    }
  }

  // ---------- Gennemsnit af lufttryk ----------

  pFoer = nFoer ? pFoer / nFoer : NAN;
  pEfter = nEfter ? pEfter / nEfter : NAN;

  float deltaZ = (pEfter - pFoer) / (1.225 * 9.82);

  float roAndel = nGyro
    ? (float)ro / nGyro
    : NAN;

  // ---------- Faldkriterier ----------

  bool kDip = dyk >= 3;
  bool kRotation = maxGyro >= ROTATION;
  bool kHeight = deltaZ >= HEIGHT;
  bool kStill = roAndel >= 0.75;

  // ---------- Vaegtet faldscore ----------

  int score = kDip * W_DIP +
              kImpact * W_IMPACT +
              kRotation * W_ROTATION +
              kHeight * W_HEIGHT +
              kStill * W_STILL;

  // ---------- Datakvalitet ----------

  bool mpuOK = checkMPU();

  // NYT: Mindst 90 % gyldige maalinger

  int kravDyk = kImpact ? 45 : 135;
  int kravMotion = kImpact ? 68 : 135;

  bool gyldig = mpuOK &&
                nFoer >= 45 &&
                nEfter >= 90 &&
                nGyro >= 90 &&
                nDyk >= kravDyk &&
                nMotion >= kravMotion &&
                maxGap <= 30 &&
                (kImpact || imuFejl == 0);

  // ---------- Fejldiagnostik ----------

  Serial.println("\n--- DATAKVALITET ---");

  Serial.print("MPU-konfiguration: ");
  Serial.println(mpuOK ? "OK" : "FEJL");

  kontrol("Gyldige tryk foer", nFoer, 45);
  kontrol("Gyldige tryk efter", nEfter, 90);
  kontrol("Gyldige dykmaalinger", nDyk, kravDyk);
  kontrol("Gyldige bevaegelsesmaalinger",
          nMotion, kravMotion);
  kontrol("Gyldige stilstandsmaalinger", nGyro, 90);

  Serial.print("Maksimalt samplinginterval: ");
  Serial.print(maxGap);
  Serial.print(" ms - ");
  Serial.println(maxGap <= 30 ? "OK" : "FEJL");

  Serial.print("IMU-fejl: ");
  Serial.println(imuFejl);

  Serial.print("Trykfejl: ");
  Serial.println(trykFejl);

  Serial.print("Accelerometermaetning: ");
  Serial.println(satAcc);

  Serial.print("Gyroskopmaetning: ");
  Serial.println(satGyro);

  Serial.print("Nedslagssoegning: ");
  Serial.println(
    (kImpact || imuFejl == 0) ? "OK" : "FEJL"
  );

  Serial.print("Samlet datakvalitet: ");
  Serial.println(gyldig ? "OK" : "FEJL");

  // ---------- ENDELIG FALDREGISTRERING ----------

  bool fald = gyldig && score >= SCORE_LIMIT;

  if (!gyldig)
    fejl++;
  else if (forventetFald && fald)
    registrerede++;
  else if (!forventetFald && fald)
    falske++;
  else if (!forventetFald && !fald)
    korrekte++;

  // ---------- Resultat ----------

  Serial.println("\n--- RESULTAT ---");

  Serial.print("Min. acceleration: ");
  Serial.println(minAcc, 3);

  Serial.print("Maks. acceleration: ");
  Serial.println(maxAcc, 3);

  Serial.print("Antal accelerationsdyk: ");
  Serial.println(dyk);

  Serial.print("Maks. gyro: ");
  Serial.println(maxGyro, 2);

  Serial.print("Tryk foer: ");
  Serial.println(pFoer, 2);

  Serial.print("Tryk efter: ");
  Serial.println(pEfter, 2);

  Serial.print("Hoejdefald: ");
  Serial.println(deltaZ, 3);

  Serial.print("Stilstand (%): ");
  Serial.println(roAndel * 100, 1);

  Serial.println("----------------");

  Serial.print("Dyk: ");
  Serial.println(kDip * W_DIP);

  Serial.print("Nedslag: ");
  Serial.println(kImpact * W_IMPACT);

  Serial.print("Rotation: ");
  Serial.println(kRotation * W_ROTATION);

  Serial.print("Hoejde: ");
  Serial.println(kHeight * W_HEIGHT);

  Serial.print("Stilstand: ");
  Serial.println(kStill * W_STILL);

  Serial.print("FALDSCORE: ");
  Serial.print(score);
  Serial.println("/100");

  const char* resultat = !gyldig ? "FEJL" :
                         fald ? "FALD" : "INTET FALD";

  Serial.println(resultat);

  // ---------- Resultat til Excel ----------

  Serial.print("RES;");
  Serial.print(forsog); Serial.print(";");
  Serial.print(forventetFald ? "Fald" : "Saenkning");
  Serial.print(";");
  Serial.print(minAcc, 3); Serial.print(";");
  Serial.print(maxAcc, 3); Serial.print(";");
  Serial.print(dyk); Serial.print(";");
  Serial.print(maxGyro, 2); Serial.print(";");
  Serial.print(pFoer, 2); Serial.print(";");
  Serial.print(pEfter, 2); Serial.print(";");
  Serial.print(deltaZ, 3); Serial.print(";");
  Serial.print(roAndel * 100, 1); Serial.print(";");

  Serial.print(kDip); Serial.print(";");
  Serial.print(kImpact); Serial.print(";");
  Serial.print(kRotation); Serial.print(";");
  Serial.print(kHeight); Serial.print(";");
  Serial.print(kStill); Serial.print(";");

  Serial.print(score); Serial.print(";");
  Serial.print(resultat); Serial.print(";");
  Serial.print(imuFejl); Serial.print(";");
  Serial.print(trykFejl); Serial.print(";");
  Serial.print(satAcc); Serial.print(";");
  Serial.print(satGyro); Serial.print(";");
  Serial.print(maxGap); Serial.print(";");

  Serial.print(mpuOK); Serial.print(";");
  Serial.print(nFoer); Serial.print(";");
  Serial.print(nEfter); Serial.print(";");
  Serial.print(nDyk); Serial.print(";");
  Serial.print(nMotion); Serial.print(";");
  Serial.println(nGyro);
}

// ---------- Gennemfoer forsoeg ----------

void test() {

  if (!checkMPU() && !startMPU()) {
    Serial.println("MPU9250 FEJL");
    return;
  }

  float p = bmp.readPressure();

  if (!isfinite(p) || p < 80000 || p > 115000) {

    if (!startBMP()) {
      Serial.println("BMP280 FEJL");
      return;
    }

    Serial.println("Stabilisering...");
    delay(START_DELAY);
  }

  forsog++;

  bool forventetFald = forsog <= 10;

  imuFejl = trykFejl = satAcc = satGyro = 0;

  Serial.print("\nForsoeg ");
  Serial.print(forsog);
  Serial.println("/20");

  Serial.println("Hold stille i 3 sekunder.");
  Serial.flush();

  unsigned long start = millis();

  // 500 maalinger ved 50 Hz

  for (int i = 0; i < N; i++) {

    while (millis() - start < (unsigned long)i * DT)
      delay(1);

    tid[i] = millis() - start;

    if (i == 150)
      Serial.println(forventetFald
        ? "SLIP NU" : "SAENK NU");

    if (i == 300 && !forventetFald)
      Serial.println("SAENKNING FAERDIG - HOLD STILLE");

    readIMU(i);

    pressure[i] = bmp.readPressure();

    if (!isfinite(pressure[i]) ||
        pressure[i] < 80000 ||
        pressure[i] > 115000) {

      pressure[i] = NAN;
      trykFejl++;
    }
  }

  analyse(forventetFald);

  if (forsog == 10)
    Serial.println("\nFAERDIG MED FALD. Nu 10 saenkninger.");

  if (forsog == 20) {

    Serial.println("\n--- SAMLEDE RESULTATER ---");

    Serial.print("Registrerede fald: ");
    Serial.print(registrerede);
    Serial.println("/10");

    Serial.print("Detektionsrate: ");
    Serial.print(registrerede * 10);
    Serial.println(" %");

    Serial.print("Falske alarmer: ");
    Serial.print(falske);
    Serial.println("/10");

    Serial.print("Korrekt frasorterede: ");
    Serial.print(korrekte);
    Serial.println("/10");

    Serial.print("Tekniske fejl: ");
    Serial.println(fejl);

  } else {

    Serial.println("Skriv s for naeste forsoeg.");
  }
}

// ---------- Setup ----------

void setup() {

  Serial.begin(115200);

  Wire.begin();
  Wire.setClock(100000);

  delay(500);

  if (!startMPU() || !startBMP()) {

    Serial.println("Sensorfejl. Kontroller forbindelser.");

    while (true)
      delay(1000);
  }

  Serial.println("MPU9250 og BMP280 fungerer.");
  Serial.println("Accelerometer: +/-16 g");
  Serial.println("Gyroskop: +/-2000 grader/s");
  Serial.println("Samplingfrekvens: 50 Hz");

  Serial.print("Stabilisering i ");
  Serial.print(START_DELAY / 1000);
  Serial.println(" sekunder.");

  delay(START_DELAY);

  Serial.println(
    "Type;Nr;Serie;MinAcc;MaxAcc;AntalDyk;"
    "MaxGyro;Pfoer;Pefter;DeltaZ;Ro_pct;"
    "K_dyk;K_nedslag;K_rotation;K_hoejde;K_ro;"
    "Score;Resultat;IMUfejl;Trykfejl;"
    "SatAcc;SatGyro;MaxGap_ms;"
    "MPU_OK;Nfoer;Nefter;Ndyk;Nmotion;Nro"
  );

  Serial.println("KLAR. Skriv s for foerste fald.");
}

// ---------- Loop ----------

void loop() {

  if (Serial.available()) {

    if (Serial.read() == 's' && forsog < 20)
      test();
  }
}
