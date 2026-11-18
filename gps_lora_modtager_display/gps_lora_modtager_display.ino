#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// =============================================
// LORA MODTAGER + 20x4 DISPLAY (Arduino Nano Matter)
// Viser modtaget breddegrad og laengdegrad
// =============================================

// LoRa-pins
#define LORA_CS    10
#define LORA_RST    9
#define LORA_DIO0   2

// Radio-indstillinger (SKAL vaere identiske med senderen)
const long FREQUENCY = 433175000L;

LiquidCrystal_I2C lcd(0x3F, 20, 4);

unsigned long packetCount = 0;

// Skriver en linje paa displayet og fylder ud med mellemrum
// saa gammel tekst bliver overskrevet.
void printLine(int row, const char *text) {
  char line[21];
  snprintf(line, sizeof(line), "%-20s", text);
  lcd.setCursor(0, row);
  lcd.print(line);
}

void configureRadio() {
  LoRa.setPins(LORA_CS, LORA_RST, LORA_DIO0);

  if (!LoRa.begin(FREQUENCY)) {
    Serial.println("ERROR: LoRa initialization failed");
    printLine(0, "LoRa fejl!");
    printLine(1, "Tjek kabling");
    while (true) {
      delay(1000);
    }
  }

  LoRa.setSpreadingFactor(12);
  LoRa.setSignalBandwidth(62500);
  LoRa.setCodingRate4(8);
  LoRa.setPreambleLength(12);
  LoRa.setSyncWord(0x12);
  LoRa.enableCrc();
}

void setup() {
  Serial.begin(115200);

  lcd.init();
  lcd.backlight();
  printLine(0, "GPS modtager");
  printLine(1, "Venter paa signal...");

  configureRadio();

  Serial.println("LoRa modtager klar");
}

void loop() {
  int packetSize = LoRa.parsePacket();
  if (packetSize <= 0) {
    return;
  }

  // Aflaes signalkvalitet foer naeste pakke
  int rssi = LoRa.packetRssi();
  float snr = LoRa.packetSnr();

  char buffer[40];
  int n = 0;
  while (LoRa.available()) {
    char c = (char)LoRa.read();
    if (n < (int)sizeof(buffer) - 1) {
      buffer[n++] = c;
    }
  }
  buffer[n] = '\0';

  // Forventet format: "lat,lon"
  char *comma = strchr(buffer, ',');
  if (comma == NULL) {
    Serial.print("Ignoreret pakke: ");
    Serial.println(buffer);
    return;
  }

  *comma = '\0';
  const char *latStr = buffer;
  const char *lonStr = comma + 1;

  packetCount++;

  Serial.print("Modtaget #");
  Serial.print(packetCount);
  Serial.print(" Lat: ");
  Serial.print(latStr);
  Serial.print(" Lon: ");
  Serial.print(lonStr);
  Serial.print(" RSSI: ");
  Serial.print(rssi);
  Serial.print(" SNR: ");
  Serial.println(snr, 1);

  // Vis paa displayet
  char line[21];

  snprintf(line, sizeof(line), "Position #%lu", packetCount);
  printLine(0, line);

  snprintf(line, sizeof(line), "Lat: %s", latStr);
  printLine(1, line);

  snprintf(line, sizeof(line), "Lon: %s", lonStr);
  printLine(2, line);

  char snrStr[10];
  dtostrf(snr, 1, 1, snrStr);
  snprintf(line, sizeof(line), "RSSI:%d SNR:%s", rssi, snrStr);
  printLine(3, line);
}
