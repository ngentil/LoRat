# LoRat

Simulation and reference code for a new radio format. Read `README.md`, then `docs/PLAN.md`.

- **Be honest about status.** Say simulated, measured or on air, whichever it really is. Tick a step in the plan only when its pass mark is met; steps with hardware are ticked by the owner.
- **Tests are written up in `docs/experiments`**, following the rules there: the guess is pushed before the test, never edited after, every run published, failures too.
- **Keep the challenges log going.** After every board test, and every fix or improvement, whether it came from a board or from simulation, update these in the same push, without being asked:
  - `docs/CHALLENGES.md`: the full technical detail. What happened, the cause, the fix, how far it's been checked, and the commit. Update the entry if there is one, or add the next number and a row in the table. Change the "up to" date. Keep solved ones and fixes that didn't work.
  - `README.md`, "Challenges thus far": the short version, a list with a plain line or two each. Keep it to about eight, the ones that matter most now.
  - `README.md`, "Roadmap", the status lines, and "Next up" in `docs/PLAN.md`, if the test changed what's next or what's true.
  - `docs/RESULTS.md`, simulated against real boards: fill in "Real boards" when a board's log shows it, and add an entry for each new improvement. Update "Results so far" in the README if a headline changed.
  - Mark simulated work as simulated. For anything about a real board, use only what the owner reports or a board's log shows. Never write as if LoRat is finished.
- **The pattern is fixed by `tests/vectors.json`.** Changing it breaks every other version, so agree it first.
- **The detector must stay blind to the pattern** until it ranks. Anything done to the signal before that can't depend on which spots are expected, or the false trigger odds no longer hold.
- After changing `lorat` or `sim`: run the tests, `python -m sim.simulate`, `python -m sim.figures`, then update the numbers in the README and the brief.
- `receiver/rx.c` must agree with `lorat`. After changing the pass marks: `python -m receiver.tables`, `python -m sim.receiver`, then the bench (`docs/S3-SPEED.md`). `s3.S` and `plain.c` must give identical answers: the bench checks.
- The brief is the design only: what and why. No test status in it, as that goes out of date. It points to the README and `docs/CHALLENGES.md`.
- The brief is built by `docs/brief/make.py` (needs reportlab). Look at the pages after rebuilding.
- The boards are called TX and RX. The example command is "on".
- This repo is public: no real keys, places, names or addresses. Plain words, short sentences.
- Use standard radio terms, and the words in `docs/GLOSSARY.md`, in the docs and the app. A new thing gets a line there, and in the app where it's shown.
- Leave third-party code out unless its licence has been checked.

- The README reads like a wiki page: what it is, downloads, getting started, how it works, results, problems, roadmap, documents, source. Keep new detail in `docs`, not there.
- The README is read on phones: lists, not tables. It should sound like a person wrote it: plain, but still technical. Every example in it must run as written.
- The README's downloads are built by `tools/downloads/make.py` and attached to each app release. Their names must stay the same, or the links break.
- The web flasher is `tools/webflasher`, published by `pages.yml` with the newest firmware. Its checks and choices match `tools/downloads/flasher/flash.py`: change both.

## Firmware and app

- `firmware/` and `lorat-app/` are copies of Ratcomms (ngentil/RATCOMMS), not shared code. Never change RATCOMMS from here.
- ESP32-S3 N16R8 only, USB only. No other radio chip, no Bluetooth, ESP-NOW, LoRa, cable link, gateway or vehicles. Leave no dead buttons.
- Keep the safety rules: transmitting off at power-up, start low, 2402 to 2449 MHz kept 1 MHz from 2440,
  test tones 2 s at most, test runs 10 minutes at most, outputs untouched until "Let LoRat switch outputs" is on for that RX.
- `firmware/sdr` is esp32-sdr-trx (0BSD): keep its `LICENSE` and `NOTICE`, and mark LoRat's changes.
- Checks: `python -m pytest`, `make -C firmware/pc test`, `sh lorat-app/pctest/run.sh`, and `make -C firmware qemu-test` (needs
  ESP-IDF 5.5 and Espressif's QEMU). The app itself only compiles in CI (`.github/workflows/app.yml`).
- Releases: `firmware.yml` publishes `lorat-fw-b<run>` from main, then `app.yml` bundles it and publishes `lorat-app-v0.<run>`.
- Nothing is marked as tested on a board: only the owner does that. Don't write results into the experiment pages.
- Add each app change to `lorat-app/CHANGES.txt`, newest first.
