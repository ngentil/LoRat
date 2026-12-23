# SPDX-License-Identifier: AGPL-3.0-or-later
"""The C receiver must make the same patterns as the Python, and read a message out of noise."""
import ctypes as C
import json
from pathlib import Path

import numpy as np

from sim.receiver import build, hear, message, sound

lib = build()


def test_same_patterns():
    for v in json.loads((Path(__file__).parent / "vectors.json").read_text()):
        key, out = bytes.fromhex(v["key_hex"]), (C.c_uint8 * 64)()
        lib.pc_pattern(key, len(key), f"{v['command']}|{v['slot']}|".encode(), out)
        assert list(out) == v["spots"]


def test_reads_a_message():
    rng = np.random.default_rng(3)
    for hz in (-1900, 0, 1234):
        msg, info = hear(lib, sound(message(b"\x40hi", 2, 3), 8, rng, hz, 1.2037, 1.9))
        assert msg == b"\x40hi" and (info["number"], info["try"]) == (2, 3)


def test_silence_stays_silent():
    msg, info = hear(lib, sound(np.zeros(0, int), 0, np.random.default_rng(4), total=5))
    assert msg == b"" and info["listen_ups"] == 0
