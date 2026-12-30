<h1><img src="docs/img/rat.svg" alt="A gnarly rat" width="84" align="center"> LoRat</h1>

### No key, no cheese 🧀

LoRat sends short commands between two ESP32-S3 boards using nothing but their built-in radio. There's no LoRa chip, no Wi-Fi network and no ordinary data packet. Each command goes out as a pattern of tones, worked out from a secret key and the current time, and only a board with the same key can make it or recognise it.

One board says "on". The other checks the pattern, answers, and switches a light, a pump or a gate. It's slow, and that's deliberate: spending longer on each tone is how it reaches further. The goal is two to three times the range of ESP-NOW, which hasn't been tested yet.

The name is short for **Low Rate Authenticated Tones**. It isn't LoRa, and has [no connection with it](#the-name).

> **This is an experiment, and it isn't finished.** Two real boards can find each other, hold a lock and answer messages, but it's early days. Please don't use it to control anything that matters.

**The basics**

- **Hardware:** two ESP32-S3 N16R8 boards
- **Radio:** 2.4 GHz, between 2402 and 2449 MHz
- **Signal:** 64 short tones, each on one of 128 frequencies
- **Security:** HMAC-SHA256, using a shared key and the time
- **Speed:** about 7 bytes a second, or a quarter of that in slow mode
- **Licence:** [AGPL-3.0](LICENSE)

**On this page:** [Downloads](#downloads) · [Getting started](#getting-started) · [How it works](#how-it-works) · [Try it in Python](#try-it-in-python) · [Results so far](#results-so-far) · [Challenges](#challenges-thus-far) · [Roadmap](#roadmap) · [Documents](#documents) · [Source code](#source-code)

## Downloads

- **[LoRat app](https://github.com/ngentil/LoRat/releases/latest/download/LoRat.apk)** for Android 8 or newer. It installs the firmware over USB, sets up your boards and tests the link. This is all most people need.
- **[Web flasher](https://ngentil.github.io/LoRat/)** for installing the firmware straight from your browser. Use Chrome or Edge on a computer. Chrome on Android should work too, but hasn't been tried.
- **[Flasher](https://github.com/ngentil/LoRat/releases/latest/download/lorat-flasher.zip)** for doing the same without a browser.
- **[Simulation](https://github.com/ngentil/LoRat/releases/latest/download/lorat-simulation.zip)** for trying out the signal with no boards at all.

The two zips, the flasher and the simulation, run on a computer, not a phone, and need Python 3.10 or newer. Unzip them first, then:

- **Windows:** double-click `flash.bat` or `start.bat`.
- **Mac or Linux:** open a terminal in the unzipped folder and run `sh flash.sh` or `sh start.sh`.

The first run needs the internet, because it downloads a few Python packages. If it can't set itself up on Ubuntu or Debian, run `sudo apt install python3-venv` and try again.

The links always point to the newest version. Older ones are under [releases](https://github.com/ngentil/LoRat/releases).

## Getting started

You'll need two **ESP32-S3 N16R8** boards, an Android phone, and a USB cable that carries data. Plenty of cables only charge.

1. Install the LoRat app on your phone.
2. Plug in the first board and let the app install the firmware. **This wipes whatever was on the board.**
3. Tap **Set up this board**, and choose **Messaging** or **Automation**.
4. Do the same with the second board, then plug the first one back in for a moment so it learns about its partner.
5. Power them both up. When the light goes steady green, they've found each other. That can take several minutes.

If a board's light stays off, press its RST button. There's a list of [what the lights mean](firmware/README.md) if you get stuck.

There are a few safety limits built in. A board won't transmit until it has been paired, and it starts at low power. The receiving board won't switch anything until you turn on "Let LoRat switch outputs" for it.

### Messaging

With a board and a phone each, two people can text without any phone signal. Messages can be up to 140 characters, but keep them short if you can: in slow mode, a full-length one takes over two minutes to arrive.

You can also type commands. `/rxtemp` asks the other board how hot it is, and `/txpower --s 6` sets the TX to 6 dBm. They're all listed under Help in the app. Chat is new, and only a few messages have been sent between real boards so far.

## How it works

Most radios wrap a command inside a message. LoRat skips the message: **the pattern of tones is the command.**

1. The sender (TX) feeds the key, the command and the current time slot into HMAC-SHA256.
2. The result picks 64 spots out of 128 frequencies, and the radio plays them one after another.
3. The receiver (RX) has the same key, so it works out the same pattern and listens for it.
4. If enough of the tones match, the command is genuine, and the RX answers in the same way.

![Three patterns: the same command in two time slots, and with the wrong key](docs/img/pattern.png)

Change the key, the command or the time, and you get a completely different pattern. Without the key you can't make a valid command, and a recording of an old one soon stops working.

It also helps with range. The receiver adds up all 64 tones before it decides, so it can pick out a pattern even when each tone is too weak to be sure of on its own.

The same method can send bytes, which is how texts, pings and status reports work. [The protocol](docs/PROTOCOL.md) has the full details, and [the design brief (PDF)](docs/LoRat-design-brief.pdf) explains why it's built this way.

## Try it in Python

This works out the pattern for a command, using the same reference code the firmware is checked against. You'll need Python 3.10 or newer, and git.

```
git clone https://github.com/ngentil/LoRat.git
cd LoRat
python3
```

On Windows, type `py` instead of `python3`. Then paste this in:

```python
from lorat import pattern

key = b"an example key, not a real one"

print(pattern(key, "on", 1000)[:8])    # the first 8 of 64 tones
print(pattern(key, "on", 1001)[:8])    # the next time slot: all different
print(pattern(key, "off", 1000)[:8])   # another command: different again
```

You should see:

```
[118, 122, 89, 103, 47, 35, 50, 95]
[23, 10, 50, 8, 21, 66, 82, 4]
[55, 103, 27, 36, 34, 100, 67, 105]
```

The simulation and the tests need a few packages, so set those up from the same folder:

```
python3 -m venv .venv
. .venv/bin/activate                # Windows: .venv\Scripts\activate
pip install -r requirements.txt

python -m pytest                    # the tests, up to 5 minutes on a slow computer
python -m sim.simulate              # the main simulation, a few minutes
python -m sim.protocol              # messages and answers, about five minutes
python -m sim.figures               # redraw the charts
```

If the first line fails on Ubuntu or Debian, run `sudo apt install python3-venv` and try again.

## Results so far

### On real boards

These come from the boards' own logs, all in slow mode:

- **Finding each other:** the latest 76 first locks all took under 2 minutes, with both boards indoors. The last ten, on the newest firmware, took 13 to 15 seconds.
- **Messages:** 750 of 750 answered two rooms apart, and 900 of 900 from a desk to a car parked about 20 metres away.
- **Holding on:** the longest lock so far is about 15 hours with no drops. It was ended for an update.
- **Range:** about 180 metres on foot, down a street of houses, with the TX indoors behind two walls and a garage door. At 250 it only locked now and then. From inside a parked car, with older firmware, it was about 60. That's one pair of boards with their own small antennas.
- **Temperature:** two boards are logging their temperature against their frequency, clarity and missed tries, day and night. [The tables](https://github.com/ngentil/LoRat/tree/data) are updated about once a day.

It hasn't been compared with ESP-NOW yet, and normal mode, which is four times as fast, hasn't read a message on a real board.

### In simulation

![How often a weak command is heard, and how close attacks get to fooling the RX](docs/img/results.png)

- **Weak signals:** it heard 99 in 100 commands at a level where fast LoRa shouldn't get through, on paper. The slowest LoRa still reaches further, but takes over a second and carries a whole message, while LoRat is only choosing between about ten commands.
- **Fakes:** wrong keys, old recordings and flooding never fooled the receiver, in 4,000 tries of each. The way boards start a session did have a hole, described [below](#challenges-thus-far).
- **Interference:** with a fifth of the frequencies drowned out, it only needed a slightly stronger signal.

The simulation leaves out walls, echoes, antennas and real crystals, so expect real life to be worse. You can see the two [side by side](docs/RESULTS.md), and the raw numbers are in [`results.json`](results/results.json).

## Challenges thus far

Plenty has gone wrong. These are the ones that matter most right now, and [the full log](docs/CHALLENGES.md) has the causes and fixes. [The timeline](docs/TIMELINE.md) shows every issue in order, and which fixes worked.

- **Finding each other.** The first real attempt took over 11 minutes. The boards were chasing false tones, couldn't read anything for most of a minute after starting, sent their first answer too late, and called at the same moment. With all that fixed on both boards, and a security update since, 10 first locks took 15 seconds on average.
- **Old recordings could still work.** A security review found that playing back an old call could bring an old session back, and then an old command worked again. It's fixed in simulation, and two real boards lock with the fix. A second review couldn't make an old command work, but found that recordings could break a lock. Most of that is now fixed in simulation. Until someone has tried it on real boards, and each board holds only its own keys, **don't use LoRat for a gate, a lock or anything that matters.**
- **Losing the lock on the move.** It drops nearly every time the car drives off. On foot it dropped nine times on the way out, and came back by itself each time, in 1 second to 4 minutes. Walking home it held. One slow return may have been a fault with boards nearly 30 kHz apart, now fixed in simulation. Boards also keep a black box now, so the next walk should show why.
- **Cold air moves the frequency.** Carried out of a warm room, one board's frequency moved 9 kHz in three minutes, and the lock dropped twice. Boards now check in more often while that's happening, and look further for an answer. That fixed it in simulation, but it hasn't been out in the cold on real boards yet. Skip firmware 0.1.56, which is worse at this than the ones either side of it.
- **Messages go missing in bunches.** Two locked boards answer nearly everything for a while, then miss several in a row, and it's worse by day than overnight. It isn't heat, and it isn't the newest firmware: old and new were swapped 24 times and came out even. Noise in the band near the RX is the main suspect. Boards now record how noisy it is around them, and both real boards have been doing it since 31 December. There's no answer from it yet.
- **Faint signals were rounded away.** The boards threw away the finest part of every sample, just where faint signals are. With that fixed, a simulated receiver at the edge of its range reads about twice as many pings. It's on both real boards, where it does no harm, but whether it adds range needs a walk.
- **Tone strength.** The chip says it sends about 92 mW, close to its Wi-Fi power. Nobody has measured that at the antenna yet.
- **Getting a lost lock back.** It once took 14 minutes. Boards now hold on to their session for a while instead of starting again. One of them could throw it away at once by mistake, and with that fixed simulated relocks take about 10 seconds. On real boards it's only had a few tries.
- **The RSSI is wrong.** It hardly changes when the other board turns its power down. Our first fix didn't work on real boards. Go by the SNR for now.

## Roadmap

Roughly in this order, though a failed step could change it.

1. **Hold a lock for days** in slow mode, and always pair in under 2 minutes. The dream is to pair as fast as ESP-NOW.
2. **Measure the tone's real strength** against the chip's own Wi-Fi. If it's too weak, the plan has to change. [Here's how](docs/experiments/01-tone-power.md).
3. **Find out why the odd ping still fails.**
4. **Get normal mode working** on real boards. In a first short test, close together, all 57 messages got through at the first try.
5. **Test the security over the air** with wrong keys, old recordings and flooding.
6. **Update an RX over LoRat from further away.** Only the changes are sent. The first real one, with the boards close together, took 43 minutes. Weak signals have only been simulated. Each board first needs one more update by USB, which keeps its settings.
7. **Test the range next to ESP-NOW.** The target is three times as far outside, and twice as far indoors.

Some ideas for later:

- **Battery and motor sensing,** so a board can report its own power use, or whether a pump is really running.
- **A small mesh for commands only,** where one board passes a command on to another that's out of reach. That starts with a single repeater.
- **A second radio,** the Semtech LR2021 at 915 MHz, which is being looked into.

[The plan](docs/PLAN.md) says what counts as a pass for each step. If you try LoRat yourself, [tell us how it went](https://github.com/ngentil/LoRat/issues/new?template=experiment-result.yml), good or bad.

## Documents

- [Design brief (PDF)](docs/LoRat-design-brief.pdf): how it works and why, with pictures
- [Protocol](docs/PROTOCOL.md): every message, byte by byte (draft)
- [Results](docs/RESULTS.md): simulation against real boards
- [Timeline](docs/TIMELINE.md): every issue, its cause, each fix and whether it worked, and every commit
- [Challenges log](docs/CHALLENGES.md): everything that went wrong, and what fixed it
- [Plan](docs/PLAN.md): each step, and what counts as a pass
- [Experiments](docs/experiments/README.md): bench tests, with the guess written down first
- [Firmware](firmware/README.md): what's in it, and what the lights mean
- [Speed on the S3](docs/S3-SPEED.md): how the receiver keeps up
- [Glossary](docs/GLOSSARY.md): what the words mean
- [Credits](docs/CREDITS.md): whose work LoRat builds on
- [llms.txt](llms.txt): LoRat in short, for AI agents

## Source code

- `lorat`: the reference code, for the pattern and how the RX decides
- `sim`: the simulation and its charts
- `receiver`: the receiver, written in C
- `firmware`: the board firmware, for ESP-IDF 5.5
- `lorat-app`: the Android app, which started as a copy of Ratcomms and installs beside it
- `tools/downloads`: what goes in the flasher and simulation zips
- `tools/webflasher`: the web flasher's page
- `tests`: the tests, plus `vectors.json`, the patterns any other version has to match exactly

The firmware and app have their own tests, which run on a Mac or Linux computer with no board:

```
make -C firmware/pc test            # needs make and a C compiler, and takes a while
sh lorat-app/pctest/run.sh          # needs a Java JDK, version 17
```

On Ubuntu or Debian, `sudo apt install build-essential openjdk-17-jdk-headless` gets you both. To build the firmware itself, see [the firmware page](firmware/README.md).

## The name

LoRat is short for **Lo**w **R**ate **A**uthenticated **T**ones. LoRa is a trademark of Semtech Corporation. **LoRat isn't LoRa.** It isn't made, approved or supported by Semtech or the LoRa Alliance, and it has no connection with either. It doesn't use LoRa's modulation or chips, and it can't talk to LoRa devices.

LoRa is only mentioned here to compare the two. No confusion or infringement is meant. If the name is a problem for a trademark owner, please [open an issue](https://github.com/ngentil/LoRat/issues), and we'll sort it out, including changing the name.
