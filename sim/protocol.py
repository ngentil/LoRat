# SPDX-License-Identifier: AGPL-3.0-or-later
"""Simulates the draft protocol in docs/PROTOCOL.md: listen up (named "call" in here), command, answer and typed text.

    python -m sim.protocol            # about five minutes; writes results/protocol.json

Same limits as sim.simulate: no walls, echoes or real radios. Each block and each try gets its own noise, but in real life
a bad spot stays bad, so several tries help less than this says.
"""
import json

import numpy as np

from lorat import PIPS, Detector, pattern
from lorat.detect import YEAR

from .simulate import KEY, OUT, SLOT, energies, noise, scores, sent

PIP_S = 65536 / 30e6          # the S3's pip, in seconds
SPOT_HZ = 1 / PIP_S
GAP_S = 0.010                 # turning a board round from sending to listening: a guess until it's measured
PLACES = 9                    # 3 start times x 3 shifts, checked once a call has shown where to look
COMMANDS, NUMBERS, TRIES, ANSWERS = 25, 4, 5, 4   # 8 default, 10 of your own, 5 tools, plus text and custom
LETTERS = 256 * 2             # any byte, last or not
SLOTS = 3
DRIFT_HZ = 2000               # how far a crystal wanders once the other board's error is known


def mark(odds):
    """A detector whose pass mark lets one check in 1/odds through by luck."""
    return Detector(1 / (odds * YEAR), 1)


def block(*parts):
    return pattern(KEY, "/".join(["v1", "remote>gate", *map(str, parts)]), SLOT)


def letters_read(db, det, n):
    """Send random letters, check all 512 patterns each could be. Returns (right, wrong, not sure)."""
    cands = np.array([block("text", 0, 0, 3, "68656c", f"{b:02x}", m) for b in range(256) for m in ("more", "last")])
    right = wrong = 0
    for _ in range(n):
        true = int(np.random.default_rng(_).integers(LETTERS))
        e = energies(sent(1, db, cands[true]) + noise(1))
        s = det.score(np.broadcast_to(e, (LETTERS,) + e.shape[1:]), cands)
        if s.max() >= det.threshold:
            right, wrong = right + (s.argmax() == true), wrong + (s.argmax() != true)
    return right, wrong, n - right - wrong


def main():
    shifts = 2 * DRIFT_HZ / (SPOT_HZ / 2) + 1
    block_s = PIPS * PIP_S
    call_checks = 4 / PIP_S * shifts * SLOTS
    dets = {
        "call": mark(1 / (call_checks * 3600)),                                    # a false call an hour: it opens nothing
        "command": mark(1 / (COMMANDS * NUMBERS * TRIES * PLACES / block_s * YEAR * 100)),  # attacked non-stop, 100 years
        "answer": mark(1e-9 / (ANSWERS * PLACES)),                                 # one false answer in a billion commands
        "letter": mark(1e-9 / (LETTERS * PLACES)),                                 # one wrong letter in a billion
    }
    spots = block("call")
    r = {"block_ms": round(block_s * 1000, 1), "call_checks_per_second": round(call_checks),
         "pass_marks": {k: d.threshold for k, d in dets.items()}, "by_db": {}}
    for db in np.arange(2.0, 6.01, 0.5).tolist():
        s = scores(dets["call"], spots, db, 4000)
        p = {k: float((s >= d.threshold).mean()) for k, d in dets.items()}
        once = p["call"] * p["command"] * p["answer"]
        hello = p["call"] * p["command"] * p["letter"] ** 5 * p["answer"]
        r["by_db"][db] = {**{k: round(v, 4) for k, v in p.items()},
                          "command and answer, one try": round(once, 4), "command and answer, up to 5 tries": round(1 - (1 - once) ** 5, 4),
                          "hello and answer, one try": round(hello, 4), "hello and answer, up to 5 tries": round(1 - (1 - hello) ** 5, 4)}
    r["letters_at_5_db"] = dict(zip(("right", "wrong", "not sure"), map(int, letters_read(5.0, dets["letter"], 500))))
    r["letters_at_2_db"] = dict(zip(("right", "wrong", "not sure"), map(int, letters_read(2.0, dets["letter"], 500))))
    r["seconds"] = {"command and answer": round(3 * block_s + GAP_S, 2), "hello and answer": round(8 * block_s + GAP_S, 2),
                    "ping": round(3 * block_s + GAP_S, 2), "status": round(3 * block_s + GAP_S, 2),
                    "signal": round(4 * block_s + GAP_S, 2), "time": round(4 * block_s + GAP_S, 2), "roll call, each board": round(3 * block_s + GAP_S, 2),
                    "custom number": round(4 * block_s + GAP_S, 2), "reading, 2 bytes": round(5 * block_s + GAP_S, 2)}
    (OUT / "protocol.json").write_text(json.dumps(r, indent=1) + "\n")
    print(json.dumps(r, indent=1))


if __name__ == "__main__":
    main()
