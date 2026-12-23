# LoRat

**Low Rate Authenticated Tones.** A new radio format for one job: sending short, secure commands like "open gate", and knowing they landed.

> **Status: simulation only.** Nothing has been sent over the air. Don't use this on a real gate, door or alarm.

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. **LoRat isn't LoRa.** It isn't made, approved or supported by Semtech or the LoRa Alliance, and it has no connection with either. It doesn't use LoRa's modulation or chips, and it can't talk to LoRa devices.
>
> The name is short for **Lo**w **R**ate **A**uthenticated **T**ones. LoRa is only mentioned here to compare the two. No confusion or infringement is meant. If the name is a problem for a trademark owner, please [open an issue](https://github.com/ngentil/LoRat/issues), and we'll sort it out, including changing the name.

## The idea

A normal radio puts a command inside a message, with the protocol and the security added on top. LoRat has no message, and nothing sits on top. **The pattern of tones is the command.**

A secret key, the command and the time go into HMAC-SHA256. What comes out picks 64 spots out of 128 frequencies, and the
radio plays them one after another. The gate works out the same pattern and opens only if it hears it.

![Three patterns: the same command in two time slots, and with the wrong key](docs/img/pattern.png)

Securing the signal itself like this is called **transmission security**.

Change the time, the command or the key, and the whole pattern changes. An old recording doesn't fit any more.

**[Read the design brief (PDF, 21 pages)](docs/LoRat-design-brief.pdf)** for how it works, with pictures, and how it compares with LoRa.

## What the simulation says

![How often a weak command is heard, and how close attacks get to opening the gate](docs/img/results.png)

- **Weak signals:** 99 in 100 commands are heard at 4.5 dB per tone. On paper that's 9 dB better than fast LoRa (SF7), and
  3.5 dB short of the slowest (SF12), in 64 ms instead of over a second. LoRa is carrying a whole message in that time; LoRat
  only picks one of about ten commands here.
- **False openings:** the pass mark is set for one in 100 years. That holds for noise, interference and flooding alike.
- **Flooding:** a gate that only adds up loudness opens when someone blasts a third of the frequencies. This one ranks the
  spots by loudness instead, and without the key that's always pure luck.
- **Interference:** with a fifth of the frequencies buried under something much louder, it needs about 1 dB more signal.

It leaves out walls, echoes, antennas, real crystals and how much power the chip really puts out. Full numbers: [`results/results.json`](results/results.json).

## Sending and answering

The next piece is a full protocol with no header: sender, message number, "got it" and resends are all baked into the pattern. It carries bytes, so it can send anything, about 7 bytes a second. Commands such as "open" are names for certain bytes. Ping, signal strength, status, time, roll call and dummy messages are built in. [Read the draft](docs/PROTOCOL.md).

## The science

Every claim here should come from a test you can check or repeat. Each one is written up as aim, hypothesis, method, results and conclusion. The guess is published **before** the test is run, and failures stay up too.
See [the experiments](docs/experiments/README.md). First up: [how strong a tone can a plain ESP32-S3 send?](docs/experiments/01-tone-power.md)

**Got some boards? Repeat a test and [send us your result](https://github.com/ngentil/LoRat/issues/new?template=experiment-result.yml), whether it matches ours or not.**

## Hardware

1. **A plain ESP32-S3** at each end, 2.4 GHz, no extra radio chip.
2. **The Semtech LR2021** at 915 MHz, being looked into alongside it.

There's now firmware for the **ESP32-S3 N16R8** and an Android app, **LoRat**: a copy of Ratcomms that uses LoRat as its only link. **Neither has been tried on a board yet.** They've only been checked on a PC, on pretend boards and in an emulator. See [firmware/README.md](firmware/README.md) for what's in it, what isn't, and what can only be checked on a board.

- Installing LoRat wipes the board. Going back is done with the Ratcomms app.
- Transmitting is off at power-up, starts at low power, and stays between 2402 and 2449 MHz.
- An RX doesn't switch any output until "Let LoRat switch outputs" is turned on for it.

The steps, and what counts as a pass, are in [the plan](docs/PLAN.md).

## Run it

```
pip install -r requirements.txt
python -m pytest            # the tests
python -m sim.simulate      # the simulation, a few minutes
python -m sim.protocol      # the draft protocol, about five minutes
python -m sim.figures       # redraw the pictures
```

| Folder | What's in it |
|---|---|
| `lorat` | Reference code: the pattern, and how the gate decides |
| `sim` | The simulation and its charts |
| `receiver` | A receiver in C, and how much work it is for an S3 |
| `firmware` | Board firmware for the ESP32-S3 N16R8 (ESP-IDF 5.5, no Arduino). `make -C firmware/pc test` runs its PC tests |
| `lorat-app` | The LoRat Android app (`app.lorat`), which installs beside Ratcomms. `sh lorat-app/pctest/run.sh` runs its PC tests |
| `tests` | Tests, and `vectors.json`: patterns any other version must match exactly |
| `docs` | Design brief, plan, experiments and credits |

## Credits

LoRat stands on other people's digging into these radios. See [credits](docs/CREDITS.md).
