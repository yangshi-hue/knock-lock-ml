// Step 7: Knock Lock with a state machine, servo, ultrasonic wake-up and lockout.

#include <Servo.h>

// ---- Pins ----
const int PIEZO_PIN = A0;       // knock sensor
const int TAP_BTN = 22;         // backup tap button
const int MODE_BTN = 23;        // press to retrain the rhythms
const int BUZZER = 7;
const int LED_GREEN = 4;
const int LED_RED = 5;
const int LED_YELLOW = 6;
const int SERVO_PIN = 9;
const int TRIG_PIN = 30;        // ultrasonic trigger
const int ECHO_PIN = 31;        // ultrasonic echo

// ---- Tap capture settings ----
const int KNOCK_THRESHOLD = 150;           // piezo reading that counts as a knock
const unsigned long TAP_LOCKOUT_MS = 100;  // ignore the sensor for 100 ms after a tap
const unsigned long END_TIMEOUT_MS = 2500; // the rhythm ends after 2.5 s of silence
const int MAX_TAPS = 6;                    // the most taps per rhythm
const int MAX_GAPS = MAX_TAPS - 1;
const int MIN_TAPS = 3;                    // fewer taps carry no information
const int TRAIN_TAPS = 4;                  // every training example has exactly 4 taps

// ---- Classifier settings ----
const int NUM_CLASSES = 2;                 // rhythm A and rhythm B
const int EXAMPLES_PER_CLASS = 3;
const int NUM_EXAMPLES = NUM_CLASSES * EXAMPLES_PER_CLASS;
const int K = 3;                           // how many neighbors vote
const float REJECT_DISTANCE = 0.40;        // farther than this means unknown
const float NO_MATCH = 999.0;              // distance when the tap counts differ
const float CONSISTENCY_LIMIT = 0.30;      // examples of one rhythm must be this close to its first
const float SEPARATION_LIMIT = 0.30;       // different rhythms must be at least this far apart

// ---- Lock settings ----
const int LOCKED_ANGLE = 0;                // servo angle when locked
const int UNLOCKED_ANGLE = 90;             // servo angle when unlocked
const float WAKE_DISTANCE_CM = 50.0;       // a person closer than this wakes the lock
const float SLEEP_DISTANCE_CM = 70.0;      // a person farther than this has left
const unsigned long SLEEP_DELAY_MS = 5000; // go back to sleep 5 s after the person left
const unsigned long DISTANCE_CHECK_MS = 300; // measure the distance every 0.3 s
const unsigned long UNLOCK_MS = 5000;      // stay unlocked for 1 s (test only)
const int MAX_ATTEMPTS = 3;              // no lockout during the test               // wrong attempts before lockout
const unsigned long LOCKOUT_MS = 15000;    // lockout lasts 15 s (use 30000 for a longer one)

// ---- States ----
const int ST_IDLE = 0;       // nobody near
const int ST_ARMED = 1;      // person near, waiting for a rhythm
const int ST_UNLOCKED = 2;   // door open
const int ST_LOCKOUT = 3;    // too many wrong attempts
const int ST_TRAINING = 4;   // recording new examples

int state = ST_IDLE;
unsigned long stateStart = 0;        // when the current state began
unsigned long lastSeen = 0;          // when a person was last detected
unsigned long lastDistanceCheck = 0; // when we last measured the distance
int wrongAttempts = 0;

Servo lockServo;

// ---- Rhythm data ----
unsigned long tapTimes[MAX_TAPS];   // time of each tap in the current rhythm
int tapCount = 0;

float curRatios[MAX_GAPS];          // ratios of the rhythm just tapped
int curGaps = 0;

// Training data, preloaded from your good training run.
// Rhythm A = tap tap (pause) tap tap (the key). Rhythm B = tap tap tap (pause) tap.
float exRatios[NUM_EXAMPLES][MAX_GAPS] = {
  {0.06, 0.87, 0.07, 0, 0},   // A
  {0.06, 0.88, 0.06, 0, 0},   // A
  {0.10, 0.82, 0.07, 0, 0},   // A
  {0.09, 0.09, 0.82, 0, 0},   // B
  {0.16, 0.15, 0.69, 0, 0},   // B
  {0.13, 0.12, 0.75, 0, 0}    // B
};
int exGaps[NUM_EXAMPLES] = {3, 3, 3, 3, 3, 3};   // number of gaps in each example
int exLabel[NUM_EXAMPLES] = {0, 0, 0, 1, 1, 1};  // 0 = A, 1 = B
int slot = 0;                                    // which example we are recording

float bestDist = NO_MATCH;                       // distance to the nearest example

// ---- Input helpers ----

// Returns true once per tap, from the piezo or the button.
bool tapDetected() {
  static unsigned long lastTap = 0;
  static int lastBtn = HIGH;
  unsigned long now = millis();
  bool tap = false;

  if (analogRead(PIEZO_PIN) > KNOCK_THRESHOLD && now - lastTap > TAP_LOCKOUT_MS) {
    tap = true;
  }
  int btn = digitalRead(TAP_BTN);
  if (btn == LOW && lastBtn == HIGH && now - lastTap > TAP_LOCKOUT_MS) {
    tap = true;
  }
  lastBtn = btn;

  if (tap) lastTap = now;
  return tap;
}

// Returns true once each time the MODE button is pressed.
bool modePressed() {
  static int lastMode = HIGH;
  static unsigned long lastChange = 0;
  unsigned long now = millis();
  int m = digitalRead(MODE_BTN);
  bool pressed = (m == LOW && lastMode == HIGH && now - lastChange > 50);
  if (m != lastMode) lastChange = now;
  lastMode = m;
  return pressed;
}

// Measures the distance in cm. Returns -1 when there is no echo.
float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return -1;
  return duration * 0.0343 / 2;
}

// ---- Rhythm helpers ----

// Records taps. Returns true when a rhythm has just ended (2.5 s of silence).
bool captureRhythm() {
  unsigned long now = millis();

  if (tapDetected() && tapCount < MAX_TAPS) {
    tapTimes[tapCount] = now;
    tapCount++;
    tone(BUZZER, 1000, 40);
    Serial.print("tap ");
    Serial.println(tapCount);
  }

  return tapCount > 0 && now - tapTimes[tapCount - 1] > END_TIMEOUT_MS;
}

// Converts the recorded taps into ratios: each gap divided by the total time.
void computeRatios() {
  curGaps = tapCount - 1;
  unsigned long totalMs = tapTimes[tapCount - 1] - tapTimes[0];
  for (int i = 0; i < curGaps; i++) {
    curRatios[i] = (float)(tapTimes[i + 1] - tapTimes[i]) / totalMs;
  }
}

char labelName(int label) {
  return label == 0 ? 'A' : 'B';
}

// Lights an LED briefly (only used after a rhythm has ended).
void flash(int pin) {
  digitalWrite(pin, HIGH);
  delay(200);
  digitalWrite(pin, LOW);
}

// Distance between the current rhythm and stored example 'ex':
// the sum of the absolute differences of the ratios.
float rhythmDistance(int ex) {
  if (exGaps[ex] != curGaps) return NO_MATCH;   // different number of taps
  float sum = 0;
  for (int i = 0; i < curGaps; i++) {
    sum += fabs(exRatios[ex][i] - curRatios[i]);
  }
  return sum;
}

// k-NN: returns the winning class (0 or 1), or -1 if the rhythm is unknown.
int classify() {
  float dist[NUM_EXAMPLES];
  bool used[NUM_EXAMPLES];
  int votes[NUM_CLASSES];

  for (int c = 0; c < NUM_CLASSES; c++) votes[c] = 0;
  for (int e = 0; e < NUM_EXAMPLES; e++) {
    dist[e] = rhythmDistance(e);   // distance to every stored example
    used[e] = false;
  }

  bestDist = NO_MATCH;
  for (int n = 0; n < K; n++) {            // pick the K nearest, one at a time
    int nearest = -1;
    float nearestDist = NO_MATCH + 1;
    for (int e = 0; e < NUM_EXAMPLES; e++) {
      if (!used[e] && dist[e] < nearestDist) {
        nearest = e;
        nearestDist = dist[e];
      }
    }
    used[nearest] = true;
    if (n == 0) bestDist = nearestDist;    // the closest one decides the reject rule
    votes[exLabel[nearest]]++;             // this neighbor votes for its rhythm

    Serial.print("  neighbor ");
    Serial.print(n + 1);
    Serial.print(": ");
    Serial.print(labelName(exLabel[nearest]));
    Serial.print("  distance ");
    if (nearestDist >= NO_MATCH) {
      Serial.println("n/a (different number of taps)");
    } else {
      Serial.println(nearestDist, 2);
    }
  }

  if (bestDist > REJECT_DISTANCE) return -1;   // nothing is close enough

  int winner = 0;                              // the class with the most votes
  for (int c = 1; c < NUM_CLASSES; c++) {
    if (votes[c] > votes[winner]) winner = c;
  }
  return winner;
}

// ---- Training helpers ----

void promptNext() {
  Serial.print("Record example ");
  Serial.print(slot % EXAMPLES_PER_CLASS + 1);
  Serial.print(" of 3 for rhythm ");
  Serial.println(labelName(slot / EXAMPLES_PER_CLASS));
}

// Saves the rhythm just tapped as the next training example.
void storeRhythm() {
  computeRatios();
  exGaps[slot] = curGaps;
  exLabel[slot] = slot / EXAMPLES_PER_CLASS;
  for (int i = 0; i < curGaps; i++) {
    exRatios[slot][i] = curRatios[i];
  }
  Serial.print("Stored as rhythm ");
  Serial.println(labelName(exLabel[slot]));
}

void printTable() {
  Serial.println("Stored examples:");
  for (int s = 0; s < NUM_EXAMPLES; s++) {
    Serial.print(labelName(exLabel[s]));
    Serial.print(": ");
    for (int i = 0; i < exGaps[s]; i++) {
      Serial.print(exRatios[s][i], 2);
      Serial.print("  ");
    }
    Serial.println();
  }
}

// Checks whether the rhythm just tapped is a good training example.
bool validExample() {
  computeRatios();
  int cls = slot / EXAMPLES_PER_CLASS;          // which rhythm we are recording (0 = A, 1 = B)
  int firstOfClass = cls * EXAMPLES_PER_CLASS;  // index of this rhythm's first example

  // Later examples must resemble the first example of the same rhythm.
  if (slot > firstOfClass && rhythmDistance(firstOfClass) > CONSISTENCY_LIMIT) {
    Serial.println("Does not match your first example of this rhythm.");
    return false;
  }

  // Every example must be clearly different from the examples of earlier rhythms.
  for (int e = 0; e < firstOfClass; e++) {
    if (rhythmDistance(e) < SEPARATION_LIMIT) {
      Serial.println("Too similar to a different rhythm.");
      return false;
    }
  }
  return true;
}

// ---- State machine ----

// Moves to a new state and sets the LEDs and the servo to match.
void setState(int s) {
  state = s;
  stateStart = millis();

  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_YELLOW, LOW);
  lockServo.write(s == ST_UNLOCKED ? UNLOCKED_ANGLE : LOCKED_ANGLE);

  if (s == ST_IDLE) {
    Serial.println("State: IDLE (nobody near)");
  } else if (s == ST_ARMED) {
    digitalWrite(LED_YELLOW, HIGH);
    Serial.println("State: ARMED (tap your rhythm)");
  } else if (s == ST_UNLOCKED) {
    digitalWrite(LED_GREEN, HIGH);
    Serial.println("State: UNLOCKED");
  } else if (s == ST_LOCKOUT) {
    digitalWrite(LED_RED, HIGH);
    Serial.println("State: LOCKOUT");
  } else if (s == ST_TRAINING) {
    Serial.println("State: TRAINING");
  }
}

// Starts retraining from the first example.
void startTraining() {
  slot = 0;
  tapCount = 0;
  setState(ST_TRAINING);
  Serial.println("Record all 6 examples, 4 taps each.");
  Serial.println("A = tap tap (pause) tap tap.  B = tap tap tap (pause) tap.");
  promptNext();
}

// IDLE and ARMED: measure the distance and wake up or go back to sleep.
void updatePresence() {
  unsigned long now = millis();
  if (now - lastDistanceCheck < DISTANCE_CHECK_MS) return;
  lastDistanceCheck = now;

  float d = readDistanceCm();
  if (state == ST_IDLE) {
    if (d > 0 && d < WAKE_DISTANCE_CM) {
      Serial.print("Person detected at ");
      Serial.print(d, 0);
      Serial.println(" cm");
      lastSeen = now;
      setState(ST_ARMED);
    }
  } else if (state == ST_ARMED) {
    if (d > 0 && d < SLEEP_DISTANCE_CM) {
      lastSeen = now;                         // the person is still there
    } else if (now - lastSeen > SLEEP_DELAY_MS) {
      Serial.println("Person left.");
      setState(ST_IDLE);
    }
  }
}

// ARMED: classify the rhythm just tapped. Only rhythm A unlocks.
void handleRhythm() {
  computeRatios();
  Serial.print("Ratios: ");
  for (int i = 0; i < curGaps; i++) {
    Serial.print(curRatios[i], 2);
    Serial.print("  ");
  }
  Serial.println();

  int result = classify();

  if (result == 0) {                          // rhythm A: the key
    Serial.print("RECOGNIZED rhythm A (nearest distance ");
    Serial.print(bestDist, 2);
    Serial.println(")");
    wrongAttempts = 0;
    tone(BUZZER, 1500, 150);
    setState(ST_UNLOCKED);
  } else {                                    // rhythm B or unknown: a wrong attempt
    if (result == 1) {
      Serial.println("Known rhythm B, but it is not the key: rejected");
    } else {
      Serial.println("UNKNOWN rhythm: rejected");
    }
    tone(BUZZER, 300, 400);
    wrongAttempts++;
    if (wrongAttempts >= MAX_ATTEMPTS) {
      Serial.println("Too many wrong attempts.");
      setState(ST_LOCKOUT);
    } else {
      Serial.print("Wrong attempts: ");
      Serial.print(wrongAttempts);
      Serial.print(" of ");
      Serial.println(MAX_ATTEMPTS);
      flash(LED_RED);
    }
  }
  Serial.println("---");
}

void setup() {
  Serial.begin(9600);
  pinMode(TAP_BTN, INPUT_PULLUP);
  pinMode(MODE_BTN, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  lockServo.attach(SERVO_PIN);

  Serial.println("KNOCK LOCK ready.");
  printTable();
  Serial.println("Set the ultrasonic distance below 50 cm to wake the lock.");
  Serial.println("Rhythm A unlocks. MODE (D23) retrains. ---");
  setState(ST_IDLE);
}

void loop() {
  unsigned long now = millis();

  // Training: blink the yellow LED.
  if (state == ST_TRAINING) {
    digitalWrite(LED_YELLOW, (now / 300) % 2);
  }

  // IDLE and ARMED: watch for a person (not while a rhythm is being tapped).
  if ((state == ST_IDLE || state == ST_ARMED) && tapCount == 0) {
    updatePresence();
  }

  // IDLE: nobody is near, so taps are ignored.
  if (state == ST_IDLE) return;

  // UNLOCKED: lock again after UNLOCK_MS.
  if (state == ST_UNLOCKED) {
    if (now - stateStart > UNLOCK_MS) {
      Serial.println("Auto-lock.");
      lastSeen = now;
      setState(ST_ARMED);
    }
    return;
  }

  // LOCKOUT: ignore everything, beep every second, then reset after LOCKOUT_MS.
  if (state == ST_LOCKOUT) {
    static unsigned long lastBeep = 0;
    static unsigned long lastPrint = 0;
    if (now - lastBeep > 1000) {
      lastBeep = now;
      tone(BUZZER, 400, 200);
    }
    if (now - lastPrint > 5000) {
      lastPrint = now;
      Serial.print("Locked out. Seconds left: ");
      Serial.println((LOCKOUT_MS - (now - stateStart)) / 1000);
    }
    if (now - stateStart > LOCKOUT_MS) {
      wrongAttempts = 0;
      lastSeen = now;
      Serial.println("Lockout over.");
      setState(ST_ARMED);
    }
    return;
  }

  // ARMED: the MODE button starts retraining (only between rhythms).
  if (state == ST_ARMED && tapCount == 0 && modePressed()) {
    startTraining();
    return;
  }

  // ARMED and TRAINING: record taps until a rhythm has ended.
  if (!captureRhythm()) return;

  if (tapCount < MIN_TAPS) {
    Serial.println("Too short: use at least 3 taps.");
    flash(LED_RED);
  } else if (state == ST_TRAINING && tapCount != TRAIN_TAPS) {
    Serial.print("Training needs exactly ");
    Serial.print(TRAIN_TAPS);
    Serial.print(" taps, you tapped ");
    Serial.println(tapCount);
    flash(LED_RED);
  } else if (state == ST_TRAINING) {
    if (validExample()) {
      storeRhythm();
      slot++;
      flash(LED_GREEN);
      if (slot == NUM_EXAMPLES) {
        printTable();
        Serial.println("Training complete.");
        lastSeen = now;
        setState(ST_ARMED);
      } else {
        promptNext();
      }
    } else {
      flash(LED_RED);
      promptNext();
    }
  } else {
    handleRhythm();                  // ARMED: classify and decide
  }
  tapCount = 0;                      // get ready for the next rhythm
}