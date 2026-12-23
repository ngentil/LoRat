# Can an ESP32-S3 keep up?

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

**Status: estimate, 23 December 2026.** Real code, run on an emulated S3. Not measured on a board.

## The answer

**Yes, on paper, and it's tight.** The busiest moment is about 94% of both cores, using a cautious estimate.

| Job | Share of both cores | With everything that runs beside it |
|---|---|---|
| Catching the raw radio samples | 59% | |
| Working out the first-byte patterns ahead of time | 6% | |
| **Listening** for "listen up", all day long | 19% | **84%** |
| **The first byte**, 10,240 patterns | 27% | **92%** |
| **Each byte after**, 512 patterns | 28% | **94%** |

Listening and reading never happen at the same time.

## It didn't fit at first

We guessed the 10,240 patterns would be the hard part. That was wrong. The first version of the listening took 79%, or **144%** with everything beside it. Now it takes 19%, and it searches nearly twice as wide.

| Change | What it does |
|---|---|
| Whole numbers instead of decimals | The S3's vector unit does 8 at once |
| One FFT instead of two | Padding the sound with zeros gives the spots and the half-way points together |
| 32 frequencies scored in one go | They sit next to each other in memory, so the vector unit adds 8 at a time |
| All frequencies ranked together | 2 rankings in place of 19. A spot is ranked against 144 instead of 128, which can only make its place worse, so false listen-ups are no likelier |

**What it cost:** about 0.2 dB. At 3 dB it hears 389 of 400 listen-ups, where the first version heard 398.

## How it was worked out

1. **The receiver is real code:** [`receiver/rx.c`](../receiver/rx.c), with the heavy parts in [`receiver/s3.S`](../receiver/s3.S). It has to find messages by itself, with nothing telling it when one starts or how far off the crystals are.
2. **It works on simulated sound.** Out of 2,400 messages, it never read one wrong. It heard no false listen-ups in 50 minutes of noise. Full numbers: [`results/receiver.json`](../results/receiver.json).
3. **It was built with Espressif's S3 compiler and run in their emulator,** which counts instructions ([`receiver/bench`](../receiver/bench)). The vector code gave exactly the same answers there as the plain C that a PC runs.
4. **Instructions were turned into time** using code with published S3 timings. That gave 1.0 to 1.5 cycles for each instruction. The table uses 1.5, the cautious end.
5. **Catching the samples** is 59% of both cores, as [esp32-sdr-trx](https://github.com/jochenhammes/esp32-sdr-trx) measured on a real S3.

| Messages read right, out of 200 | 3 dB | 4 dB | 5 dB |
|---|---|---|---|
| 1 byte | 137 | 193 | 200 |
| 6 bytes | 101 | 187 | 199 |

## What could still change it

- **The two halves have never run together.** The sample catching is someone else's code. They found that vector code on the second core could upset the catching, and don't know why. We use a lot of vector code.
- **The emulator doesn't know about waiting for memory.** A real board is the final word.
- **Memory.** Catching samples uses about half the S3's fast memory, and this needs another 74 KB. The first-byte patterns need about 2 MB of extra memory (PSRAM). How fast that can be read is assumed, not measured.
- **Heat.** It now searches about 3.5 kHz either side. That's 1.4 parts in a million, and an outdoor board may drift further between a cold night and a hot day. Searching wider is much cheaper than it was, but not free.

## Room left to save

The S3 has a SHA-256 unit in hardware, and this doesn't use it yet. It would cut most of the 6%, and most of the work in "each byte after".

## Run it

```
python -m sim.receiver                                  # the receiver on simulated sound
receiver/bench/run.sh > counts.txt                      # needs Espressif's compiler and emulator
python -m receiver.speed counts.txt
```
