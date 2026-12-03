// Test sketch: measures the distance in cm and prints it on the Serial Monitor.

const int TRIG_PIN = 30;   // trigger pin: the Arduino sends a pulse here
const int ECHO_PIN = 31;   // echo pin: the sensor answers here

void setup() {
  Serial.begin(9600);            // start the Serial Monitor
  pinMode(TRIG_PIN, OUTPUT);     // we send a pulse out on this pin
  pinMode(ECHO_PIN, INPUT);      // we read the answer on this pin
  Serial.println("Distance test ready");
}

void loop() {
  // Send a short 10 microsecond pulse to start a measurement.
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // Measure how long the echo pulse stays HIGH, in microseconds.
  // The last number is a time limit (30 ms), so it does not wait forever.
  long duration = pulseIn(ECHO_PIN, HIGH, 30000);

  if (duration == 0) {
    Serial.println("No echo");   // nothing came back
  } else {
    // Sound travels about 0.0343 cm per microsecond. The pulse went out and back, so divide by 2.
    float distanceCm = duration * 0.0343 / 2;
    Serial.print("Distance: ");
    Serial.print(distanceCm);
    Serial.println(" cm");
  }

  delay(300);   // wait 0.3 seconds between measurements
}