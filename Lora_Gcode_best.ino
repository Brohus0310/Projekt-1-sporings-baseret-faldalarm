#include <SPI.h>
#include <LoRa.h>

const int csPin = 10;     // D10 -> CS
const int resetPin = 9;   // D9  -> RST
const int irqPin = 2;     // D2  -> G0 / DIO0

#define LORA_FREQ 433E6

int packetCounter = 0;
long rssiSum = 0;
float snrSum = 0.0;
String activeDist = "";

void setup() {
  Serial.begin(115200);
  while (!Serial);

  LoRa.setPins(csPin, resetPin, irqPin);

  if (!LoRa.begin(LORA_FREQ)) {
    Serial.println("Fejl: Kunne ikke initialisere LoRa. Tjek kabling.");
    while (1);
  }

  // --- SKAL MATCHE SENDEREN ---
  LoRa.setTxPower(20);
  LoRa.setSpreadingFactor(12);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(8);
  LoRa.setPreambleLength(12);
  LoRa.enableCrc();

  Serial.println("--- LoRa Modtager: MAKSIMAL RÆKKEVIDDE (SF12 / CR 4/8) ---");
  Serial.println("Lytter passivt (ingen retursvar)...\n");
  Serial.println("Distance | Pakke | RSSI (dBm) | SNR (dB) | Modtaget rådata");
  Serial.println("----------------------------------------------------------");
}

void loop() {
  int packetSize = LoRa.parsePacket();
  if (packetSize) {
    String incoming = "";
    while (LoRa.available()) {
      incoming += (char)LoRa.read();
    }

    int rssi = LoRa.packetRssi();
    float snr = LoRa.packetSnr();

    if (incoming.startsWith("DATA,")) {
      int firstComma = incoming.indexOf(',');
      int secondComma = incoming.indexOf(',', firstComma + 1);

      String dist = incoming.substring(firstComma + 1, secondComma);
      String pktNr = incoming.substring(secondComma + 1);

      if (dist != activeDist) {
        activeDist = dist;
        packetCounter = 0;
        rssiSum = 0;
        snrSum = 0.0;
      }

      packetCounter++;
      rssiSum += rssi;
      snrSum += snr;

      Serial.print(dist); Serial.print("\t | ");
      Serial.print(pktNr); Serial.print("\t | ");
      Serial.print(rssi); Serial.print(" dBm\t | ");
      Serial.print(snr, 1); Serial.print(" dB\t | ");
      Serial.println(incoming);

      if (packetCounter == 10) {
        Serial.println("----------------------------------------------------------");
        Serial.print("10 pakker gennemført for "); Serial.print(dist); Serial.println(":");
        Serial.print("  Gns. RSSI: "); Serial.print(rssiSum / 10); Serial.println(" dBm");
        Serial.print("  Gns. SNR : "); Serial.print(snrSum / 10.0, 1); Serial.println(" dB");
        Serial.println("----------------------------------------------------------\n");
      }
    }
  }
}
