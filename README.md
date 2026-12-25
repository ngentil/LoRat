<h1><img src="docs/img/rat.svg" alt="A gnarly rat" width="84" align="center"> LoRat</h1>

**Low Rate Authenticated Tones.**

**LoRat is an experimental radio format for wireless control, running on a plain ESP32-S3 with no extra radio chip.** It sends short commands from a TX to an RX, and the RX confirms each one. The RX then switches something: a light, a pump or a gate, for example.

There's no packet. The command, a shared key and the time go through HMAC-SHA256, and the result picks a pattern of 64 short tones across 128 frequencies. The RX works out the same pattern and listens for it. If it matches, the command is genuine. Without the key you can't make a valid one, and old recordings go stale.

It trades speed for range and security, at about 7 bytes a second. The target is two to three times the range of ESP-NOW.

> **Status: early board testing.** By their logs, two real boards have locked and answered 126 of 129 pings in slow mode, but the lock still drops. The results below are from simulation unless they say otherwise. Don't use it to control anything real.

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. **LoRat isn't LoRa.** It isn't made, approved or supported by Semtech or the LoRa Alliance, and it has no connection with either. It doesn't use LoRa's modulation or chips, and it can't talk to LoRa devices.
>
> The name is short for **Lo**w **R**ate **A**uthenticated **T**ones. LoRa is only mentioned here to compare the two. No confusion or infringement is meant. If the name is a problem for a trademark owner, please [open an issue](https://github.com/ngentil/LoRat/issues), and we'll sort it out, including changing the name.

## The idea

A normal radio puts a command inside a message, with the protocol and the security added on top. LoRat has no message, and nothing sits on top. **The pattern of tones is the command.**

A secret key, the command and the time go into HMAC-SHA256. What comes out picks 64 spots out of 128 frequencies, and the
radio plays them one after another. The RX works out the same pattern and acts only if it hears it.

![Three patterns: the same command in two time slots, and with the wrong key](docs/img/pattern.png)

Securing the signal itself like this is called **transmission security**.

Change the time, the command or the key, and the whole pattern changes. An old recording doesn't fit any more.

**[Read the design brief (PDF, 21 pages)](docs/LoRat-design-brief.pdf)** for how it works, with pictures, and how it compares with LoRa.

## What the simulation says

These are computer results, not radio tests. The radio side is simulated in our own Python code. The receiver code has also been run on Espressif's own ESP32-S3 emulator, where [it keeps up](docs/S3-SPEED.md).

![How often a weak command is heard, and how close attacks get to fooling the RX](docs/img/results.png)

- **Weak signals:** it heard 99 in 100 commands at a level where, on paper, fast LoRa wouldn't get through. The slowest LoRa still reaches further, but takes over a second and carries a whole message. LoRat only picks one of about ten commands here.
- **Fakes:** wrong keys, old recordings and flooding never fooled it, in 4,000 tries of each.
- **Interference:** with a fifth of the frequencies buried, it needed a slightly stronger signal.

Walls, echoes, antennas and real crystals are all left out, and so is how much power the chip really puts out. Real life will probably be worse. The numbers are in [`results/results.json`](results/results.json).

## Sending and answering

The next piece is a full protocol with no header: who it's from, message number, "got it" and resends are all baked into the pattern. It carries bytes, so it can send anything, about 7 bytes a second. Commands such as "on" are names for certain bytes. Ping, RSSI, status, time, roll call and dummy messages are built in. [Read the draft](docs/PROTOCOL.md).

## Simulated against real world

What each improvement does on simulated boards, and what a real one has shown so far. The right-hand column is only filled in from a board's own log.

| Improvement | Simulated | Real world |
|---|---|---|
| Work for the busiest core, slow mode | About 48%, down from 92% | 38%, looking for a peer and when locked |
| Samples lost, slow mode | None | None in 40 minutes, with several locks |
| Radio stops after a lock, in 10 seconds | The cause is gone, in a model of the chip's cache | Hardly ever: twice in 40 minutes. About 417 before the fix |
| Lock back after it drops, slow mode | 11 to 94 seconds after a 2.8 kHz jump, 54 to 141 after 5 kHz | About 14 minutes, before the fix |
| Pings answered, slow mode | | 126 of 129, 85 of them first try |
| Pings answered after the chip's clock jumps | All 16, up from none after an RX's clock went back | A real RX's clock jumped twice, before the fix. The fix isn't on a board yet |
| Samples lost, normal mode | None, down from 52% | None in 4 minutes, looking for a peer. No messages read yet |
| Messages through first try, weak signal, slow mode | 62 of 66, up from 30 or fewer | Not yet |
| Signal acquisition by scan, normal mode | Up to 48 kHz off, usually in 76 s. It couldn't get past 4 kHz before | Slow mode only: about 17 kHz off, in 7 minutes |
| Signal acquisition with a pilot carrier, normal mode | Usually 13 s | Not yet |

## Challenges thus far

LoRat is still being worked out. These are the main things that have gone wrong up to now:

- **Tone strength.** The chip's test tone may be too weak to beat ESP-NOW. There are more power settings to try, but none has been measured yet.
- **Keeping up.** Listening first needed 144% of the chip, and in normal mode it lost more than half of what it heard. The work has been cut to about 55%, so by our sums it keeps up. A real board in normal mode lost nothing in 4 minutes, but it hasn't had a message to read yet.
- **Hearing each other.** Boards forgot what they'd heard at every short break, so they could never have heard a whole message. Fixed on simulated boards.
- **Pairing.** The app never told the TX about its RX, so two boards could never have locked. It now does it by itself. The app also refused to save any setup. A real TX now saves. An RX in slow mode didn't, as it started sending while the app was still talking to it. That's fixed on a simulated board.
- **Starting up.** Real boards crashed or froze where the emulator didn't, and then every try at listening stopped early. Both are fixed, and a board now says where it stopped. Real boards also often wait in the chip's own installer when they get power. Pressing RST should start them.
- **Finding each other.** Two boards' crystals can put them 48 kHz apart, and the receiver only looked 3.4 kHz either side. It now scans the whole width. That's slow, so there's also a pilot carrier to try, a plain tone sent first: about 13 seconds on simulated boards, instead of 76.
- **Keeping a lock.** Real boards have locked and answered pings, but not for long. Once locked, each board worked out the next patterns too slowly, which kept stopping its radio: about 417 times every 10 seconds. That's fixed, and real boards show it. They then answered 51 pings in a row, but a ping still fails now and then and drops the lock.
- **Getting a lock back.** Two real boards took 14 minutes to lock again, though they could still hear each other. Answers were missed when the boards' frequencies drifted, and in slow mode both kept sending at once. The new firmware looks wider, waits longer, checks in when it's quiet, and says when a lock drops. On simulated boards in slow mode it's back in 11 seconds to about 2½ minutes, even after a big jump.
- **A clock that jumps.** A real RX's clock jumped back 14 minutes, and later forwards 35. After the first it went silent, though it could still hear. The firmware now notices and puts it right, on simulated boards. Why it jumps isn't known.

The words used here are in the [glossary](docs/GLOSSARY.md). By their logs, two real boards have locked and answered 126 of 129 pings in slow mode, but the lock still drops. **[Read the full log](docs/CHALLENGES.md)** for the causes, the fixes and the commits.

## Roadmap

What we're testing next, in order. A failed step means stopping to rethink, so this can change.

1. **Slow mode on a board, with a lock.** No samples lost, and the radio hardly ever stops once locked. Next are the fixes for a clock that jumps and for getting a dropped lock back, on both boards.
2. **Tone strength.** [Measure how strong a tone a plain ESP32-S3 can send](docs/experiments/01-tone-power.md) next to its own Wi-Fi. If it's too weak, the plan changes.
3. **Two boards hearing each other.** Each searches for the other by itself, up to 48 kHz off. 51 pings in a row have been answered on one lock. Next is finding why a ping still fails now and then. After that, the same with a pilot carrier.
4. **Normal mode.** By our sums it now keeps up. See if a board agrees.
5. **Security on air.** The right key works. Wrong keys, old recordings and flooding never do.
6. **Range.** Side by side with ESP-NOW, same spot and same day. The target is three times as far outside and twice as far indoors.

The pass marks are in [the plan](docs/PLAN.md). Results will go up [here](docs/experiments/README.md), good or bad. If you've got the boards and want to try it too, [tell us what you got](https://github.com/ngentil/LoRat/issues/new?template=experiment-result.yml).

## Hardware

1. **A plain ESP32-S3** at each end, 2.4 GHz, no extra radio chip.
2. **The Semtech LR2021** at 915 MHz, being looked into alongside it.

There's now firmware for the **ESP32-S3 N16R8** and an Android app, **LoRat**: a copy of Ratcomms that uses LoRat as its only link. **By their logs, two real boards have locked and answered 126 of 129 pings in slow mode, but the lock still drops.** Most checks so far are on a PC, on simulated boards and in an emulator. See [firmware/README.md](firmware/README.md) for what's in it, what isn't, and what can only be checked on a board.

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
| `lorat` | Reference code: the pattern, and how the RX decides |
| `sim` | The simulation and its charts |
| `receiver` | A receiver in C, and how much work it is for an S3 |
| `firmware` | Board firmware for the ESP32-S3 N16R8 (ESP-IDF 5.5, no Arduino). `make -C firmware/pc test` runs its PC tests |
| `lorat-app` | The LoRat Android app (`app.lorat`), which installs beside Ratcomms. `sh lorat-app/pctest/run.sh` runs its PC tests |
| `tests` | Tests, and `vectors.json`: patterns any other version must match exactly |
| `docs` | Design brief, plan, bench tests and credits |

## Credits

LoRat stands on other people's digging into these radios. See [credits](docs/CREDITS.md).
