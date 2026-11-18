#include <SPI.h>
#include <LoRa.h>
#include <TinyGPS++.h>

// =============================================
// GPS -> LORA SENDER (Arduino Nano Matter)
// Sender breddegrad og laengdegrad fra GPS'en
// =============================================

// LoRa-pins
#define LORA_CS    10
#define LORA_RST    9
#define LORA_DIO0   2

// Radio-indstillinger (SKAL vaere identiske med modtageren)
const long FREQUENCY = 433175000L;

// Hvor ofte der sendes en position (ms).
// SF12 / 62,5 kHz giver lang sendetid, saa lad ikke dette vaere for lavt.
const unsigned long SEND_INTERVAL_MS = 10000UL;

TinyGPSPlus gps;

unsigned long lastSend = 0;
unsigned long packetNo = 0;

void configureRadio() {
  LoRa.setPins(LORA_CS, LORA_RST, LORA_DIO0);

  if (!LoRa.begin(FREQUENCY)) {
    Serial.println("Fejl: Kunne ikke initialisere LoRa. Tjek kabling.");
    while (true) {
      delay(1000);
    }
  }

  LoRa.setTxPower(20);
  LoRa.setSpreadingFactor(12);
  LoRa.setSignalBandwidth(62500);
  LoRa.setCodingRate4(8);
  LoRa.setPreambleLength(12);
  LoRa.setSyncWord(0x12);
  LoRa.enableCrc();
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);   // GPS

  configureRadio();

  Serial.println("GPS -> LoRa sender klar");
  Serial.println("Venter paa GPS-fix...");
}

void loop() {
  // Laes GPS-data
  while (Serial1.available()) {
    gps.encode(Serial1.read());
  }

  if (millis() - lastSend < SEND_INTERVAL_MS) {
    return;
  }

  // Send kun hvis GPS'en har et gyldigt fix
  if (!gps.location.isValid()) {
    Serial.println("Intet GPS-fix endnu...");
    lastSend = millis();
    return;
  }

  // Byg payload: "lat,lon" med 6 decimaler
  char payload[40];
  char latStr[16];
  char lonStr[16];

  dtostrf(gps.location.lat(), 1, 6, latStr);
  dtostrf(gps.location.lng(), 1, 6, lonStr);
  snprintf(payload, sizeof(payload), "%s,%s", latStr, lonStr);

  LoRa.beginPacket();
  LoRa.print(payload);
  LoRa.endPacket();   // blokerer indtil pakken er sendt

  packetNo++;
  Serial.print("Sendt #");
  Serial.print(packetNo);
  Serial.print(": ");
  Serial.println(payload);

  lastSend = millis();
}
