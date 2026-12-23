# SPDX-License-Identifier: AGPL-3.0-or-later
"""Simulates LoRat as a radio signal: tones, noise, crystal error, bad timing, interference and attacks.

    pip install -r requirements.txt
    python -m sim.simulate            # a few minutes; writes results/

A simulation, not a radio. It has no walls, echoes, antennas or real crystals in it.
"""
import json
import math
from pathlib import Path

import numpy as np

from lorat import PIPS, SPOTS, Detector, pattern

FS = 256_000                 # samples a second
PIP = 256                    # samples in a pip: 1 ms, so spots are 1 kHz apart
KEY = b"example-key-not-a-real-one"
SLOT = 1000
OUT = Path(__file__).resolve().parent.parent / "results"
rng = np.random.default_rng(2026)

# What the receiver has to search. Each start time, shift, command and slot tried is one more chance to be wrong.
TIME_STEP = PIP // 4         # a quarter of a pip
SHIFT_STEP = 0.5             # half a spot, so 500 Hz
COMMANDS, SLOTS = 10, 3      # ten known commands, this time slot and one either side


def checks_per_second(crystal_khz):
    return FS / TIME_STEP * (2 * crystal_khz / SHIFT_STEP + 1) * COMMANDS * SLOTS


def tones(spots, late, shift):
    """(trials, samples) of 64 tones in a row, starting `late` samples late and `shift` spots off frequency."""
    n = len(late)
    t = np.arange(PIPS * PIP) - late[:, None]
    k = t // PIP
    ok = (k >= 0) & (k < PIPS)
    k = np.clip(k, 0, PIPS - 1)
    f = np.take_along_axis(np.broadcast_to(spots, (n, PIPS)), k, 1) - SPOTS / 2 + shift[:, None]
    phase = np.take_along_axis(rng.uniform(0, 2 * np.pi, (n, PIPS)), k, 1)
    return np.where(ok, np.exp(1j * (2 * np.pi * f * t / PIP + phase)), 0)


def noise(n):
    """Noise with an average energy of 1 in every spot."""
    s = math.sqrt(1 / (2 * PIP))
    return rng.normal(0, s, (n, PIPS * PIP)) + 1j * rng.normal(0, s, (n, PIPS * PIP))


def energies(x, late=0, shift=0.0):
    """Loudness of all 128 spots in each pip, looking from this start time and frequency shift."""
    x = np.roll(x, -late, 1) * np.exp(-2j * np.pi * shift * np.arange(x.shape[1]) / PIP)
    spec = np.fft.fft(x.reshape(len(x), PIPS, PIP), axis=2)
    return np.abs(np.concatenate([spec[..., -SPOTS // 2:], spec[..., :SPOTS // 2]], -1)) ** 2


def best_score(x, det, spots):
    """The best score of the search steps around the true position. (The full search has these in it, plus thousands more.)"""
    best = np.zeros(len(x), int)
    for late in (-TIME_STEP, 0, TIME_STEP):
        for shift in (-SHIFT_STEP, 0, SHIFT_STEP):
            best = np.maximum(best, det.score(energies(x, late, shift), spots))
    return best


def sent(n, db, spots):
    """A signal at `db` tone energy over noise, landing at random between the receiver's search steps."""
    late = rng.integers(-TIME_STEP // 2, TIME_STEP // 2 + 1, n)
    shift = rng.uniform(-SHIFT_STEP / 2, SHIFT_STEP / 2, n)
    return tones(spots, late, shift) * math.sqrt(10 ** (db / 10)) / PIP


def scores(det, spots, db, n, interfere=0.0):
    got = []
    for _ in range(0, n, 100):
        x = sent(100, db, spots) + noise(100)
        if interfere:  # a block of spots buried under something 20 dB louder than the signal
            x += blanket(100, int(interfere * SPOTS), db + 20)
        got.append(best_score(x, det, spots))
    return np.concatenate(got)


def blanket(n, lit, db, scatter=False):
    """`lit` spots all blasting at once for the whole command. scatter: a fresh random set for every pip."""
    amp = math.sqrt(10 ** (db / 10))
    spec = np.zeros((n, PIPS, PIP), complex)
    if scatter:
        on = np.argsort(rng.random((n, PIPS, SPOTS)), -1) < lit
    else:
        first = rng.integers(0, SPOTS - lit + 1, n)
        on = np.broadcast_to(((np.arange(SPOTS) >= first[:, None]) & (np.arange(SPOTS) < first[:, None] + lit))[:, None], (n, PIPS, SPOTS))
    v = np.where(on, amp * np.exp(2j * np.pi * rng.random((n, PIPS, SPOTS))), 0)
    spec[..., -SPOTS // 2:], spec[..., :SPOTS // 2] = v[..., :SPOTS // 2], v[..., SPOTS // 2:]
    return np.fft.ifft(spec, axis=2).reshape(n, -1)


def attack(det, spots, make, n=4000):
    """Best score an attack got, and how often it would open a simple gate that only adds up loudness."""
    top, simple = 0, 0
    for _ in range(0, n, 200):
        e = energies(make(200) + noise(200))
        top = max(top, int(det.score(e, spots).max()))
        want = np.take_along_axis(e, np.broadcast_to(np.asarray(spots)[None, :, None], (200, PIPS, 1)), 2)[..., 0]
        simple += (want.sum(1) > 160).sum()  # noise alone averages 64, and passes 160 about once in 10^17 tries
    return {"best_score": top, "opens": top >= det.threshold, "opens_simple_gate": round(simple / n, 4)}


def main():
    OUT.mkdir(exist_ok=True)
    spots = pattern(KEY, "open gate", SLOT)
    r = {"needs": {}, "curve": {}}
    det = Detector(checks_per_second(48))
    runs = {db: scores(det, spots, db, 2000) for db in np.arange(1.0, 6.01, 0.5).tolist()}
    for band, khz in (("2.4 GHz", 48), ("915 MHz", 18)):
        det = Detector(checks_per_second(khz))
        curve = {db: float((s >= det.threshold).mean()) for db, s in runs.items()}
        db99 = next(db for db, v in curve.items() if v >= 0.99)
        r["curve"][band] = curve
        r["needs"][band] = {"checks_per_second": checks_per_second(khz), "threshold": det.threshold, "db_for_99": db99, "cn0_dbhz": db99 + 30}
    det = Detector(checks_per_second(48))
    r["interference"] = {f"{int(p * 100)}%": next((db for db in np.arange(4.0, 20.1, 0.5).tolist() if (scores(det, spots, db, 300, p) >= det.threshold).mean() >= 0.99), None) for p in (0.1, 0.2, 0.3, 0.4)}
    zero = lambda n: (np.zeros(n, int), np.zeros(n))
    other = lambda k, c, s: lambda n: tones(pattern(k, c, s), *zero(n)) * 10 / PIP
    r["max_score"] = int(det.score(np.eye(SPOTS)[spots], spots))
    r["attacks"] = {
        "nothing sent": attack(det, spots, lambda n: 0),
        "every spot blasted": attack(det, spots, lambda n: blanket(n, SPOTS, 20)),
        "a third of the spots, reshuffled every pip": attack(det, spots, lambda n: blanket(n, 43, 20, True)),
        "4 random spots, reshuffled every pip": attack(det, spots, lambda n: blanket(n, 4, 30, True)),
        "wrong key, strong signal": attack(det, spots, other(b"someone-elses-key-guess", "open gate", SLOT)),
        "right key, different command": attack(det, spots, other(KEY, "close gate", SLOT)),
        "old recording, one slot late": attack(det, spots, other(KEY, "open gate", SLOT - 1)),
    }
    (OUT / "results.json").write_text(json.dumps(r, indent=1) + "\n")
    print(json.dumps(r, indent=1))


if __name__ == "__main__":
    main()
