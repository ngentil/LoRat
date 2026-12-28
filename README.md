<h1><img src="docs/img/rat.svg" alt="A gnarly rat" width="84" align="center"> LoRat</h1>

### No key, no cheese 🧀

**LoRat sends short commands as patterns of tones, made with HMAC-SHA256, from a plain ESP32-S3.** There's no extra radio chip and no ordinary packet. The pattern is the command, and only a board with your key can make it or read it.

One board says "on". The other checks it, answers, and switches a light, a pump or a gate. It's slow on purpose, trading speed for range and security. The name is short for **Low Rate Authenticated Tones**, and it's an experiment. The target is two to three times the range of ESP-NOW.

> **Status: early board testing.** By their logs, two real boards two rooms apart answered 750 of 750 messages in slow mode at the settings that worked. A first lock, with neither knowing the other's frequency, took under 2 minutes in all of the latest 18 tries, both indoors, and 73 seconds at worst. With one board in a parked car they reached about 60 metres, but driving off drops the lock. Too much RX gain can lose the link, and the longest lock so far is about 15 hours. Don't use it to control anything real.

| | |
|---|---|
| **Runs on** | ESP32-S3 N16R8, two of them |
| **Radio** | 2.4 GHz, 2402 to 2449 MHz |
| **Signal** | 64 short tones over 128 frequencies |
| **Security** | HMAC-SHA256 with a shared key and the time |
| **Speed** | About 7 bytes a second |
| **Licence** | [AGPL-3.0](LICENSE) |

LoRat isn't LoRa, and has no connection with it. See [the name](#the-name).

**On this page:** [Downloads](#downloads) · [Getting started](#getting-started) · [How it works](#how-it-works) · [Results so far](#results-so-far) · [Challenges](#challenges-thus-far) · [Roadmap](#roadmap) · [Documents](#documents) · [Source code](#source-code)

## Downloads

| | What it's for | You need |
|---|---|---|
| **[LoRat app](https://github.com/ngentil/LoRat/releases/latest/download/LoRat.apk)** | Sets up boards, installs their firmware, and tests the link | Android 8 or newer, and a USB cable |
| **[Flasher](https://github.com/ngentil/LoRat/releases/latest/download/lorat-flasher.zip)** | Installs or updates a board's firmware from a computer | Python 3.10 or newer |
| **[Simulation](https://github.com/ngentil/LoRat/releases/latest/download/lorat-simulation.zip)** | Try LoRat's signal with no board, from a simple menu | Python 3.10 or newer |

These are always the newest versions. To start a zip, unpack it and open its `README.txt`. Older versions are under [releases](https://github.com/ngentil/LoRat/releases).

## Getting started

1. Get two **ESP32-S3 N16R8** boards, and a USB cable that carries data.
2. Install the **LoRat app** on an Android phone.
3. Plug in the first board, and let the app install the firmware. **This wipes the board.**
4. Tap **Set up this board**, and pick **Messaging** or **Automation**. Then do the same with the second board, and plug the first one back in for a moment.
5. Power both. The light turns **steady green** when they've locked, which can take several minutes.

No light on a board? Press its RST button. The app has a page for [what each light means](firmware/README.md).

**Built-in limits:** a board doesn't transmit until it has a peer, and starts at low power. An RX won't switch an output until you turn on "Let LoRat switch outputs" for it.

### Messaging

Two people with a board and a phone each can chat with no phone signal. A message can be up to 140 characters. In slow mode, 20 characters or fewer arrive soonest, and a full one takes over two minutes. Type `/` for commands: `/rxtemp` asks the RX how hot it is, and `/txpower --s 6` sets the TX to 6 dBm. The app lists them all under Help. **Chat is new. A few messages have got through both ways on two real boards.**

## How it works

A normal radio puts a command inside a message. LoRat has no message: **the pattern of tones is the command.**

1. The TX puts a secret key, the command and the time through HMAC-SHA256.
2. The result picks 64 spots out of 128 frequencies, and the radio plays them one after another.
3. The RX works out the same pattern, and listens for it.
4. If it matches, the command is genuine. The RX answers the same way.

![Three patterns: the same command in two time slots, and with the wrong key](docs/img/pattern.png)

Change the key, the command or the time, and the whole pattern changes. So nobody can make a valid command without the key, and an old recording goes stale. Securing the signal itself like this is called **transmission security**.

The same idea carries bytes, so LoRat can also send short texts, pings, status and more. The details are in [the protocol](docs/PROTOCOL.md), and the reasons behind the design are in [the design brief (PDF)](docs/LoRat-design-brief.pdf).

## Results so far

### In simulation

![How often a weak command is heard, and how close attacks get to fooling the RX](docs/img/results.png)

- **Weak signals:** it heard 99 in 100 commands at a level where, on paper, fast LoRa wouldn't get through. The slowest LoRa still reaches further, but takes over a second and carries a whole message. LoRat only picks one of about ten commands here.
- **Fakes:** wrong keys, old recordings and flooding never fooled it, in 4,000 tries of each.
- **Interference:** with a fifth of the frequencies buried, it needed a slightly stronger signal.

Walls, echoes, antennas, real crystals and the chip's real power are all left out, so real life will probably be worse. The numbers are in [`results.json`](results/results.json).

### Simulated against real world

The right-hand column is only filled in from a board's own log.

| | Simulated | Real boards |
|---|---|---|
| **Slow mode** | | |
| Messages answered, two rooms apart | | 750 of 750, 94% first try, at gain 35 to 40. The link was lost at 50 |
| Messages answered, desk to a parked car, about 20 metres | | 900 of 900, 97% first try, at gain 35 to 70 |
| Furthest it has worked, from inside a parked car | | About 60 metres |
| Lock after a restart, frequency roughly known | | Under 2 minutes, 8 times out of 9. The other took 153 seconds |
| Longest a lock has been watched | | About 15 hours, no drops |
| Clarity with the receive filter narrowed, out of about 128 | | 125, up from 106, at the TX only |
| TX power at the usual setting, by the chip's own reading | | 19.6 dBm. Not measured at the antenna |
| Full reports answered | 4 of 4 | Not yet |
| A 140-character chat message | About 145 seconds. Up to 7 minutes if both sides send one at once | About 4 minutes, once |
| Lowest TX power that works, two rooms apart | | 0 dBm, the least there is, either way |
| Work for the busiest core | About 48%, down from 92% | 38% |
| Samples lost | None | None in 40 minutes, with several locks |
| Radio stops after a lock, in 10 seconds | The cause is gone, in a model of the chip's cache | Twice in 40 minutes. About 417 before the fix |
| Lock back after a 2.8 kHz jump | 11 to 94 seconds | About 14 minutes after a drop, before the fix |
| Lock back after a 5 kHz jump | 54 to 141 seconds | Not yet |
| Weak messages through first try | 62 of 66, up from 30 or fewer | Not yet |
| **Normal mode** | | |
| Samples lost | None, down from 52% | None in 4 minutes. No messages read yet |
| Finding a peer by scanning | Up to 48 kHz off, usually in 76 seconds | Slow mode only: about 17 kHz off, in 7 minutes |
| First lock in slow mode, 17.4 kHz apart, before the fix | 105 to 396 seconds | 645 seconds, once |
| The same, with the fix in 0.1.44 | 26 to 76 seconds | 694 seconds, once |
| The same, ignoring the false tone | 34 to 44 seconds | 89 to 172 seconds, 7 of 10 under 2 minutes, with the fix on the TX only |
| The same, no longer getting in its own way | 26 to 54 seconds | 95 to 165 seconds, 2 of 6 under 2 minutes, with the fix on the TX only |
| The same, with a steady tone near the TX | 32 to 52 seconds with a fix, 32 to 350 without, and an older RX | No quicker with the fix: 8 of 12 under 2 minutes with it, 9 of 12 without |
| "Lost" read, once the peer's tone is heard | | 9 of 9 with the start-up fix, 5 of 14 without, at the TX only |
| First lock with the start-up fix on the TX only | | 69 to 144 seconds, 102 on average. Without it, 81 to 124, 110 on average |
| First lock with the receive filter narrowed | | No quicker: 4 of 6 under 2 minutes, and 5 of 6 without |
| First lock with the start-up fix on both, indoors | 28 to 40 seconds | 48 to 83 seconds, 62 on average |
| The same, with the first answer on time | | 29 to 73 seconds, 41 on average, with the fix on the TX only |
| The same, and no false tones from the radio's own offset | False tones: none, down from 48 | 28 to 56 seconds, 38 on average, with both fixes on the TX only |
| **Either mode** | | |
| Pings answered after the chip's clock jumps | All 16, up from none | An RX's clock jumped twice, before the fix |
| Automatic power and gain | Settles, and holds the lock | Not yet |

## Challenges thus far

The main things that have gone wrong up to now. The causes, fixes and commits are in [the full log](docs/CHALLENGES.md).

| Problem | Where it's at |
|---|---|
| **Too loud:** a high RX gain lost the link, and turning the power down made it clearer | Gain 35 to 40 works on real boards. The cause isn't proven |
| **A first lock:** two real boards took over 11 minutes to find each other. They were chasing a false tone made by rounding | The latest: all 18 under 2 minutes on real boards indoors, and 73 seconds at worst. The two newest fixes are on one board, and the other is next |
| **Tone strength:** the chip's test tone may be too weak to beat ESP-NOW | By the chip's own reading it's about 92 mW, close to its Wi-Fi. Not measured at the antenna |
| **Hearing:** the radio's filter was wide open, so noise from the whole band got in | Fixed. Measured on one real board, which hears far more clearly |
| **Keeping a lock:** real boards locked and answered pings, but not for long | About 15 hours with no drops, until it was ended for an update. Days are next |
| **Range, and moving:** about 60 metres from inside a parked car. The lock drops when the car drives off | Open. The cause isn't known |
| **Getting a lock back:** it took two real boards 14 minutes | Much quicker on simulated boards |
| **A clock that jumps:** a real RX's clock jumped back 14 minutes, then forwards 35 | Put right on simulated boards. The cause isn't known |
| **Picking the settings:** the right power and gain depend on the place | A peer can change them, which works on real boards. Picking its own needs a rethink |

## Roadmap

In order. A failed step means stopping to rethink, so this can change.

1. **Hold a lock in slow mode for days,** with safe settings from the start, and time a brand new pair. The target is under 2 minutes. The high water mark is matching ESP-NOW's pairing.
2. **Measure the tone's strength** next to the chip's own Wi-Fi, from outside the chip. If it's too weak, the plan changes. [How](docs/experiments/01-tone-power.md)
3. **Find why a ping still fails** now and then, and time a first lock with the pilot carrier.
4. **Normal mode** on real boards.
5. **Security on air:** the right key works, and wrong keys, old recordings and flooding never do.
6. **Range,** side by side with ESP-NOW. The target is three times as far outside and twice as far indoors.
7. **The high water mark: updating a board's firmware over LoRat.** Only an idea so far. Sending just the changes would take hours, so it needs all of the above first.
8. **After a stable public release:** a board that reports its own battery use over LoRat, with a small current sensor wired to it, and one that can tell whether a pump or gate motor is really running. Only ideas so far.
9. **A commands-only mesh:** boards that pass a command on to one that's out of reach. Slow is fine. Only commands and their answers, never chat, with a strict limit on hops and on how often. A board in the middle must not be able to fake or replay one. Only an idea so far. The first step is one repeater, which needs a third board.

A second radio, the Semtech LR2021 at 915 MHz, is being looked into alongside this. The pass marks are in [the plan](docs/PLAN.md). Tried it yourself? [Tell us what you got](https://github.com/ngentil/LoRat/issues/new?template=experiment-result.yml), good or bad.

## Documents

| Read this | For |
|---|---|
| [Design brief (PDF)](docs/LoRat-design-brief.pdf) | How it works and why, with pictures, and how it compares with LoRa |
| [Protocol](docs/PROTOCOL.md) | Every message, byte by byte (draft) |
| [Glossary](docs/GLOSSARY.md) | What the words mean |
| [Firmware](firmware/README.md) | What's in it, what isn't, and what the lights mean |
| [Plan](docs/PLAN.md) | Each step, and what counts as a pass |
| [Challenges log](docs/CHALLENGES.md) | Everything that went wrong, and what fixed it |
| [Experiments](docs/experiments/README.md) | Bench tests, with the guess written down first |
| [Speed on the S3](docs/S3-SPEED.md) | How the receiver keeps up |
| [Credits](docs/CREDITS.md) | Whose work LoRat stands on |

## Source code

| Folder | What's in it |
|---|---|
| `lorat` | Reference code: the pattern, and how the RX decides |
| `sim` | The simulation and its charts |
| `receiver` | The receiver in C, and how much work it is for an S3 |
| `firmware` | Board firmware (ESP-IDF 5.5, no Arduino) |
| `lorat-app` | The Android app. It installs beside Ratcomms, which it was copied from |
| `tools/downloads` | What goes in the flasher and simulation zips |
| `tests` | Tests, and `vectors.json`: patterns any other version must match exactly |

To run the simulation and tests from source:

```
python3 -m venv .venv
. .venv/bin/activate                # Windows: .venv\Scripts\activate
pip install -r requirements.txt
python -m pytest                    # the tests
python -m sim.simulate              # the simulation, a few minutes
python -m sim.protocol              # the draft protocol, about five minutes
python -m sim.figures               # redraw the pictures
```

`make -C firmware/pc test` runs the firmware's PC tests, and `sh lorat-app/pctest/run.sh` the app's.

## The name

LoRat is short for **Lo**w **R**ate **A**uthenticated **T**ones. LoRa is a trademark of Semtech Corporation. **LoRat isn't LoRa.** It isn't made, approved or supported by Semtech or the LoRa Alliance, and it has no connection with either. It doesn't use LoRa's modulation or chips, and it can't talk to LoRa devices.

LoRa is only mentioned here to compare the two. No confusion or infringement is meant. If the name is a problem for a trademark owner, please [open an issue](https://github.com/ngentil/LoRat/issues), and we'll sort it out, including changing the name.
