\# Knock Lock: A Smart Lock That Learns Knock Rhythms



Embedded systems project written in C (Arduino IDE), simulated in Cirkit Designer on an Arduino Mega 2560.



Status: work in progress.



\## Idea

A piezo knock sensor records the rhythm of knocks. A small machine learning classifier (k-nearest neighbors, written in C) recognizes learned rhythms and rejects unknown ones. An ultrasonic sensor detects that a person is nearby.



\## Parts (simulation)

| Part | Arduino Mega pin |

|---|---|

| Piezo knock sensor | A0 |

| Tap button (backup) | D22 |

| Mode button | D23 |

| Ultrasonic HC-SR04 | TRIG D30, ECHO D31 |

| Servo (9g) | D9 |

| Green, red, yellow LEDs | D4, D5, D6 |

| Buzzer | D7 |



\## Wiring

!\[Wiring](docs/wiring.png)

