# LoRat board log: temperature, frequency and signal

Made by two real boards, a TX and an RX, and updated about once a day. Slow mode, 20 dBm, gain 60, built-in antennas, both indoors unless someone moves them. The laptop beside the TX writes a row about every 30 seconds. These are measurements, not a finished test: what they mean is still being worked out.

- **Temperature** is the chip's own sensor. It reads warmer than the room, and it isn't the crystal's temperature.
- **Frequency gap** is the RX's signal against the TX's, as the TX measures it. It can't say which of the two moved.
- **Clarity** is an SNR score out of 128.

## By RX temperature

| RX chip | Readings | TX chip | Frequency gap | Lowest to highest | Clarity at TX | Clarity at RX | Locked |
|---|---|---|---|---|---|---|---|
| 43 °C | 2 | 52.0 °C | 20.7 kHz | 20.6 to 20.8 | 126 | 128 | 100% |
| 44 °C | 2 | 52.2 °C | 20.1 kHz | 19.9 to 20.4 | 126 | 128 | 100% |
| 45 °C | 6 | 51.6 °C | 19.9 kHz | 19.5 to 20.1 | 126 | 128 | 100% |
| 46 °C | 24 | 51.7 °C | 19.9 kHz | 19.5 to 20.1 | 126 | 128 | 100% |
| 47 °C | 18 | 51.9 °C | 19.6 kHz | 19.0 to 20.1 | 126 | 128 | 100% |
| 48 °C | 16 | 52.2 °C | 19.4 kHz | 19.0 to 19.9 | 126 | 128 | 100% |
| 49 °C | 18 | 52.0 °C | 19.3 kHz | 19.0 to 19.9 | 126 | 128 | 100% |
| 50 °C | 6 | 51.6 °C | 19.1 kHz | 19.0 to 19.2 | 127 | 128 | 100% |
| 52 °C | 2 | 50.7 °C | 19.3 kHz | 19.2 to 19.5 | 127 | 128 | 100% |
| 54 °C | 2 | 52.0 °C | 19.1 kHz | 19.0 to 19.2 | 124 | 128 | 100% |

Only readings taken within a minute of the RX sending its temperature are counted.

- **RX temperature against the gap:** a correlation of -0.73 (1 or -1 is a perfect match, 0 is none), and -150 Hz per °C.
- **TX temperature against the gap:** a correlation of 0.23 (1 or -1 is a perfect match, 0 is none), and 62 Hz per °C.

## Day by day

| Day | Readings | RX chip | Frequency gap | Answers read | Tries missed | Drops |
|---|---|---|---|---|---|---|
| 1 | 157 | 43 to 54 °C | 19.0 to 21.5 kHz | 200 | 3 | 0 |

## What changes together

Every pair that rises and falls together, both over the whole log and from one 10 minutes to the next. With this many pairs, some will match by luck, and a match doesn't show that one causes the other.

Nothing yet: it needs at least two hours of readings.

What LoRat is, and how it works: [the main page](https://github.com/ngentil/LoRat).
