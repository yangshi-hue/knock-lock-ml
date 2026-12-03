// Test sketch for the piezo, both buttons and the buzzer.

const int PIEZO_PIN = A0;      // knock sensor (analog input)
const int TAP_BTN = 22;        // tap button
const int MODE_BTN = 23;       // mode button
const int BUZZER = 7;          // buzzer
const int LED_GREEN = 4;
const int LED_RED = 5;
const int LED_YELLOW = 6;

// A reading above this counts as a knock (scale 0-1023, a 2 V tap is about 410).
const int KNOCK_THRESHOLD = 150;

// After one knock, ignore the sensor for 80 ms, so one tap is not counted several times.
const unsigned long KNOCK_LOCKOUT_MS = 80;

unsigned long lastKnockTime = 0;   // when the last knock happened
int lastTap = HIGH;                // previous state of the tap button
int lastMode = HIGH;               // previous state of the mode button

void setup() {
  Serial.begin(9600);
  pinMode(TAP_BTN, INPUT_PULLUP);  // button reads LOW when pressed
  pinMode(MODE_BTN, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  Serial.println("Piezo, buttons and buzzer test ready");
}

void loop() {
  unsigned long now = millis();
  int value = analogRead(PIEZO_PIN);

  // A knock: the reading is above the threshold and the lockout time has passed.
  if (value > KNOCK_THRESHOLD && now - lastKnockTime > KNOCK_LOCKOUT_MS) {
    lastKnockTime = now;
    Serial.print("KNOCK  value=");
    Serial.println(value);
    digitalWrite(LED_GREEN, HIGH);   // green LED on
    tone(BUZZER, 1000, 60);          // 1000 Hz beep for 60 ms
  }
  // Turn the green LED off 150 ms after the last knock.
  if (now - lastKnockTime > 150) {
    digitalWrite(LED_GREEN, LOW);
  }

  // Tap button: print once per press. The red LED follows the button.
  int tap = digitalRead(TAP_BTN);
  if (tap == LOW && lastTap == HIGH) {
    Serial.println("TAP button pressed");
  }
  digitalWrite(LED_RED, tap == LOW ? HIGH : LOW);
  lastTap = tap;

  // Mode button: same idea, with the yellow LED.
  int mode = digitalRead(MODE_BTN);
  if (mode == LOW && lastMode == HIGH) {
    Serial.println("MODE button pressed");
  }
  digitalWrite(LED_YELLOW, mode == LOW ? HIGH : LOW);
  lastMode = mode;
}