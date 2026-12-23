# What the S3's SHA unit saves

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

**Status: estimate, 23 December 2026.** Counted on an emulated S3. Not measured on a board. The receiver has been made faster since, so the loads here are the old ones: [the newest are here](S3-SPEED.md).

Every pattern of tones takes four rounds of SHA-256. The S3 has a unit that does those in hardware, and [the first speed estimate](S3-SPEED.md) didn't use it.

| Share of both cores | Plain code | With the SHA unit |
|---|---|---|
| Listening | 84% | **79%** |
| The first byte | 92% | **87%** |
| Each byte after | 94% | **70%** |

The busiest moment moves from the later bytes to the first byte. That one is mostly adding up patterns and reading them out of PSRAM, so the SHA unit can't help it much.

## The two cores aren't equally busy

The table above is both cores added together. That only fits if the work can be shared evenly. Catching samples is: 59% of each core. If all of LoRat's own work sits on the first core, it looks like this, with the SHA unit:

| | First core | Second core |
|---|---|---|
| Listening | 99% | 59% |
| The first byte | **116%** | 59% |
| Each byte after | 82% | 59% |

Over 100% means it falls behind: about 22 ms by the end of the first byte. So either some of the work moves to the second core, or about 22 ms of samples have to be stored while it catches up. This is still an estimate.

## The simple way is enough

| | Instructions a pattern | Cycles a pattern, with the unit's time |
|---|---|---|
| Plain code, as now | 19,136 | about 28,700 |
| Swap `sha_block` for the unit, change nothing else | 1,358 | about 4,800 |
| Rewritten around the unit | 535 | about 3,600 |

The rewrite only takes one more point off the load, so it isn't worth it.

## Counted, and not counted

- **Counted by us:** the instructions, on Espressif's emulator. All 500 patterns tried came out the same as plain C, both ways.
- **Taken from others:** the unit's own time. The emulator answers at once, so it can't tell us. We used 700 cycles a block, the slow end of [an estimate of 400 to 700](https://github.com/forgesworn/heartwood-esp32/pull/162) that includes loading and saving. [Oryx's S3 benchmark](https://www.oryx-embedded.com/benchmark/espressif/crypto-esp32-s3.html) works out at about 580.
- **Not looked at:** the chip has one SHA unit. If anything else uses it at the same time, the two have to take turns.
- These are for the receiver as it was when the first estimate was made. Changes since then move the totals.

## Run it

```
receiver/bench/sha.sh > sha.txt
python -m receiver.sha_speed sha.txt
```
