# First radio test, inside Ratcomms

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

The microwatts are a limit of how that project sets up the chip, not proof of what the chip can do. The same chip sends Wi-Fi at about 100 milliwatts. Its own notes put the strongest tone at about
-26 dBm, moving by about 10 dB from run to run, and say the setup skips a value that Espressif's own tone test uses. Things to try, in this order:

1. **Espressif's own tone test.** ESP-IDF has a certification API that sends a plain Wi-Fi tone with a power setting (`esp_phy_wifi_tx_tone`). Measure that first: it shows how strong a tone the chip gives when its
   maker sets it up. Its set-up is the one to copy.
2. **The full transmit gain, not just the tone's.** [esp-sdr-zephyr](https://github.com/cyber-murmel/esp-sdr-zephyr) picks from 18 steps covering 46 dB with the maker's `force_tx_gain()`. It treats the top step as
   +20 dBm, but that is assumed, not measured. Its code is GPL-3.0: use what it found out, and write our own.
3. **The I/Q engine**, if the tone can't be made strong.

Compare every step with an ESP-NOW packet from the same board, same place, on the same receiver. That comparison is the result; absolute milliwatts need proper gear. Go up a step at a time, stop at 20 dBm by
the maker's scale, send in short bursts and watch the chip's temperature: a tone that never stops works the output stage harder than Wi-Fi packets do. Check that hopping still works at each step. More power also means stronger
stray signals, so look for harmonics before going outside.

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
| Pip | 65536 / 30 MHz = 2.1845 ms, so neighbouring spots don't interfere. Work each start out from the beginning, so rounding never adds up |
| Command | 64 pips, about 140 ms |
| Pattern | Exactly `lorat/pattern.py`. Must match `tests/vectors.json` |
| PLL word | Low byte 64 to 191 for spots 0 to 127, so it never carries (a carry jumps 117 kHz). The original limits offsets to +-44 steps: widen that to fit, no further |
| Band | Whole signal inside 2402 to 2449 MHz, refused in the firmware as well as the app. Keep 1 MHz away from 2440 (the chip's own spur) |
| Key, slot | A made-up test key and a fixed slot number, both in the app. No clocks yet. Never a group's real key |

## What to build

**1. TX image.** The app sends it 64 spots, the band, the power and how often to repeat. It then sends by itself, so the phone can move to the other board. Once every 2 seconds, for 10 minutes at
most, then it stops for good until told again. Off at power-up, always.

**2. RX image.** The receiver as it is, streaming I/Q over USB. It must hold no transmit code, checked in the build as the original does.

**3. The detector, on the phone.** A Java copy of `lorat/detect.py`, plain Java with PC tests, using the same scores and pass mark rules. It tries start times a quarter of a pip apart and
shifts of half a spot, up to +-50 kHz, over one expected pattern. Once it has found the crystal error it only searches near it. The odds must count every combination it tries. If a phone can't keep up, record 10 seconds and
work through it after: say which it's doing. The radio gives its spectrum mirrored (LO minus RF), and has a DC spike in the middle: tune so the signal sits off centre, and test the mirroring.

**4. A page in the app:** Tools, "LoRat test (experimental)".
- Set up this board as sender, or as listener.
- Listener shows: heard or not for each command, score against the pass mark, crystal error in kHz, signal over noise, and the share heard out of those sent (the sender's 2 second beat says how many to expect).
- **Wrong key check:** the same recording scored against a different key. It must never pass.
- **Save recording** (I/Q, 10 seconds) and **Share results**, so a failed test can be worked on.
- Step-by-step, one thing at a time. Power the sender from its other USB port, so it stays on when the phone is unplugged.
- Says clearly: experimental, bench only, doesn't open anything.

**5. A walk test:** the share heard at each spot, next to an ESP-NOW result taken at the same places with the ordinary Link test.

## Testing before hardware

- `tests/vectors.json` passes in Java and in the sender's code.
- A made-up I/Q recording in the radio's own format (mirrored, 250 ksps, DC spike, noise, 24 kHz off, drifting 200 Hz a second) is found by the Java detector. The wrong key isn't.
- Java and Python give the same score on the same recording.
- The slot switching runs against a pretend board, including a pulled cable at each step.
- The normal firmware's tests and builds stay green.

## On the bench, in this order

1. Install on a **spare** board. Go back to Ratcomms. Its settings are still there. Do this before anything else.
2. Listener only, nothing sending: 10 minutes, nothing heard.
3. Both boards a metre apart, lowest power. Heard, and the wrong key not heard.
4. Turn the power up a step at a time, and write down signal over noise next to ESP-NOW's. See "Getting more power".
5. Other end of the house, then outside, beside ESP-NOW.

One of the projects behind this warns that this kind of thing may change a radio for good. **Spare boards only, never one from a working gate.** Harmonics haven't been measured. Keep tests short,
don't add an amplifier, and check the ACMA rules before using it outside the bench.

## Not in this job

ESP-NOW and LoRat on one board at once, real keys and time slots, the gate answering, relays, picking LoRat as a link, detection on the board itself.
