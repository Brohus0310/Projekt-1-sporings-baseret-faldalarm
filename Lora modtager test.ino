#include <SPI.h>
#include <LoRa.h>

// Pin-forbindelser jf. hardware-tabel
const int csPin = 10;     // D10 -> CS
const int resetPin = 9;   // D9  -> RST
const int irqPin = 2;     // D2  -> G0 / DIO0

#define LORA_FREQ 433E6   // 433 MHz (17,3 cm antenne)
const int NUM_TESTS = 10;

void setup() {
  Serial.begin(115200);
  while (!Serial);

  LoRa.setPins(csPin, resetPin, irqPin);

  if (!LoRa.begin(LORA_FREQ)) {
    Serial.println("Fejl: Kunne ikke initialisere LoRa. Tjek kabling.");
    while (1);
  }

  // --- INDSTILLINGER FOR MAKSIMAL RÆKKEVIDDE ---
  LoRa.setTxPower(20);             // 20 dBm (100 mW)
  LoRa.setSpreadingFactor(12);     // SF12 (håndterer automatisk Low Data Rate Optimization)
  LoRa.setSignalBandwidth(125E3);  // 125 kHz båndbredde
  LoRa.setCodingRate4(8);          // CR 4/8 - Højeste redundans / fejlkorrektion
  LoRa.setPreambleLength(12);      // 12 symboler for sikker synkronisering
  LoRa.enableCrc();                // Sikrer dataintegritet

  Serial.println("--- LoRa Sender: MAKSIMAL RÆKKEVIDDE (SF12 / CR 4/8) ---");
  printMenu();
}

void printMenu() {
  Serial.println("\nVælg testdistance via Serial Monitor:");
  Serial.println(" 1 : 500m måling  (10 pakker)");
  Serial.println(" 2 : 1000m måling (10 pakker)");
  Serial.println(" 3 : 2000m måling (10 pakker)");
}

void loop() {
  if (Serial.available() > 0) {
    char input = Serial.read();
    String dist = "";

    if (input == '1') dist = "500m";
    else if (input == '2') dist = "1000m";
    else if (input == '3') dist = "2000m";

    if (dist != "") {
      runMaxRangeTest(dist);
      printMenu();
    }
  }
}

void runMaxRangeTest(String dist) {
  Serial.println("\n========================================================");
  Serial.print("Udsender 10 pakker ved maksimal rækkevidde for: "); Serial.println(dist);
  Serial.println("Pakke | Distance | Time-on-Air (ms) | Status");
  Serial.println("--------------------------------------------------------");

  long totalTxTime = 0;

  for (int i = 1; i <= NUM_TESTS; i++) {
    String payload = "DATA," + dist + "," + String(i);

    unsigned long txStart = millis();

    LoRa.beginPacket();
    LoRa.print(payload);
    LoRa.endPacket();

    unsigned long txDuration = millis() - txStart;
    totalTxTime += txDuration;

    Serial.print("  "); Serial.print(i);
    Serial.print("\t| "); Serial.print(dist);
    Serial.print("\t | "); Serial.print(txDuration);
    Serial.println(" ms\t\t| Sendt");

    delay(1500); // Pause mellem pakker
  }

  Serial.println("--------------------------------------------------------");
  Serial.print("Gennemsnitlig sendetid pr. pakke: ");
  Serial.print(totalTxTime / NUM_TESTS);
  Serial.println(" ms");
  Serial.println("========================================================\n");
}
