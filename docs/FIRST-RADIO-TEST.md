# First radio test, inside Ratcomms

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

> **Replaced, 23 December 2026.** The build is now [the LoRat firmware](../firmware/README.md). Kept for its evidence on [transmit power](#getting-more-power), which still stands.

The job: send LoRat's tones from one plain ESP32-S3 (N16R8), hear them on another, and run it all from the Ratcomms app.
This answers one question: **does it work on real radios, and how far?** It doesn't control anything.

## What we know already

[esp32-sdr-trx](https://github.com/jochenhammes/esp32-sdr-trx) (0BSD licence) does both halves on a plain ESP32-S3. Read its `docs/internals.md`, `docs/transmitter.md` and
`docs/research/TX-RESEARCH.md` first. Build on commit `e1aebbf`, and keep its NOTICE and licence with the code. These are its measurements, on one or two boards:

- **Listening:** 250,000 samples a second, no gaps, about +-100 kHz wide, sent over the board's own USB port.
- **Sending:** the chip's Wi-Fi test tone, moved in frequency 40,000 times a second, in steps of 457.76 Hz.
- **Power: some microwatts**, give or take 10 dB. ESP-NOW sends up to about 100 milliwatts.
- **It takes over the whole chip:** both cores, 256 KB of memory and the radio, built bare with ESP-IDF 5.5. It can't share a program with Wi-Fi, ESP-NOW or Bluetooth.

**So don't expect it to beat ESP-NOW yet.** By rough sums LoRat hears signals 30 dB or more weaker, but this way of sending is roughly 40 dB weaker. It could land either side. Finding out how
much power the chip can really give is the main point. The other way to send, the I/Q playback engine (Stage 6 in the research notes), is for later.

## Getting more power

The microwatts come from one project's rough estimate, not from a limit of the chip. The evidence that there's more, checked 23 December 2026:

| What | Shows | How good is it |
|---|---|---|
| Espressif's `cert_test` example (ESP-IDF, lists the ESP32-S3): `wifiscwout -e 1 -c 1 -p 0` prints `pwr=20-0.0` | Its maker calls this tone 20 dBm, less the attenuation asked for | A label, not a measurement |
| ESP32 forum, topic 846: 15.68 dBm (37 mW) from the same command, at the antenna plug, on a spectrum analyser | The tone really is strong | Measured, but on the original ESP32 |
| esp-sdr-zephyr: an S3 at its **weakest** of 18 gain steps arrived at an SX1280 at about -43 dBm over the air. The steps cover 46 dB | Even with nothing lost in the air, which can't happen, the top step is over +3 dBm (2 mW) | Measured at the bottom step. The 46 dB is from the maker's table, partly measured. Its own waveform, not the tone |
| esp32-sdr-trx: about -26 dBm at the strongest | The one result against | Uncalibrated receiver, moved about 10 dB from run to run |

**What the compiled library shows** (`espressif/esp-phy-lib` at `cecd9b9`, S3). Espressif's test does `rftest_set_chan()`, `txcal_debuge_mode()`, then `start_tx_tone_step(1, 0, att, 0, 0, 0)` with
`att = max(asked + 40 - (signed low byte of 0x60006004), 0)`, in quarter dB. esp32-sdr-trx uses the last two calls as well, but only allows `att` 64 to 127, so it's at least 6 dB down if that byte is near 0. It also tunes
its own way instead of calling `rftest_set_chan()`. Its research branch found the analog gain (PBUS 5,1 and 5,3) sitting at 119, and the chip's own power sensor reading about five times higher at 127.
That doesn't explain the whole gap. The rest is either its set-up or its estimate, and only a measurement will tell.

**Read again, 23 December 2026.** We went through what that test really does, call by call. None of this has been tried on a board.

- **Setting the channel does one thing that matters here: it tunes the output stage.** There's one setting for low channels, one for middle and one for high, found by the start-up calibration. LoRat and esp32-sdr-trx both stayed on the one for channel 11, where the library starts. LoRat now picks the right one for its own frequency. The transmit gains are already loaded at start-up.
- **The amplifier isn't turned right up, even in Espressif's test.** The library has a table of 18 gain steps, strongest first. The tone uses the ninth: amplifier code 119, no extra gain before it. By that table the top step is 13.75 dB stronger. Turning the amplifier alone to 127 is 5.75 dB of that, and esp32-sdr-trx saw its power sensor read about five times higher when it did.
- **esp32-sdr-trx stopped at 64, and LoRat goes to 40:** about 6.5 dB more.
- **The chip can check itself.** It has a power detector on the transmit side, and the library uses this same tone to calibrate Wi-Fi's power with it. It gives a number to compare, not milliwatts at the antenna. Since then we've worked out how to put it on Espressif's dBm scale: see [the first challenge](CHALLENGES.md#1-is-the-tone-strong-enough).
- **esp32-sdr-trx measured at 2350 MHz,** below the Wi-Fi band the chip is tuned for. That may have cost it some power too.

- **The level goes further too.** Espressif's test stops at 40, but the library's own calibration goes down to 0. That's 10 dB more, if the signal doesn't clip first.

**Adding it up, on paper:** 2.5 microwatts, plus 6.5 dB, 13.75 dB and 10 dB, is about 2.6 milliwatts. That's past the 1 milliwatt we need, but it assumes nothing runs out of room on the way, and the amplifier probably will. The 2.5 microwatts could itself be 10 times too high or too low.

**Update, 28 December 2026.** On Espressif's own scale, our TX reads about 19.6 dBm, or 92 mW, with no boost at all. So the sum above looks far too low, and boost hardly helps. It's the chip's own reading, not one at the antenna: see [the first challenge](CHALLENGES.md#1-is-the-tone-strong-enough).

**All of it is in the firmware.** "Find the strongest setting" steps through 21 settings and reads the detector for each. The best one can then be used for messages.

**Listening matters as much as sending.** The first LoRat firmware listened at gain 24, left over from esp32-sdr-trx's bench settings. Its own receiver runs at 60, which has about ten times (20 dB) more noise on its samples, so the radio's noise is what limits it and not the converter. LoRat now uses 60, and it can be set from 35 to 76.
That project also found its receiver 16 to 20 dB less sensitive than a PlutoSDR at a gain of about 70, so there may be more to find here. Part of it was the receive filter, which both projects had at its widest: see [33](CHALLENGES.md#33-the-receive-filter-was-wide-open).

**Other ways in, now built.** None of them has been tried on a board.

1. **Slow mode.** Every tone is held four times as long. The receiver adds up the four spectra, so it needs about 4 dB less signal on two simulated boards. A command and its answer take about 2 seconds.
2. **The radio's own packet power.** The tone can also be made with the transmitter forced on as it is for a real Wi-Fi or Bluetooth packet, with the gains the start-up calibration worked out for full power. Espressif's library does the same in two of its tests. "Find the strongest setting" tries four of these.

**Not built:** steering the PLL while a real Bluetooth packet plays. Packets come from Espressif's closed Bluetooth software, which needs the whole chip and won't run beside LoRat's receiver. The transmitter settings are the same ones as in 2. The I/Q engine is still there too, at about the same strength as the tone.

**Listening had two faults that would have stopped it working at all.** The board stops listening every 50 ms to look after everything else, and it used to throw away what it had heard so far. A listen-up takes 140 ms, so it never heard one. It also lost its place while waiting for an answer. The simulated boards listened without breaks, so every test passed. They now take the same breaks as a real board.

**So measure power first, before building anything else:** [test 1](experiments/01-tone-power.md) says how. Things to try, in this order:

1. **Espressif's own tone test**, unchanged, against ESP-NOW or `esp_tx` packets from the same board. It shows what the chip gives when its maker sets it up. That set-up is the one to copy.
2. **The full transmit gain**, with the maker's `force_tx_gain()`. esp-sdr-zephyr's code is GPL-3.0: use what it found out, and write our own.
3. **The I/Q engine**, if the tone can't be made strong.

**Pass:** the tone is within 20 dB of the same board's Wi-Fi packets, on the same receiver in the same place. LoRat hears roughly 30 dB weaker signals, so that leaves it about 10 dB ahead of ESP-NOW.
**If it's more than 30 dB down, stop:** a plain S3 won't beat ESP-NOW this way, and the LR2021 is the better board.

Go up a step at a time, stop at 20 dBm by the maker's scale, send in short bursts and watch the chip's temperature: a tone that never stops works the output stage harder than Wi-Fi packets do. Check that hopping
still works at each step. More power also means stronger stray signals, so look for harmonics before going outside.

## How it fits into Ratcomms

It can't be part of the normal firmware image. It's a second image that the Ratcomms app carries and installs, on the N16R8 board only:

- Built in RATCOMMS by its own workflow job, in the `espressif/idf:v5.5.5` container, from a folder of its own (`lorat/`). The normal firmware doesn't change and must build exactly as before.
- Released and bundled with the app beside the normal firmware. If the LoRat build fails, the normal release still goes out.
- Installed over USB into the **second** app slot, by picking that slot. The normal firmware, settings, keys and groups stay on the board untouched. **Back to Ratcomms** picks the first slot again.
- Check first that the installed bootloader (from Arduino core 2.0.17) starts an image like this. If it doesn't, stop and say so: don't replace bootloaders on people's boards.
- If the board is running from its second slot (after an update over Bluetooth or through the TX), the app moves the normal firmware to the first slot first, or refuses and says why. Never overwrite the only copy.
- If the app is closed or crashes half way, the board must still be recoverable from the app over USB.

## The signal for this test

The steps the chip can make decide the numbers. They replace the 1 kHz and 1 ms in the brief for this test only.

| | |
|---|---|
| Spots | 128, one PLL step apart: 30 MHz / 65536 = 457.76 Hz. About 59 kHz wide |
| Tone | 65536 / 30 MHz = 2.1845 ms, so neighbouring spots don't interfere. Work each start out from the beginning, so rounding never adds up |
| Command | 64 tones, about 140 ms |
| Pattern | Exactly `lorat/pattern.py`. Must match `tests/vectors.json` |
| PLL word | Low byte 64 to 191 for spots 0 to 127, so it never carries (a carry jumps 117 kHz). The original limits offsets to +-44 steps: widen that to fit, no further |
| Band | Whole signal inside 2402 to 2449 MHz, refused in the firmware as well as the app. Keep 1 MHz away from 2440 (the chip's own spur) |
| Key, slot | A made-up test key and a fixed slot number, both in the app. No clocks yet. Never a group's real key |

## What to build

**1. TX image.** The app sends it 64 spots, the band, the power and how often to repeat. It then sends by itself, so the phone can move to the other board. Once every 2 seconds, for 10 minutes at
most, then it stops for good until told again. Off at power-up, always.

**2. RX image.** The receiver as it is, streaming I/Q over USB. It must hold no transmit code, checked in the build as the original does.

**3. The detector, on the phone.** A Java copy of `lorat/detect.py`, plain Java with PC tests, using the same scores and pass mark rules. It tries start times a quarter of a tone apart and
shifts of half a spot, up to +-50 kHz, over one expected pattern. Once it has found the crystal error it only searches near it. The odds must count every combination it tries. If a phone can't keep up, record 10 seconds and
work through it after: say which it's doing. The radio gives its spectrum mirrored (LO minus RF), and has a DC spike in the middle: tune so the signal sits off centre, and test the mirroring.

**4. A page in the app:** Tools, "LoRat test (experimental)".
- Set up this board as sender, or as listener.
- Listener shows: heard or not for each command, score against the pass mark, crystal error in kHz, signal over noise, and the share heard out of those sent (the sender's 2 second beat says how many to expect).
- **Wrong key check:** the same recording scored against a different key. It must never pass.
- **Save recording** (I/Q, 10 seconds) and **Share results**, so a failed test can be worked on.
- Step-by-step, one thing at a time. Power the sender from its other USB port, so it stays on when the phone is unplugged.
- Says clearly: experimental, bench only, doesn't switch anything.

**5. A walk test:** the share heard at each spot, next to an ESP-NOW result taken at the same places with the ordinary Link test.

## Testing before hardware

- `tests/vectors.json` passes in Java and in the sender's code.
- A made-up I/Q recording in the radio's own format (mirrored, 250 ksps, DC spike, noise, 24 kHz off, drifting 200 Hz a second) is found by the Java detector. The wrong key isn't.
- Java and Python give the same score on the same recording.
- The slot switching runs against a simulated board, including a pulled cable at each step.
- The normal firmware's tests and builds stay green.

## On the bench, in this order

1. Install on a **spare** board. Go back to Ratcomms. Its settings are still there. Do this before anything else.
2. Listener only, nothing sending: 10 minutes, nothing heard.
3. Both boards a metre apart, lowest power. Heard, and the wrong key not heard.
4. Turn the power up a step at a time, and write down signal over noise next to ESP-NOW's. See "Getting more power".
5. Other end of the house, then outside, beside ESP-NOW.

One of the projects behind this warns that this kind of thing may change a radio for good. **Spare boards only, never one that's in use.** Harmonics haven't been measured. Keep tests short,
don't add an amplifier, and check the ACMA rules before using it outside the bench.

## Not in this job

ESP-NOW and LoRat on one board at once, real keys and time slots, the RX answering, relays, picking LoRat as a link, detection on the board itself.
