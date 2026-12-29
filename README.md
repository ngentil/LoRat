# LoRat: temperature against everything else

Made by two real boards, a TX and an RX, and updated about once a day. Slow mode, 20 dBm, gain 60, built-in antennas, both indoors unless someone moves them. The laptop beside the TX writes a row about every 30 seconds. These are measurements, not a finished test: what they mean is still being worked out.

- **Temperature** is the chip's own sensor. It reads warmer than the room, and it isn't the crystal's temperature.
- **Frequency gap** is the RX's signal against the TX's, as the TX measures it. It can't say which of the two moved.
- **Clarity** is an SNR score out of 128.

## By RX temperature

| RX chip | Readings | TX chip | Frequency gap | Lowest to highest | Clarity at TX | Clarity at RX | Locked |
|---|---|---|---|---|---|---|---|
| 43 °C | 2 | 52.0 °C | 20.7 kHz | 20.6 to 20.8 | 126 | 128 | 100% |
| 46 °C | 12 | 52.4 °C | 20.0 kHz | 19.7 to 20.1 | 125 | 128 | 100% |
| 47 °C | 4 | 52.0 °C | 19.7 kHz | 19.2 to 20.1 | 126 | 128 | 100% |
| 49 °C | 2 | 52.3 °C | 19.1 kHz | 19.0 to 19.2 | 127 | 128 | 100% |

Only readings taken within a minute of the RX sending its temperature are counted.

- **RX temperature against the gap:** a correlation of -0.89 (1 or -1 is a perfect match, 0 is none), and -270 Hz per °C.
- **TX temperature against the gap:** a correlation of 0.17 (1 or -1 is a perfect match, 0 is none), and 47 Hz per °C.

## Day by day

| Day | Readings | RX chip | Frequency gap | Answers read | Tries missed | Drops |
|---|---|---|---|---|---|---|
| 1 | 29 | 43 to 49 °C | 19.0 to 21.5 kHz | 37 | 0 | 0 |

## Everything against everything

Every pair that rises and falls together, both over the whole log and from one 10 minutes to the next. With this many pairs, some will match by luck, and a match doesn't show that one causes the other.

Nothing yet: it needs at least two hours of readings.

What LoRat is, and how it works: [the main page](https://github.com/ngentil/LoRat).
