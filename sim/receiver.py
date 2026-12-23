# SPDX-License-Identifier: AGPL-3.0-or-later
"""Runs the C receiver (receiver/rx.c) on simulated radio sound, sample by sample, as a board would.

    python -m sim.receiver            # a few minutes; writes results/receiver.json

Nothing tells it when a message starts or how far off the crystals are. Still a simulation: no walls, echoes or real radios.
"""
import ctypes as C
import json
import subprocess
import tempfile
from pathlib import Path

import numpy as np

from lorat import PIPS, SPOTS, pattern

ROOT = Path(__file__).resolve().parent.parent
FS, PIP_S = 250_000, 65536 / 30e6
KEY, NAMES, SLOT = b"example-key-not-a-real-one", b"tx>rx", 1000
FIRST = 10240



def build():
    out = Path(tempfile.mkdtemp()) / "rx.so"
    subprocess.run(["gcc", "-O3", "-shared", "-fPIC", "-I", ROOT / "receiver", "-o", out, ROOT / "receiver/rx.c", ROOT / "receiver/pc.c", "-lm"], check=True)
    lib = C.CDLL(str(out))
    lib.pc_new.restype = C.c_void_p
    lib.pc_new.argtypes = [C.c_char_p, C.c_int, C.c_char_p, C.c_uint32]
    lib.pc_feed.argtypes = [C.c_void_p, C.c_void_p, C.c_int]
    lib.pc_result.argtypes = [C.c_void_p, C.c_char_p, C.c_void_p]
    return lib


def message(data, number=0, attempt=0):
    names = NAMES.decode()
    out = [pattern(KEY, f"v1/{names}/listen up", SLOT)]
    for i, b in enumerate(data):
        out.append(pattern(KEY, f"v1/{names}/data/{number}/{attempt}/{i}/{data[:i].hex()}/{b:02x}/{'last' if i == len(data) - 1 else 'more'}", SLOT))
    return np.concatenate(out)


def sound(spots, db, rng, hz=0.0, before=0.0, total=None):
    """I/Q samples at 250 kHz: the message in noise. db is each pip's energy over the noise."""
    n = int(total * FS)
    t = np.arange(n) / FS - before
    k = np.floor(t / PIP_S).astype(int)
    on = (k >= 0) & (k < len(spots))
    f = (np.append(spots, 0)[np.where(on, k, -1)] - SPOTS / 2) / PIP_S + hz
    phase = rng.uniform(0, 2 * np.pi, len(spots) + 1)[np.where(on, k, -1)]
    x = np.where(on, np.exp(1j * (2 * np.pi * f * t + phase)) * np.sqrt(10 ** (db / 10) / (FS * PIP_S)), 0)
    x = x + (rng.normal(0, np.sqrt(.5), n) + 1j * rng.normal(0, np.sqrt(.5), n))
    return np.stack([x.real, x.imag], 1)


def hear(lib, x, coarse=False):
    rx = lib.pc_new(KEY, len(KEY), NAMES, SLOT)
    if coarse:
        lib.pc_coarse(C.c_void_p(rx))
    y = np.clip(np.round(x * 300), -32768, 32767).astype(np.int16)
    y = np.ascontiguousarray(y[:len(y) // 32 * 32])
    lib.pc_feed(rx, y.ctypes.data, len(y))
    msg, info = C.create_string_buffer(64), (C.c_int * 5)()
    n = lib.pc_result(rx, msg, info)
    lib.pc_free(C.c_void_p(rx))
    return msg.raw[:n], dict(zip(("number", "try", "listen_ups", "weak", "shift"), info))


def main():
    lib, rng = build(), np.random.default_rng(7)
    r = {"what": "whole messages through the C receiver, unknown start and crystal error up to 2 kHz", "messages": {}}
    for name, size in (("command (1 byte)", 1), ("6 bytes", 6)):
        for db in (3.0, 3.5, 4.0, 4.5, 5.0, 6.0):
            n, got = 200, dict.fromkeys(("right", "wrong", "listen_up"), 0)
            for _ in range(n):
                data = bytes(rng.integers(0, 256, size).tolist())
                num, att = int(rng.integers(4)), int(rng.integers(5))
                x = sound(message(data, num, att), db, rng, rng.uniform(-2000, 2000), 1.2 + rng.uniform(0, .01), 1.25 + .14 * (size + 1))
                msg, info = hear(lib, x)
                got["listen_up"] += info["listen_ups"] > 0
                got["right"] += msg == data and (info["number"], info["try"]) == (num, att)
                got["wrong"] += len(msg) > 0 and msg != data
            r["messages"][f"{name}, {db:g} dB"] = {"sent": n, **got}
            print(name, db, got, flush=True)
    r["listen_ups_heard_of_400"] = {}
    for name, coarse in (("4 start times a pip", False), ("2 start times a pip", True)):
        for db in (1.5, 2.0, 2.5, 3.0, 3.5, 4.0):
            got = sum(hear(lib, sound(message(b"\x01"), db, rng, rng.uniform(-2000, 2000), 1.2 + rng.uniform(0, .01), 1.53), coarse)[1]["listen_ups"] > 0 for _ in range(400))
            r["listen_ups_heard_of_400"][f"{name}, {db:g} dB"] = got
            print(name, db, got, flush=True)
    rng, silent = np.random.default_rng(8), 0
    for _ in range(300):
        silent += hear(lib, sound(np.zeros(0, int), 0, rng, total=10))[1]["listen_ups"]
    r["false_listen_ups_in_50_minutes_of_noise"] = silent
    print("false", silent)
    (ROOT / "results/receiver.json").write_text(json.dumps(r, indent=1) + "\n")


if __name__ == "__main__":
    main()
