# Building the LoRat firmware

**The job:** the **LoRat firmware**, with everything in [the protocol](PROTOCOL.md). It lives in this repo, in `firmware/`, and is set up and used from the Ratcomms app. Agreed 23 December 2026. Nothing here has run on a real board yet.

## Decided

- **Two separate firmwares.** **Ratcomms** stays exactly as it is. **LoRat (experimental)** is its own thing, in its own repo, and LoRat is its only link. A board has one or the other.
- **The same app** for both. It sees which firmware a board has and shows the right screens.
- **ESP32-S3 N16R8 only.** It needs the 8 MB of extra memory. Other boards say why they can't.
- **USB only.** LoRat takes the whole radio, so Bluetooth and Wi-Fi are off. Setup, updates and tools go over the cable.
- **Plain ESP32-S3s only.** No other radio chip.
- **The whole protocol,** not a cut-down test. The Link test and the other Ratcomms tools should work over it where they can.
- **It doesn't switch outputs until told to.** Each RX has **Let LoRat switch outputs**, off to start with. Until then it shows what it would have done. Turning it on needs a red hold-to-accept page that says it's untested and not reviewed.
- **Never on vehicle jobs, and never for hold-to-run inputs.** It's too slow, and unproven.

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

| Repo | What goes in it |
|---|---|
| **LoRat** (this one) | The firmware, in `firmware/`, using `receiver/` as it is. Built and tested by its own workflow in the `espressif/idf:v5.5.5` container, and released as `lorat-fw-b<run>` |
| **RATCOMMS** | Only the app: installing it, setup and the tools. The app's build picks up the newest `lorat-fw-b*` release, the way it already does for its own firmware |


- **The Ratcomms firmware doesn't change at all.** Its source, images and version stay as they are. If there's no LoRat release to pick up, the app still builds without it.
- **Putting it on:** over USB, from the same place as now. On an N16R8, Install asks which: **Ratcomms** or **LoRat (experimental)**. It wipes the board and installs the full image, the same way Install already works.
- **Going back:** the same, picking Ratcomms.
- Say before installing that everything on the board is wiped, and that it's set up again afterwards from what the phone remembers. Refuse if this phone doesn't hold the board's group, so nobody loses a key by accident.
- The two never mix. The app won't offer a LoRat board a normal update, or the other way round, and says plainly when a TX and its RX are on different firmwares.

- It speaks the same JSON console over USB as the normal firmware, so the app's own screens work. `info` says `"link":"lorat"`. A command it can't do answers with a plain reason, not silence.
- Inputs, debouncing and outputs should come from the normal firmware's own files where they have no Arduino in them (`router.*` is already tested on a PC). Don't write a second set of rules, and don't copy them: bring RATCOMMS in as a git submodule at a pinned commit.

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

**Everything goes out together:** one LoRat firmware release, then one Ratcomms app release that carries it. The order below is only the order to write it in. Work on a branch in each repo and merge once, when all of it is done and green.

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
The normal setup screens, with LoRat as the only link. Pairing is done with both boards on the cable, one after the other, or with a code shown in the app. The pair's key is made from the group's key as the protocol says. Inputs on the TX become `input`
messages. The RX uses the same map of inputs to outputs as any other link.

**5. The tools.** See the table.

## Tools

| Tool | Over LoRat |
|---|---|
| **Link test** | As now: press inputs or send test messages, see what each RX got. Adds signal above noise both ways, tries used, and round trip time |
| **Range test** | Walk away from the RX. It sends all the time and keeps a list: share heard first try, share after five tries, signal, and GPS if it's on. **No distance in metres from the radio:** that needs Wi-Fi. Say so |
| **Same walk, ESP-NOW** | The Range test can run the same walk on boards with the normal firmware, and put the two side by side. The aim: 3 times as far outside, twice as far indoors, 99 in 100 after five tries |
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
- The normal firmware's tests and builds stay green, and its images are the same as before.

## On the bench, in this order

**Spare boards only.** One of the projects behind this warns that this kind of thing may change a radio for good.

1. Install LoRat on one board, then go back to Ratcomms and set it up again from the phone.
2. The loudness test. **If the tone is more than 30 dB weaker than Wi-Fi, stop here.**
3. Listen for 10 minutes with nothing sending. Nothing heard, no lost samples.
4. Two boards a metre apart, low power: ping, a hundred times.
5. Every tool once.
6. Pull the power on each board, and check they find each other again.
7. The range walk, beside ESP-NOW.

Harmonics haven't been measured. Don't add an amplifier, and check the ACMA rules before using it outside the bench. The security hasn't been checked by anyone outside the project, so nothing real should depend on it yet.
