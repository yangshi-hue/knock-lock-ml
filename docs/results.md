\# Evaluation



Rhythm A is the key. Rhythm B is a known rhythm that is not the key. Test: fresh taps by one person, simulated in Cirkit Designer. Reject distance 0.40.



| | Knock Lock (k-NN) | Baseline: unlock any 4-tap rhythm |

|---|---|---|

| Key (A) recognized | 12 / 13 | 13 / 13 |

| B identified and rejected | 2 / 2 | 0 / 2 |

| Other rhythms rejected | 4 / 4 | 1 / 4 |

| Overall correct | 18 / 19 (95%) | 14 / 19 (74%) |



Limitations: a very small test, one person, mouse clicks instead of real knocks, 3 training examples per rhythm.

