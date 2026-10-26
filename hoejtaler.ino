const int speakerPin = 9;

const unsigned int frequencyHz = 520;
const unsigned long beepDurationMs = 300;
const unsigned long pauseDurationMs = 1000;

void setup() {
  pinMode(speakerPin, OUTPUT);
  digitalWrite(speakerPin, LOW);
}

void loop() {
  // Firkantbølge på 520 Hz i 0,3 sekund.
  tone(speakerPin, frequencyHz);
  delay(beepDurationMs);

  // Stilhed i 1 sekund.
  noTone(speakerPin);
  digitalWrite(speakerPin, LOW);
  delay(pauseDurationMs);
}