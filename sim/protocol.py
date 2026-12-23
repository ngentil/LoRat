# SPDX-License-Identifier: AGPL-3.0-or-later
"""Simulates the draft protocol in docs/PROTOCOL.md: listen up, then bytes, then the answer.

    python -m sim.protocol            # about five minutes; writes results/protocol.json

Same limits as sim.simulate: no walls, echoes or real radios. Each symbol and each try gets its own noise, but in real life
a bad spot stays bad, so several tries help less than this says.
"""
import json

import numpy as np

from lorat import PIPS, SPOTS, Detector, pattern
from lorat.detect import SCORE, YEAR

from .simulate import KEY, OUT, SLOT, energies, noise, scores, sent

PIP_S = 65536 / 30e6          # the S3's pip, in seconds
SPOT_HZ = 1 / PIP_S
GAP_S = 0.010                 # turning a board round from sending to listening: a guess until it's measured
PLACES = 9                    # 3 start times x 3 shifts, checked once a listen-up has shown where to look
BYTES = 256 * 2               # any byte, last or not
NUMBERS, TRIES = 4, 5         # the first byte also settles which message and which try it is
SLOTS = 3
CALLS = SLOTS + 1             # the RX also listens for "lost", which has no time slot
DRIFT_HZ = 2000               # how far a crystal wanders once the other board's error is known


def mark(odds):
    """A detector whose pass mark lets one check in 1/odds through by luck."""
    return Detector(1 / (odds * YEAR), 1)


def symbol(number, try_, position, before, byte, more):
    return pattern(KEY, f"v1/tx>rx/data/{number}/{try_}/{position}/{before}/{byte:02x}/{more}", SLOT)


def read(db, det, cands, n):
    """Send random bytes and check every pattern each could be. Returns (right, wrong, not sure)."""
    rng = np.random.default_rng(1)
    right = wrong = 0
    for _ in range(n):
        true = int(rng.integers(len(cands)))
        e = energies(sent(1, db, cands[true]) + noise(1))[0]
        e = e / (np.median(e, 0) + 1e-12)
        rank = SPOTS - 1 - np.argsort(np.argsort(e, 1), 1)          # 0 = loudest, for every spot in every pip
        s = SCORE[rank][np.arange(PIPS), cands].sum(1)
        if s.max() >= det.threshold:
            right, wrong = right + (s.argmax() == true), wrong + (s.argmax() != true)
    return {"right": int(right), "wrong": int(wrong), "not sure": int(n - right - wrong)}


def main():
    shifts = 2 * DRIFT_HZ / (SPOT_HZ / 2) + 1
    symbol_s = PIPS * PIP_S
    listen_checks = 4 / PIP_S * shifts * CALLS
    first = BYTES * NUMBERS * TRIES
    dets = {
        "listen up": mark(1 / (listen_checks * 3600)),                    # a false one an hour: it does nothing
        "first byte": mark(1 / (first * PLACES / symbol_s * YEAR * 100)), # attacked non-stop, 100 years
        "next byte": mark(1e-9 / (BYTES * PLACES)),                       # one wrong byte in a billion
        "answer": mark(1e-9 / (BYTES * PLACES)),                          # one false answer in a billion
    }
    r = {"symbol_ms": round(symbol_s * 1000, 1), "symbols_per_second": round(1 / symbol_s, 2), "bits_per_second": round(8 / symbol_s, 1),
         "listen_up_checks_per_second": round(listen_checks), "first_byte_patterns": first, "next_byte_patterns": BYTES,
         "pass_marks": {k: d.threshold for k, d in dets.items()}, "by_db": {}}
    spots = pattern(KEY, "v1/tx>rx/listen up", SLOT)
    for db in np.arange(2.0, 6.01, 0.5).tolist():
        s = scores(dets["listen up"], spots, db, 4000)
        p = {k: float((s >= d.threshold).mean()) for k, d in dets.items()}
        one = p["listen up"] * p["first byte"] * p["answer"]
        hello = one * p["next byte"] ** 5
        r["by_db"][db] = {**{k: round(v, 4) for k, v in p.items()},
                          "one byte and answer, one try": round(one, 4), "one byte and answer, up to 5 tries": round(1 - (1 - one) ** 5, 4),
                          "hello and answer, one try": round(hello, 4), "hello and answer, up to 5 tries": round(1 - (1 - hello) ** 5, 4)}
    firsts = np.array([symbol(n, t, 0, "", b, m) for n in range(NUMBERS) for t in range(TRIES) for b in range(256) for m in ("more", "last")])
    nexts = np.array([symbol(0, 0, 3, "4068656c", b, m) for b in range(256) for m in ("more", "last")])
    r["read"] = {f"{name}, {db:g} dB": read(db, dets[name], c, 500) for name, c in (("first byte", firsts), ("next byte", nexts)) for db in (2.0, 5.0)}
    t = lambda sent_, back: round((sent_ + back) * symbol_s + GAP_S, 2)
    r["seconds"] = {"command": t(2, 1), "ping": t(2, 1), "status": t(2, 2), "signal": t(2, 3), "time": t(2, 3), "temperature": t(4, 1),
                    "hello": t(7, 1), "16 raw bytes": t(18, 1), "64 bytes, the most": t(65, 1)}
    (OUT / "protocol.json").write_text(json.dumps(r, indent=1) + "\n")
    print(json.dumps(r, indent=1))


if __name__ == "__main__":
    main()
