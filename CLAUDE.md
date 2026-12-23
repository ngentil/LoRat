# LoRat

Simulation and reference code for a new radio format. Read `README.md`, then `docs/PLAN.md`.

- **Be honest about status.** Say simulated, measured or on air, whichever it really is. Tick a step in the plan only when its pass mark is met; steps with hardware are ticked by the owner.
- **Tests are written up in `docs/experiments`**, following the rules there: the guess is pushed before the test, never edited after, every run published, failures too. Keep them down to earth: no "hypothesis", "scientific method" or talking the project up.
- **The pattern is fixed by `tests/vectors.json`.** Changing it breaks every other version, so agree it first.
- **The detector must stay blind to the pattern** until it ranks. Anything done to the signal before that can't depend on which spots are expected, or the false trigger odds no longer hold.
- After changing `lorat` or `sim`: run the tests, `python -m sim.simulate`, `python -m sim.figures`, then update the numbers in the README and the brief.
- `receiver/rx.c` must agree with `lorat`. After changing the pass marks: `python -m receiver.tables`, `python -m sim.receiver`, then the bench (`docs/S3-SPEED.md`). `s3.S` and `plain.c` must give identical answers: the bench checks.
- The brief is built by `docs/brief/make.py` (needs reportlab). Look at the pages after rebuilding.
- **Call the boards TX and RX.** Don't assume the reader has a gate: a gate is only ever one example of what an RX can switch. Use "on" as the example command.
- This repo is public: no real keys, places, names or addresses. Plain words, short sentences.
- Leave third-party code out unless its licence has been checked.
