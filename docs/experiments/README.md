# Experiments

LoRat's claims have to come from results anyone can check. Each test gets one page: **aim, hypothesis, method, results, conclusion.**

## Rules

1. **Guess first.** The hypothesis and the pass mark are pushed before the test is run, so the repo's history shows they weren't fitted afterwards.
2. **Say what would prove it wrong.**
3. **Publish everything:** every run, the raw numbers and the failures. A failed test keeps its page.
4. **Don't edit a hypothesis after the test starts.** If the method has to change, add a dated note saying what and why, then start again.
5. **Write it so a stranger can repeat it:** boards, versions, settings, distances.
6. **Say how sure we are.** Give the spread between runs, and what the test can't tell us.

Raw numbers go in `results/`, named after the experiment. No real keys, places or names.

## List

| No. | Question | Status |
|---|---|---|
| - | [Simulation](../../results/results.json): can it work on paper? | Done. It came before these rules, so there was no written guess |
| 1 | [How strong a tone can a plain ESP32-S3 send?](01-tone-power.md) | Hypothesis written, not run |
| 2 | Can an S3 pick out the tones by itself, in real time? | Not written yet |
| 3 | Does only the right key, command and time open it? | Not written yet |
| 4 | Does it reach further than ESP-NOW and LoRa from the same spot? | Not written yet |
