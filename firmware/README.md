# LoRat firmware

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

Firmware for the **ESP32-S3 N16R8** that uses LoRat as its only link. It's a copy of the Ratcomms board firmware's job (inputs, outputs, rules, peers) on top of esp32-sdr-trx's radio code, built with ESP-IDF 5.5 and no Arduino.

**By their logs, two real boards have locked and answered 126 of 129 pings in slow mode, but the lock still drops.** Most checks so far are on a PC, on two simulated boards and in Espressif's QEMU, which has no radio and no PSRAM. What went wrong on the way is in [the challenges thus far](../docs/CHALLENGES.md).

## How it's built

- Bare metal: no RTOS, no heap, and one interrupt, the timer that wakes a resting core (`sdr/rest.h`). ESP-IDF's own bootloader starts it. There's room for two firmwares, at 0x10000 and 0x310000 (`partitions.csv`), so a new one that doesn't work out is undone.
- Both cores capture the radio. `sdr/dsp_fast.c` cuts 16 million samples a second down to 250,000. It gives the same answers as esp32-sdr-trx's `dsp.c`, bit for bit, for half the work.
- Between captures core 0 feeds the samples to the receiver (`../receiver`, used as it is), and core 1 adds up patterns while a message is read. Spare time goes to the patterns for the next time slots. Then the cores rest.
- In the breaks core 0 answers the console and runs the board's job.
- The patterns are made with the chip's SHA unit. At start-up it checks them against `tests/protocol-vectors.json` and says so on the console.
- The first-byte patterns (640 KB a slot, three slots) and the receiver's scores live in the 8 MB of PSRAM.
- Sending: the PHY's test tone, stepped to each spot (457.76 Hz apart) by the PLL's low byte, one tone every 2.1845 ms.
- Settings are kept in two copies at 0x9000 and 0xA000, each with a counter and a checksum, so a power cut while saving loses at most the last change.
- `info` says `"link":"lorat"`. Ratcomms commands that can't work over LoRat answer with a plain reason.

## Safety

- Transmitting is off at power-up until the board has a peer. It starts at 0 dBm, goes up 2 dB a step (by the chip maker's scale, not measured) and stops at 20 dBm.
- It refuses anything outside 2402 to 2449 MHz, and within 1 MHz of 2440 MHz.
- Test tones last 2 seconds at most. Range test runs stop after 10 minutes.
- It checks the chip's temperature every 10 seconds and stops sending above 75 °C.
- Outputs are off at boot. An RX doesn't switch any output over LoRat until "Let LoRat switch outputs" is on for it; until then it counts what it would have done.
- GPIO 19, 20 and 26 to 37 are refused (USB, flash and PSRAM on the N16R8).
- No keys or random bytes go to the console or the logs.

## Build and check

The PC tests need only a C compiler and `make`. The firmware needs ESP-IDF v5.5: [Espressif's guide](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/get-started/) shows how to install it.

```
make -C firmware/pc test        # PC: JSON, vectors, console on a simulated board, Ratcomms router and rules, two simulated boards
. $IDF_PATH/export.sh           # ESP-IDF v5.5 (the espressif/idf:v5.5.5 container has it)
make -C firmware                # build/lorat.bin and how full the chip is (build/fill.txt)
make -C firmware flash-image    # build/lorat-esp32s3-n16r8.bin: flash at 0x0
make -C firmware qemu-test      # boots it in QEMU and checks the console, settings and SHA unit
```

The two simulated boards (`pc/twoboards`) send 1,000 messages of every kind at 5 dB above the noise, with the crystals off both ways. CI runs it. The last run before release: all 11,000 answered, none read wrong, none acted on twice.

## How full it is

| Part | Used | Of | |
|---|---|---|---|
| Flash code | 83 KB | 1 MB | 8% |
| Core 0 code (fast RAM) | 24 KB | 28 KB | 86% |
| Core 1 code (fast RAM) | 5.8 KB | 6 KB | 97% |
| Data and the receiver | 97 KB | 100 KB | 96% |
| SRAM2 | 31.8 KB | 32 KB | 99% |
| Stacks, console, sample feed | 22.5 KB | 24 KB | 93% |
| Capture banks | 256 KB | 256 KB | 100% (by design) |
| PSRAM | 2.1 MB | 8 MB | 26% |

**Where things go matters.** Core 0's code and the first 36 KB of its data are in one block of memory, which does one thing at a time. `lorat.ld` keeps everything used for every sample out of that block.

The fast RAM is nearly full. Anything new should go in flash or PSRAM. `build/fill.txt` has the numbers for each build.

## Being tried

- **The light:** steady green is locked, slow blue is looking, blue and green in turn is waiting to be heard, fast orange is a dropped lock, slow purple is not set up, slow red is a radio that didn't start, and two red flashes is too hot. A white blink each second is counting down to a restart. A white flash is a message coming in.
- **At night** the light is dim, from 8 PM to 7 AM. `{"cmd":"light","night_from":1200,"night_to":420}` changes the hours, in minutes since midnight. The same number twice means never. It needs the time: a phone or a PC gives it with `{"cmd":"time","local":...}`, in seconds since 1 January 2020 local time, and the board passes it on to its peers.
- **Automatic power and gain** (`{"cmd":"set","lorat":{"auto":1}}`: 0 off, 1 watch, 2 on). Off as it comes, and best left off. See [PROTOCOL](../docs/PROTOCOL.md#automatic-power-and-gain).
- **Restart and start from scratch** (`{"cmd":"lorat","do":"restart"}`, with `"who"` as `peer`, `me` or `both`, and `"scratch":1` to forget the frequencies too): see [PROTOCOL](../docs/PROTOCOL.md#restarting-a-peer)
- **Full reports** (`{"cmd":"lorat","do":"reports"}`, with `"now":true` to ask every peer for one, or `"day":true` and a `"node"` for its last day). `{"cmd":"set","lorat":{"report_min":15}}` asks every 15 minutes. Off as it comes. Only tried on simulated boards: see [PROTOCOL](../docs/PROTOCOL.md#full-reports).
- **The receive filter** is set to what the chip works out for itself at start-up. It used to be at its widest: see [the challenges log](../docs/CHALLENGES.md#33-the-receive-filter-was-wide-open). For tests, `{"cmd":"lorat","do":"receiver"}` says what the filter and gain stages are, and `"filter"` (0 to 60), `"coarse"` and `"fine"` change them until the next restart.
- **A peer's power and gain** (`{"cmd":"lorat","do":"levels"}`, with `"dbm"` or `"gain"` to set them). A new setting goes back by itself if no ping is answered in 300 seconds: see [PROTOCOL](../docs/PROTOCOL.md#setting-a-peers-power-and-gain).
- **The pilot carrier** (`{"cmd":"lorat","do":"pilot"}`, or its page in the app, which shows it live). Finds the peer with a plain tone in front of each "lost". A board that has never heard a peer starts it by itself, and stops once they're locked. Start it on both boards. It stops by itself after 10 minutes. See [the protocol](../docs/PROTOCOL.md#signal-acquisition).


## The black box

Each board saves what it sees every 5 seconds: the chip's temperature, how far apart the two frequencies are, the SNR, where it's listening, whether it's locked, and what was sent, heard and missed. It's kept through restarts and flat batteries, for about the last 90 hours the board was on. At most the newest 70 seconds are lost when the power goes.

Read it over USB into a spreadsheet file, with the app closed:

```
python3 tools/blackbox.py /dev/ttyACM0 walk.csv
```

It holds no messages, names or keys. It does show when the board was on, and at what times if it knew them. Anyone holding the board can read it.

## Not done

- **Following a crystal as it warms up.** Answers are read at one fixed shift, from where the peer was last heard. If it moves, answers are missed until the peer's next message is heard, or five misses in a row start the search again.
- **Wi-Fi packets for the signal report.** Use Espressif's `cert_test` for that step.
- **The gap between send and listen** stays at 60 ms. The real turnaround is measured and shown, but not used yet.
- **The decimator's delay** isn't corrected for in the timing.
- Not carried over LoRat: the relay finder, alarms, readings, sequences, card readers and swapping a dead board.
- A warm restart (`reboot`) hangs in QEMU. A power cut works. Unchecked on a board.

## Can only be checked on a board

- PSRAM start-up (40 MHz, no timing tuning). If it fails, the board says "no PSRAM" and won't send.
- Whether the radio starts, the tone's real power, the spots' real spacing and the turnaround time.
- Whether the capture keeps up with the receiver on real sound, and how busy the chip is (`stats`).
- The temperature reading and the light.
- Installing with the app and going back with the Ratcomms app.
