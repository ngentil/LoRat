# SPDX-License-Identifier: AGPL-3.0-or-later
"""The C receiver must make the same patterns as the Python, and read a message out of noise."""
import ctypes as C
import json
from pathlib import Path

import numpy as np

from sim.receiver import KEY, NAMES, SLOT, PIP_S, build, hear, message, answer, sound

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


def test_reads_the_slots_either_side():
    """Listen-ups are heard in three slots, so the first byte needs a table for each of them."""
    rng = np.random.default_rng(5)
    for slot in (SLOT - 1, SLOT + 1):
        msg, info = hear(lib, sound(message(b"\x01", 1, 0, slot), 8, rng, 300, 1.2, 1.6))
        assert msg == b"\x01" and info["slot"] == slot


def test_reads_after_lost():
    """After a power cut a board sends "lost" (slot 0), then 4 random bytes, as message 0."""
    rng = np.random.default_rng(6)
    msg, info = hear(lib, sound(message(b"\x9a\x01\xfe\x33", 0, 2, lost=True), 8, rng, -700, 1.2, 2.0))
    assert msg == b"\x9a\x01\xfe\x33" and info["lost"] == 1 and info["try"] == 2 and info["slot"] == 0


def test_reads_an_answer_at_a_known_time():
    """The TX knows when the answer starts and how far off the crystals are: no listen-up, 512 patterns a byte."""
    rng = np.random.default_rng(7)
    sent, back = b"\xf0", b"\x00\x2a"
    msg, info = hear(lib, sound(answer(sent, back, 3, 1), 8, rng, 0, 1.2, 1.6), (1.2, 0, SLOT, 3, 1, sent))
    assert msg == back and info["answer"] == 1
    # the same sound can't pass as the answer to another message
    msg, info = hear(lib, sound(answer(sent, back, 3, 1), 8, rng, 0, 1.2, 1.6), (1.2, 0, SLOT, 3, 1, b"\xf1"))
    assert msg == b""


def test_reading_leaves_the_first_byte_table_alone():
    """Later bytes have a table of their own, so a second message with the same number and try still reads."""
    rng = np.random.default_rng(8)
    for data in (b"\x40abc", b"\x40xyz"):
        msg, _ = hear(lib, sound(message(data, 0, 0), 8, rng, 0, 1.2, 2.0))
        assert msg == data
