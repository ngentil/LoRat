# Bench tests

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../../README.md).

Tests on real boards, one page each: what we're testing, what we expect, how to do it, and what happened. **None have been run yet.**

- What we expect gets written down before the test, and stays as it was written.
- Every run goes up, including the ones that didn't work.
- Each page lists the boards, versions, settings and distances, so you can do the same test.
- If we change how a test is done, we say so and start it again.

Raw numbers go in `results/`, named after the test. No real keys, places or names.

## Try it yourself

Pick a test, do it on your own boards, and fill in its `template.csv` from the `results/` folder. Then [send it in](https://github.com/ngentil/LoRat/issues/new?template=experiment-result.yml), whether it matches ours or not. We'll list it on the test's page next to ours, with credit.

## List

| No. | Question | Status |
|---|---|---|
| - | [Simulation](../../results/results.json): can it work on paper? | Done, on a computer only |
| 1 | [How strong a tone can a plain ESP32-S3 send?](01-tone-power.md) | Written up, not run |
| 2 | Can an S3 pick out the tones by itself, in real time? | Not written yet. [An estimate](../S3-SPEED.md) says it just fits |
| 3 | Does only the right key, command and time set it off? | Not written yet |
| 4 | Does it reach further than ESP-NOW and LoRa from the same spot? | Not written yet |
