# SPDX-License-Identifier: AGPL-3.0-or-later
"""Writes tests/protocol-vectors.json from lorat/protocol.py. Run it only when the protocol text is agreed to change.

    python -m tests.make_protocol_vectors
"""
import json
from pathlib import Path

from lorat import pattern
from lorat import protocol as P

GROUP = b"example-group-key-not-a-real-one"
A, B = "1a2b3c4d", "5e6f7081"


def main():
    pair = P.pair_key(GROUP, A, B)
    rnd, rnd_b = bytes.fromhex("9a01fe33"), bytes.fromhex("5cc20b71")
    sess = P.session_key(pair, rnd, rnd_b)
    v = {"group_key_hex": GROUP.hex(), "a": A, "b": B, "pair_key_hex": pair.hex(), "random_hex": rnd.hex(), "answerer_random_hex": rnd_b.hex(),
         "session_key_hex": sess.hex(), "cases": []}
    cases = [
        ("open, first try", sess, 1234, 0, 0, bytes([P.OPEN]), bytes([P.DONE])),
        ("input 3 on, third try", sess, 1234, 1, 2, P.input_message(3, True), bytes([P.REFUSED])),
        ("text hello", sess, 99999, 3, 4, bytes([P.TEXT]) + b"hello", bytes([P.DONE])),
        ("signal", sess, 5, 2, 1, bytes([P.SIGNAL]), P.signal_reply(-91, 12.5)),
        ("time", sess, 5, 0, 0, bytes([P.TIME]), P.time_reply(4321)),
        ("status", sess, 5, 0, 0, bytes([P.STATUS]), P.status_reply(0, 1, True, False)),
        ("unknown byte", sess, 7, 0, 0, bytes([250]), bytes([P.UNKNOWN])),
    ]
    for name, key, slot, number, attempt, msg, ans in cases:
        v["cases"].append({"name": name, "key": "session", "tx": A, "rx": B, "slot": slot, "number": number, "try": attempt,
                           "message_hex": msg.hex(), "answer_hex": ans.hex(),
                           "message_text": [P.listen_up(A, B)] + [P.data(A, B, number, attempt, msg[:i], b, i == len(msg) - 1) for i, b in enumerate(msg)],
                           "answer_text": [P.answer(A, B, number, attempt, msg, ans[:i], b, i == len(ans) - 1) for i, b in enumerate(ans)],
                           "message_spots": P.send(key, A, B, slot, number, attempt, msg), "answer_spots": P.reply(key, A, B, slot, number, attempt, msg, ans)})
    v["lost"] = {"tx": B, "rx": A, "try": 1, "random_hex": rnd.hex(), "key": "pair", "slot_given": 1234,
                 "message_spots": P.send_lost(pair, B, A, 1, rnd), "answer_hex": P.lost_reply(1234, rnd_b).hex(),
                 "answer_spots": P.reply(pair, B, A, 0, 0, 1, rnd, P.lost_reply(1234, rnd_b))}
    (Path(__file__).parent / "protocol-vectors.json").write_text(json.dumps(v, indent=1) + "\n")


if __name__ == "__main__":
    main()
