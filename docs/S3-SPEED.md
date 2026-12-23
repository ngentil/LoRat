# Can an ESP32-S3 keep up?

**Status: estimate, 23 December 2026.** Real code, run on an emulated S3. Not measured on a board.

## The answer

**Reading bytes: yes. Listening all day for "listen up": not yet.** On a plain S3 the listening comes to about 130 to 145% of what both cores can do. It needs to be about a third cheaper.

| Job | Share of both cores | With catching the samples |
|---|---|---|
| Catching the raw radio samples | 59% | |
| Working out the first-byte patterns ahead of time | 6% | |
| **Listening**, plain C | 79% | **144%** |
| Listening, with Espressif's own FFT | 67% | **133%** |
| The same, trying half the start times | 36% | **101%** |
| **The first byte**, 10,240 patterns | 31% | **90%** |
| Each byte after, 512 patterns | 32% | **91%** |

We guessed the 10,240 patterns would be the hard part. That was wrong. They're only looked at for one symbol, in one known place. The listening never stops, and has to try 19 frequencies at 4 start times in every pip.

## How it was worked out

1. **The receiver is real code:** [`receiver/rx.c`](../receiver/rx.c), plain C. It has to find messages by itself, with nothing telling it when one starts or how far off the crystals are.
2. **It works on simulated sound.** Out of 2,400 messages, it never read one wrong. It heard no false listen-ups in 50 minutes of noise. Full numbers: [`results/receiver.json`](../results/receiver.json).
3. **It was built with Espressif's S3 compiler and run in their emulator,** which counts instructions ([`receiver/bench`](../receiver/bench)).
4. **Instructions were turned into time** using code with published S3 timings. That gave 1.0 to 1.5 cycles for each instruction. The table uses 1.5, the cautious end.
5. **Catching the samples** is 59% of both cores, as [esp32-sdr-trx](https://github.com/jochenhammes/esp32-sdr-trx) measured on a real S3.

| Messages read right, out of 200 | 3 dB | 4 dB | 5 dB |
|---|---|---|---|
| 1 byte | 144 | 191 | 200 |
| 6 bytes | 102 | 187 | 199 |

That's close to the [protocol's](PROTOCOL.md) own simulation, and this one had to do its own searching.

## Ways to make it fit

- **Use the chip's vector unit** for the listening. It does 8 or 16 sums at once, and our code doesn't use it yet. The same trick took esp32-sdr-trx's sample catching from 159% to 59%. This is the best bet.
- **Try half the start times.** Costs a bit over 1 dB: 99 in 100 listen-ups heard at 4 dB instead of 3 dB. Not enough on its own.
- **A radio chip that catches its own samples,** such as the LR2021. The S3 would then be at about 85% with the code as it is, or 74% with Espressif's FFT.

## What could still change it

- **Heat.** This assumes the crystals stay within 2 kHz once a board has learned the difference. That's less than 1 part in a million, and an outdoor board may drift much further between a cold night and a hot day. Searching wider costs more.
- **Memory.** Catching samples uses about half the S3's fast memory. The first-byte patterns need about 2 MB of extra memory (PSRAM). How fast that can be read is assumed, not measured.
- **The emulator doesn't know about waiting for memory.** A real board is the final word.

## Run it

```
python -m sim.receiver                                  # the receiver on simulated sound
receiver/bench/run.sh > counts.txt                      # needs Espressif's compiler and emulator
python -m receiver.speed counts.txt
```
