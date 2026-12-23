# Can an ESP32-S3 keep up?

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

**Status: estimate, 23 December 2026.** Real code, run on an emulated S3. Not measured on a board.

## The aim: 69% of each core

A core that's 100% busy on paper runs late as soon as anything goes wrong. So the aim is **no more than 69% of either core**, at its busiest.

The number comes from real-time computing. In 1973 Liu and Layland worked out how full one core can be, with many repeating jobs and the most frequent one always going first, while still **guaranteeing** that none runs late. The answer is the natural log of 2, about 69% ([paper](https://doi.org/10.1145/321738.321743)). Plenty of systems run fine above it. It's a cautious aim, not a cliff.

## Where it is now

| At its busiest | Work shared evenly by both cores | All of LoRat's work on the first core | The version before, on the first core |
|---|---|---|---|
| **Listening** for "listen up", all day long | 72% | 84% | 99% |
| **The first byte** | 72% | 85% | 116% |
| **Each byte after** | 68% | 76% | 82% |

- **It now fits on the first core alone,** with 15% to spare. Before, the first byte didn't.
- **It isn't at 69% yet.** Listening and the first byte are about 3 points over, even shared evenly.
- Catching the raw radio samples takes 59% of each core before LoRat does anything. That leaves 10 points for LoRat. It uses 13.

"The version before" already counts the [SHA unit](SHA-SPEED.md).

## What changed

| Change | What it does |
|---|---|
| Small steps | Working out a byte's 512 patterns took about 10 ms in one go. The radio needs the core back about every 1 ms, so on a board it would have stopped after the first byte. Now it's 3 patterns at a time, while the byte comes in |
| Check 20 pips first | Every pattern is checked on its first 20 pips, and only the best 1 in 25 or so on all 64. Every pattern gets the same test, so luck is no likelier to pass |
| Stop when it's sure | A strong signal is found early, starting from the likeliest message number, and the rest of the 10,240 are skipped |
| Add up the last 40 pips first | When listening, the 24 before them are only fetched if those look right |
| Smaller scores | They fit in a byte, so 16 are added at once. The pass marks were worked out again, exactly, so false alarms are no likelier |
| More vector code | Resampling, copying, loudness and ranking |
| First-byte tables made while listening | They used to need the radio to stop |

**What it cost in hearing: nothing we could measure.** The same 1,400 simulated messages went through the old and the new version. Whole messages read right: 1,136 before, 1,139 after. None read wrong. No false listen-ups in 50 minutes of noise.

It also needs about 15 KB less fast memory.

## How it was worked out

1. **The receiver is real code:** [`receiver/rx.c`](../receiver/rx.c), with the heavy parts in [`receiver/s3.S`](../receiver/s3.S). It has to find messages by itself, with nothing telling it when one starts or how far off the crystals are.
2. **It works on simulated sound.** Full numbers: [`results/receiver.json`](../results/receiver.json).
3. **It was built with Espressif's S3 compiler and run in their emulator,** which counts instructions ([`receiver/bench`](../receiver/bench)). The vector code gave exactly the same answers there as the plain C that a PC runs.
4. **Instructions were turned into time** using code with published S3 timings. That gave 1.0 to 1.5 cycles for each instruction. The table uses 1.5, the cautious end.
5. **Catching the samples** is 59%, as [esp32-sdr-trx](https://github.com/jochenhammes/esp32-sdr-trx) measured on a real S3. Its worst moments were 62%.

| Messages read right, out of 200 | 3 dB | 4 dB | 5 dB |
|---|---|---|---|
| 1 byte | 138 | 193 | 200 |
| 6 bytes | 102 | 186 | 199 |

## What could still change it

- **The two halves have never run together.** The sample catching is someone else's code. They found that vector code on the second core could upset the catching, and don't know why. That's a good reason to keep LoRat's work on the first core until a board says otherwise.
- **The emulator doesn't know about waiting for memory.** A real board is the final word. How fast the extra memory (PSRAM) reads is assumed, on the slow side.
- **The emulator's clock** sometimes skips a million ticks at once. The bench leaves that reading out and says how many there were.
- **Heat.** It searches about 3.5 kHz either side. That's 1.4 parts in a million, and an outdoor board may drift further between a cold night and a hot day.

## Room left to save

- **Catching samples, 59%.** It's the biggest piece by far, and it hasn't been touched.
- **Two looks a pip instead of four** when listening. It would save about 5 points and cost some range, so it's the last resort.

## Run it

```
python -m sim.receiver                                  # the receiver on simulated sound
receiver/bench/run.sh > counts.txt                      # needs Espressif's compiler and emulator
python -m receiver.speed counts.txt
```
