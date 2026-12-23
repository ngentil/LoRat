# Building LoRat: the firmware and the app

**The job:** the **LoRat firmware** (`firmware/`) and the **LoRat app** for Android (`lorat-app/`), with everything in [the protocol](PROTOCOL.md). Both live in this repo. Agreed 23 December 2026. Nothing here has run on a real board yet.

## Decided

- **Completely separate from Ratcomms.** LoRat has its own firmware, its own app and its own releases. **Nothing about LoRat goes in the RATCOMMS repo:** no code, no docs, no plans.
- **Its own app.** It installs the firmware over USB, sets the boards up, and has the tools.
- **ESP32-S3 N16R8 only.** It needs the 8 MB of extra memory. Other boards say why they can't.
- **USB only.** LoRat takes the whole radio, so Bluetooth and Wi-Fi are off. Setup, updates and tools go over the cable.
- **Plain ESP32-S3s only.** No other radio chip.
- **The whole protocol,** not a cut-down test. The Link test and the other tools people know from Ratcomms should be here where they can work.
- **It doesn't switch outputs until told to.** Each RX has **Let LoRat switch outputs**, off to start with. Until then it shows what it would have done. Turning it on needs a red hold-to-accept page that says it's untested and not reviewed.
- **Not for vehicles, and never for hold-to-run inputs.** It's too slow, and unproven.

## Read first

| File | For |
|---|---|
| [PROTOCOL.md](PROTOCOL.md) | The rules. If the code and this page disagree, the protocol wins |
| [S3-SPEED.md](S3-SPEED.md), `receiver/` | The receiver, ready to use. `rx.c` and `s3.S` are ours. Keep them identical to this repo |
| [FIRST-RADIO-TEST.md](FIRST-RADIO-TEST.md#getting-more-power) | What we know about transmit power, and how Espressif sets the chip up for its own tone |
| [Experiment 1](experiments/01-tone-power.md) | The loudness test |
| [esp32-sdr-trx](https://github.com/jochenhammes/esp32-sdr-trx) at `e1aebbf` (0BSD) | Catching samples, and steering the tone. Its `docs/internals.md` first. Keep its notice and licence with any code used |

## How it fits together

**LoRat is a whole firmware of its own:** its own bootloader, partitions and settings.

Using `receiver/` as it is. Built and tested by its own workflow in the `espressif/idf:v5.5.5` container, and released as `lorat-fw-b<run>`.

**The app is built the way Ratwire's is.** RATWIRE (public) shows how: RATCOMMS comes in as a git submodule called `shared`, at a pinned commit, and this repo adds its own `Product`, `Front`, manifest and pages on top. That gives it the USB, flashing, console
and page code without copying any of it.

- Application id `app.lorat`, name **LoRat**. Never change the id once it's released. Same signing key as the other apps, from the `KEYSTORE_BASE64` secret: the build stops and says so if it isn't there.
- Only LoRat shows. No groups, Bluetooth, vehicles, gateway or anything else from the shared code that doesn't work here. **If the shared code needs a change to allow that, make it in general terms in RATCOMMS,** with no mention of LoRat, and only if there's no
  way to do it from here. The Ratcomms app and firmware must behave exactly as before.
- It carries the newest `lorat-fw-b*` release inside it.
- **Putting LoRat on:** over USB, on an N16R8. Say first that it wipes the board, Ratcomms and its settings included. Hold to accept.
- **Going back:** connect the board to the Ratcomms app and install Ratcomms, as with any new board. The LoRat app says so.

- The firmware speaks the same kind of JSON console over USB as Ratcomms', so the shared screens work. `info` says `"link":"lorat"`. A command it can't do answers with a plain reason, not silence.
- Inputs, debouncing and outputs should come from Ratcomms' own firmware files where they have no Arduino in them (`router.*` is already tested on a PC). Don't write a second set of rules, and don't copy them: use them from the same `shared` submodule.

**Send and receive in one image.** esp32-sdr-trx keeps them apart. LoRat has to answer within about 10 ms, so it needs both. Measure the real turn-round time and use that.

**One RX listens to one TX. One TX can have up to 4 RXs,** asked one after another. Every extra board an RX listens to costs it more chip time and 2 MB more memory.

## Numbers for the S3

| | |
|---|---|
| Spots | 128, one PLL step apart: 30 MHz / 65536 = 457.76 Hz |
| Pip | 65536 / 30 MHz = 2.1845 ms. Work each start out from the beginning, so rounding never adds up |
| PLL word | Low byte 64 to 191 for spots 0 to 127, so it never carries |
| Band | Everything inside 2402 to 2449 MHz, refused in the firmware as well as the app. Keep 1 MHz away from 2440 (the chip's own spur) |
| Sound | The receiver takes 250 kHz I/Q. The radio gives it mirrored, with a spike in the middle: tune so the signal sits off centre |
| First-byte patterns | 640 KB for each time slot, three slots at a time, in PSRAM |
| Crystal error | Up to 48 kHz between two boards. Found once when pairing, by a slow wide search, then kept. The receiver follows 3.5 kHz either side |
| Test vectors | `tests/vectors.json` must pass on the board as well as the PC |

## Build it in this order

**Everything goes out together:** one firmware release, then one app release that carries it. The order below is only the order to write it in. Work on a branch and merge once, when all of it is done and green.

**1. Installing it, going back, and the loudness test.**
Both ways over USB, and [experiment 1](experiments/01-tone-power.md) as a guided page: one board sends Espressif's own tone and then ordinary Wi-Fi packets, the other measures both, and the app fills in the table and saves it. Fixed gain on the receiver.
The page says whether it passed, and it's the first thing the LoRat page asks for.

**2. The radio, both ways.**
Hop the tone through a pattern, and run `rx.c` on the live samples in the same image. This is the biggest unknown: esp32-sdr-trx found that vector code on the second core upset its sample catching, and never found out why. Count every slip and lost
sample, show them, and try the vector work on the first core before anything cleverer.

Use the chip's SHA-256 unit for the patterns, with the plain C kept as a fallback and both checked against each other. At its best it takes the busiest moment from about 94% of the chip to 66%. Aim to stay under 80%.

**The board times itself.** It logs how busy each core is, how long each part takes, lost samples, and listen-ups heard and missed. The app shows it and can share it, so the next version can be made faster from real numbers.

**3. The whole protocol.**
Listen up, bytes, answers, numbers, five tries, sessions and lost clocks, every name in the table, your own 112 names, ping, signal, status, time, roll call and dummy messages. All of it also runs on a PC, two pretend boards talking through simulated
noise, in the build.

**4. Setup.**
Setup screens like the ones in Ratcomms, with LoRat as the only link. Pairing is done with both boards on the cable, one after the other, or with a code shown in the app. The app makes a random 32-byte key for the two boards and gives it to each over the cable. The pair's key is made from that, as the protocol says. The phone keeps it sealed, as Ratcomms does. Inputs on the TX become `input`
messages. The RX uses the same kind of map from inputs to outputs as Ratcomms.

**5. The tools.** See the table.

## Tools

| Tool | Over LoRat |
|---|---|
| **Link test** | As now: press inputs or send test messages, see what each RX got. Adds signal above noise both ways, tries used, and round trip time |
| **Range test** | Walk away from the RX. It sends all the time and keeps a list: share heard first try, share after five tries, signal, and GPS if it's on. **No distance in metres from the radio:** that needs Wi-Fi. Say so |
| **Compare with ESP-NOW** | Do the same walk with the Ratcomms app and two Ratcomms boards, and type its results in here to see them side by side. The aim: 3 times as far outside, twice as far indoors, 99 in 100 after five tries |
| **Heat map, long test, board stats** | As now, from the same messages. The long test sends less often: a message and its answer take nearly half a second |
| **Ping, signal, status, time, roll call** | A LoRat page: one button each, with the answer in plain words |
| **Send a message** | Type words or bytes, watch each symbol arrive, see what the other board read |
| **Dummy messages** | A setting on each board. Off to start with. About every 5 seconds to every 24 hours, 5 minutes when first switched on, at random |
| **Outputs, inputs, light, troubleshooting** | As now |
| **Bluetooth, radio menu, updating an RX through the TX, access cards, card readers** | Not over LoRat. Say why, and what to do instead |

"No answer" is shown as **"No answer. It may have worked"**, never "Failed".

## Safety

- Transmitting is off at power-up, always. A LoRat link that's been set up may answer and send its own messages. Test tones stop by themselves after 2 seconds, and a test run after 10 minutes.
- Start at low power. Going up is a step at a time, with a warning, and stops at 20 dBm by the maker's scale. Watch the chip's temperature and stop if it gets hot.
- Unknown byte: answer "unknown", do nothing.
- No keys, sessions or random bytes in logs, exports or shared results.
- Both repos are public: no real keys, places or names in tests or examples.

## Before hardware

- The board's patterns match `tests/vectors.json`, and the receiver gives the same answers as this repo's.
- Two pretend boards: 1,000 messages of every kind at 5 dB, none read wrong, none acted on twice.
- Attacks: a recording played back straight away, a slot later, and after a power cut on either side. A played-back "lost". The wrong key. Every spot blasted. None of them switches anything.
- Installing both ways against a pretend board, with the cable pulled at every step. It can always be installed again.
- If RATCOMMS was touched at all, its tests and builds stay green and its firmware images are the same as before.

## On the bench, in this order

**Spare boards only.** One of the projects behind this warns that this kind of thing may change a radio for good.

1. Install LoRat on one board, then go back with the Ratcomms app and set it up again.
2. The loudness test. **If the tone is more than 30 dB weaker than Wi-Fi, stop here.**
3. Listen for 10 minutes with nothing sending. Nothing heard, no lost samples.
4. Two boards a metre apart, low power: ping, a hundred times.
5. Every tool once.
6. Pull the power on each board, and check they find each other again.
7. The range walk, beside ESP-NOW.

Harmonics haven't been measured. Don't add an amplifier, and check the ACMA rules before using it outside the bench. The security hasn't been checked by anyone outside the project, so nothing real should depend on it yet.
