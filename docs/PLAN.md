# Plan

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

One step at a time. Each has a pass mark. If a step fails, stop and rethink before the next.

## Plain ESP32-S3, 2.4 GHz

LoRat has its own firmware and its own app: see [the build](FIRMWARE-BUILD.md).

- [ ] **1. Walk test ESP-NOW long range, outside.** Pass: a real distance to beat.
- [x] **2. Simulate it.** Pass: false triggers rare enough to trust. First pass done. Still to add: echoes, and two TX boards at once.
- [ ] **2a. How strong is the tone?** [Experiment 1](experiments/01-tone-power.md), before building anything else. Pass: no more than 20 dB weaker than the same board's Wi-Fi.
- [ ] **3. One tone from an S3.** Pass: it stays inside 2400 to 2483.5 MHz, and its power is known. Needs a receiver that reaches 2.4 GHz.
- [ ] **4. Fixed pattern, S3 to S3.** Pass: the second board finds the pips by itself, with no PC. [By our estimate](S3-SPEED.md) an S3 can just keep up.
- [ ] **5. The real HMAC pattern.** Pass: the RX acts on the right key; wrong keys, old recordings and flooding never work.
- [ ] **6. Range test.** Pass: 3 times as far as ESP-NOW outside and twice as far indoors, same spot and day, with 99 in 100 commands landing within five tries for both. Set 23 December 2026, before any test.

## LR2021, 915 to 928 MHz

- [ ] **A. One board.** Pass: chip version 1.24, and raw listening works.
- [ ] **B. One tone.** Pass: stays inside the band, power known.
- [ ] **C. Hop it.** Pass: 128 spots, 1 ms each. Raw sending has only been shown to follow about 20 kHz, and the pattern is 128 kHz wide. If it can't, find a narrower pattern.
- [ ] **D. Two boards.** Pass: the other one finds the pips by itself.
- [ ] **E. Range test beside the plain S3.** The better one becomes the LoRat board.

## Not worked out yet

The [draft protocol](PROTOCOL.md) proposes answers to most of these. They stay here until they're agreed.

- **Time slot length.** Longer than the worst clock difference between boards. The RX checks one slot either side.
- **Each slot used once per command.** Without this, a recording works until its slot runs out.
- **The answer.** The RX's "done" is a pattern of its own, and needs its own key or command name.
- **Lost clocks.** A safe way to get back in step after a power cut.
- **Finding the crystal error quickly.** Listening within 3.5 kHz [fits on a plain S3, on paper](S3-SPEED.md). Heat may move the crystals further than that.

## Rules

- Each device has its own key. The key is never sent, and real keys never go in this repo.
- Commands set a state ("on"), never swap it.
- Stay in the licence-free bands. Check the local rules before using an antenna.
