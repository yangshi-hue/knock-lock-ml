// Step 6: k-NN rhythm lock with preloaded rhythms. The MODE button retrains.

const int PIEZO_PIN = A0;       // knock sensor
const int TAP_BTN = 22;         // backup tap button
const int MODE_BTN = 23;        // press to retrain the rhythms
const int BUZZER = 7;
const int LED_GREEN = 4;
const int LED_RED = 5;
const int LED_YELLOW = 6;

const int KNOCK_THRESHOLD = 150;           // piezo reading that counts as a knock
const unsigned long TAP_LOCKOUT_MS = 100;  // ignore the sensor for 100 ms after a tap
const unsigned long END_TIMEOUT_MS = 2500; // the rhythm ends after 2.5 s of silence
const int MAX_TAPS = 6;                    // the most taps per rhythm
const int MAX_GAPS = MAX_TAPS - 1;
const int MIN_TAPS = 3;                    // fewer taps carry no information
const int TRAIN_TAPS = 4;                  // every training example has exactly 4 taps

const int NUM_CLASSES = 2;                 // rhythm A and rhythm B
const int EXAMPLES_PER_CLASS = 3;
const int NUM_EXAMPLES = NUM_CLASSES * EXAMPLES_PER_CLASS;

const int K = 3;                           // how many neighbors vote
const float REJECT_DISTANCE = 0.30;        // farther than this means unknown
const float NO_MATCH = 999.0;              // distance when the tap counts differ
const float CONSISTENCY_LIMIT = 0.30;      // examples of one rhythm must be this close to its first
const float SEPARATION_LIMIT = 0.30;       // different rhythms must be at least this far apart

unsigned long tapTimes[MAX_TAPS];   // time of each tap in the current rhythm
int tapCount = 0;

float curRatios[MAX_GAPS];          // ratios of the rhythm just tapped
int curGaps = 0;

// The training data, preloaded from your good training run.
// Rhythm A = tap tap (pause) tap tap. Rhythm B = tap tap tap (pause) tap.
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
bool trained = true;                             // true = lock mode, false = training mode

float bestDist = NO_MATCH;                       // distance to the nearest example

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

void promptNext() {
  Serial.print("Record example ");
  Serial.print(slot % EXAMPLES_PER_CLASS + 1);
  Serial.print(" of 3 for rhythm ");
  Serial.println(labelName(slot / EXAMPLES_PER_CLASS));
}

// Lights an LED briefly (only used after a rhythm has ended).
void flash(int pin) {
  digitalWrite(pin, HIGH);
  delay(200);
  digitalWrite(pin, LOW);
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

// Lock mode: classify the rhythm just tapped and show the result.
void recognise() {
  computeRatios();
  Serial.print("Ratios: ");
  for (int i = 0; i < curGaps; i++) {
    Serial.print(curRatios[i], 2);
    Serial.print("  ");
  }
  Serial.println();

  int result = classify();
  if (result < 0) {
    Serial.println("UNKNOWN rhythm: rejected");
    tone(BUZZER, 300, 400);        // low warning beep
    flash(LED_RED);
  } else {
    Serial.print("RECOGNIZED rhythm ");
    Serial.print(labelName(result));
    Serial.print(" (nearest distance ");
    Serial.print(bestDist, 2);
    Serial.println(")");
    flash(LED_GREEN);
  }
  Serial.println("---");
}

// Switches to training mode and starts again from the first example.
void startTraining() {
  trained = false;
  slot = 0;
  tapCount = 0;
  digitalWrite(LED_YELLOW, HIGH);   // yellow on = training mode
  Serial.println("TRAINING MODE. Record all 6 examples, 4 taps each.");
  Serial.println("A = tap tap (pause) tap tap.  B = tap tap tap (pause) tap.");
  promptNext();
}

void setup() {
  Serial.begin(9600);
  pinMode(TAP_BTN, INPUT_PULLUP);
  pinMode(MODE_BTN, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);

  Serial.println("LOCK MODE with preloaded rhythms.");
  printTable();
  Serial.println("Tap a rhythm to test it. Press MODE (D23) to retrain.");
  Serial.println("---");
}

void loop() {
  // The MODE button starts retraining (only from lock mode, between rhythms).
  if (trained && tapCount == 0 && modePressed()) {
    startTraining();
    return;
  }

  if (!captureRhythm()) return;     // keep waiting until a rhythm has ended

  if (tapCount < MIN_TAPS) {
    Serial.println("Too short: use at least 3 taps.");
    flash(LED_RED);
  } else if (!trained && tapCount != TRAIN_TAPS) {
    Serial.print("Training needs exactly ");
    Serial.print(TRAIN_TAPS);
    Serial.print(" taps, you tapped ");
    Serial.println(tapCount);
    flash(LED_RED);
  } else if (!trained) {
    if (validExample()) {
      storeRhythm();                // a good example: save it
      slot++;
      flash(LED_GREEN);
      if (slot == NUM_EXAMPLES) {
        trained = true;
        digitalWrite(LED_YELLOW, LOW);
        printTable();
        Serial.println("Training complete. LOCK MODE: tap a rhythm to test it.");
        Serial.println("---");
      } else {
        promptNext();
      }
    } else {
      flash(LED_RED);               // a bad example: ask again
      promptNext();
    }
  } else {
    recognise();                    // lock mode: classify the rhythm
  }
  tapCount = 0;                     // get ready for the next rhythm
}