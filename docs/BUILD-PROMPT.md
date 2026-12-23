# Build prompt

STOP and cancel any LoRat work you're doing now, and ignore every earlier message about it. If you've put anything about LoRat in ngentil/RATCOMMS, remove it: branches, code, docs, workflows and change notes. After that, don't touch RATCOMMS.

Then do this instead: make LoRat a clone of Ratcomms. Copy the Ratcomms app and firmware into ngentil/LoRat, take out all the other links (ESP-NOW, LoRa, Bluetooth, cable link), and make LoRat the only link. Everything else should look and work like Ratcomms. Run it as a background task.

Pull the repos and read first, in this order:

1. LoRat `CLAUDE.md`, then LoRat `docs/FIRMWARE-BUILD.md`: this is the job. Follow it exactly
2. LoRat `docs/PROTOCOL.md`, `docs/S3-SPEED.md`, `receiver/`, `tests/vectors.json`
3. RATCOMMS `CLAUDE.md`: how the code you're copying works
4. The "Getting more power" part of LoRat `docs/FIRST-RADIO-TEST.md`, and `docs/experiments/01-tone-power.md`
5. esp32-sdr-trx `docs/internals.md`, at commit `e1aebbf`

Everything goes out together: one LoRat firmware release, then one LoRat app release that carries it. Work on a branch and merge once, when all of it is done and every build and test is green. Don't wait for me along the way. If a part can't be done, finish the rest, say plainly what's missing, and don't fake it.

## Rules

- Copy the code. No submodule and no shared code.
- ESP32-S3 N16R8 only. No other radio chips. Everything is over USB, because LoRat takes the whole radio.
- App id `app.lorat`, name LoRat. It must install beside Ratcomms on the same phone, so change the content provider authority and anything else that would clash.
- Same signing key as my other apps, from the `KEYSTORE_BASE64` secret. If it isn't in the LoRat repo, build everything else and tell me to add it.
- Take out what can't work without the other radios, and vehicles. Leave no dead buttons.
- Keep the Ratcomms tools that can work: link test, range test, stats and so on. Add ping, signal, status, time, roll call, dummy messages and the loudness test.
- The whole LoRat protocol, not part of it.
- Installing LoRat wipes the board: warn first, with hold to accept. Going back is done with the Ratcomms app.
- It doesn't switch any output until "Let LoRat switch outputs" is turned on for that RX.
- Transmitting is off at power-up. Start at low power. Refuse anything outside 2402 to 2449 MHz.
- Use the chip's SHA unit for the patterns, and have the board log how busy it is, as the job says.
- Use `receiver/` as it is. If you find a bug in it or in the protocol, fix it with a test.
- The repo is public: no real keys, places or names.
- Check the licence of any code you bring in. Keep esp32-sdr-trx's notice and licence.
- Update LoRat's README and CLAUDE.md, and start a new CHANGES.txt for the app. Mark nothing as tested: only I do that. Don't write results into the experiment pages.

## When you finish

Tell me: the firmware and app versions, what you couldn't do, what you couldn't check without a board, how full the chip and its memory are, and only the first bench step.
