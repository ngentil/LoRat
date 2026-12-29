# SPDX-License-Identifier: AGPL-3.0-or-later
"""The protocol text: every version must make exactly these patterns."""
import json
from pathlib import Path

import pytest

from lorat import protocol as P

V = json.loads((Path(__file__).parent / "protocol-vectors.json").read_text())


def test_keys():
    g = bytes.fromhex(V["group_key_hex"])
    pair = P.pair_key(g, V["a"], V["b"])
    assert pair.hex() == V["pair_key_hex"] and P.pair_key(g, V["b"], V["a"]) == pair      # either board makes the same one
    assert P.session_key(pair, bytes.fromhex(V["random_hex"]), bytes.fromhex(V["answerer_random_hex"])).hex() == V["session_key_hex"]


def test_cases():
    keys = {"session": bytes.fromhex(V["session_key_hex"]), "pair": bytes.fromhex(V["pair_key_hex"])}
    for c in V["cases"]:
        k, msg, ans = keys[c["key"]], bytes.fromhex(c["message_hex"]), bytes.fromhex(c["answer_hex"])
        assert P.send(k, c["tx"], c["rx"], c["slot"], c["number"], c["try"], msg) == c["message_spots"]
        assert P.reply(k, c["tx"], c["rx"], c["slot"], c["number"], c["try"], msg, ans) == c["answer_spots"]
    lost = V["lost"]
    assert P.send_lost(keys["pair"], lost["tx"], lost["rx"], lost["try"], bytes.fromhex(lost["random_hex"])) == lost["message_spots"]


def test_a_session_needs_both_boards():
    """An old "lost" played back gets new random bytes from the board that answers, so it can't bring the old session back."""
    pair = bytes.fromhex(V["pair_key_hex"])
    assert P.session_key(pair, b"abcd", b"1234") != P.session_key(pair, b"abcd", b"1235")
    lost = V["lost"]
    assert bytes.fromhex(lost["answer_hex"]) == P.lost_reply(lost["slot_given"], bytes.fromhex(V["answerer_random_hex"]))


def test_answer_belongs_to_its_message():
    k = bytes.fromhex(V["session_key_hex"])
    a = P.reply(k, "aa", "bb", 5, 0, 0, b"\x01", b"\x00")
    assert a != P.reply(k, "aa", "bb", 5, 0, 0, b"\x02", b"\x00")
    assert a != P.reply(k, "bb", "aa", 5, 0, 0, b"\x01", b"\x00")      # the direction is baked in


@pytest.mark.parametrize("name", ["", "a/b", "a|b", "a>b"])
def test_bad_names(name):
    with pytest.raises(ValueError):
        P.listen_up(name, "x")


def test_slots_start_at_one():
    assert P.slot_of(0) == 1 and P.slot_of(9999) == 1 and P.slot_of(10000) == 2


def test_levels():
    assert P.levels_message() == b"\xf6"
    assert P.levels_message(gain=40) == bytes([246, 255, 40])
    assert P.levels_message(dbm=10) == bytes([246, 10, 0])
    assert P.levels_reply(10, 0, 40, 1) == bytes([0, 10, 0, 40, 1])
