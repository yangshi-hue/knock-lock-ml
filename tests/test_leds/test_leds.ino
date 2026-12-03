// Test sketch: lights the green, red and yellow LEDs one after another.

void setup() {
  pinMode(4, OUTPUT);   // D4 is the green LED
  pinMode(5, OUTPUT);   // D5 is the red LED
  pinMode(6, OUTPUT);   // D6 is the yellow LED
}

void loop() {
  digitalWrite(4, HIGH);  // green on
  delay(300);             // wait 0.3 seconds
  digitalWrite(4, LOW);   // green off

  digitalWrite(5, HIGH);  // red on
  delay(300);
  digitalWrite(5, LOW);   // red off

  digitalWrite(6, HIGH);  // yellow on
  delay(300);
  digitalWrite(6, LOW);   // yellow off
}