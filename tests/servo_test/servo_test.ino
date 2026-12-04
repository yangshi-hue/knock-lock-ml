// Step 3: record a rhythm of taps and print the gaps between them.

const int PIEZO_PIN = A0;       // knock sensor
const int TAP_BTN = 22;         // backup tap button
const int BUZZER = 7;

const int KNOCK_THRESHOLD = 150;           // piezo reading that counts as a knock (0-1023)
const unsigned long TAP_LOCKOUT_MS = 100;  // ignore the sensor for 100 ms after a tap
const unsigned long END_TIMEOUT_MS = 1500; // the rhythm ends after 1.5 s without a tap
const int MAX_TAPS = 6;                    // the most taps we record per rhythm

unsigned long tapTimes[MAX_TAPS];  // the time of each tap, in ms
int tapCount = 0;                  // how many taps we have so far

// Returns true once per tap, from the piezo or the button.
bool tapDetected() {
  static unsigned long lastTap = 0;   // time of the previous tap
  static int lastBtn = HIGH;          // previous button state
  unsigned long now = millis();
  bool tap = false;

  // Piezo: a strong enough reading, and the lockout time has passed.
  if (analogRead(PIEZO_PIN) > KNOCK_THRESHOLD && now - lastTap > TAP_LOCKOUT_MS) {
    tap = true;
  }

  // Button: only at the moment it goes from released to pressed.
  int btn = digitalRead(TAP_BTN);
  if (btn == LOW && lastBtn == HIGH && now - lastTap > TAP_LOCKOUT_MS) {
    tap = true;
  }
  lastBtn = btn;

  if (tap) lastTap = now;
  return tap;
}

// Prints the gaps (ms) and the ratios of a finished rhythm.
void printRhythm() {
  int gapCount = tapCount - 1;
  unsigned long totalMs = tapTimes[tapCount - 1] - tapTimes[0];

  Serial.print("Taps: ");
  Serial.println(tapCount);

  Serial.print("Gaps (ms): ");
  for (int i = 0; i < gapCount; i++) {
    Serial.print(tapTimes[i + 1] - tapTimes[i]);
    Serial.print("  ");
  }
  Serial.println();

  // Ratio = this gap divided by the total time, so a slow and a fast
  // version of the same rhythm give about the same numbers.
  Serial.print("Ratios:    ");
  for (int i = 0; i < gapCount; i++) {
    Serial.print((float)(tapTimes[i + 1] - tapTimes[i]) / totalMs, 2);
    Serial.print("  ");
  }
  Serial.println();
  Serial.println("---");
}

void setup() {
  Serial.begin(9600);
  pinMode(TAP_BTN, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  Serial.println("Tap a rhythm. It ends after 1.5 s of silence.");
}

void loop() {
  unsigned long now = millis();

  // Record a new tap.
  if (tapDetected()) {
    if (tapCount < MAX_TAPS) {
      tapTimes[tapCount] = now;
      tapCount++;
      tone(BUZZER, 1000, 40);   // short beep as feedback
      Serial.print("tap ");
      Serial.println(tapCount);
    }
  }

  // Finish the rhythm when no tap has come for END_TIMEOUT_MS.
  if (tapCount > 0 && now - tapTimes[tapCount - 1] > END_TIMEOUT_MS) {
    if (tapCount < 2) {
      Serial.println("Too short: need at least 2 taps.");
    } else {
      printRhythm();
    }
    tapCount = 0;   // get ready for the next rhythm
  }
}