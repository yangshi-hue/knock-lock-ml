\# Knock Lock: A Smart Lock That Learns Knock Rhythms



Embedded systems project written in C, simulated in Cirkit Designer on an Arduino Mega 2560.



\## Idea

A piezo knock sensor records the rhythm of taps. A small machine learning classifier (k-nearest neighbors, written in C) will recognize learned rhythms and reject unknown ones. An ultrasonic sensor detects that a person is nearby, and a servo acts as the lock.



\## Progress

\- \[x] Circuit wired and every part tested (LEDs, buttons, buzzer, ultrasonic sensor, servo, piezo)

\- \[x] Tap rhythm capture: gaps between taps, converted to ratios so slow and fast versions of a rhythm match

\- \[ ] Training mode (store example rhythms)

\- \[ ] k-NN classifier and reject rule

\- \[ ] Ultrasonic wake-up and state machine

\- \[ ] Evaluation: accuracy compared with a tap-count baseline



\## Parts and pins (Arduino Mega 2560)

| Part | Pin |

|---|---|

| Piezo disc knock sensor | A0 |

| Tap button (backup) | D22 |

| Mode button | D23 |

| Ultrasonic HC-SR04 | TRIG D30, ECHO D31 |

| Servo (9g) | D9 |

| Green, red, yellow LEDs | D4, D5, D6 |

| Buzzer | D7 |



\## Wiring

!\[Wiring](docs/wiring.png)



\## Rhythm capture output

!\[Serial output](docs/serial\_rhythm\_capture.png)



\## Files

\- `KnockLock/KnockLock.ino`: the main sketch

\- `tests/`: small sketches that test each part on its own

