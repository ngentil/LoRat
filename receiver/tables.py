# SPDX-License-Identifier: AGPL-3.0-or-later
"""Writes tables.h from the Python detector, so both score the same.   python -m receiver.tables"""
import json
from pathlib import Path

import numpy as np

from lorat.detect import SCORE

HERE = Path(__file__).resolve().parent
marks = json.loads((HERE.parent / "results/protocol.json").read_text())["pass_marks"]


def odds(score, pips):
    """P(total >= k) for every k when a pattern is wrong: each pip's place is any of the 128, all as likely."""
    one, total = np.bincount(score) / len(score), np.ones(1)
    for _ in range(pips):
        total = np.convolve(total, one)
    return np.cumsum(total[::-1])[::-1]


def small(by, mark):
    """Smaller scores, and the mark that luck passes no more often than the full one."""
    s = (SCORE + by // 2) // by
    return s, int(np.argmax(odds(s, 64) <= odds(SCORE, 64)[mark]))


s16, listen16 = small(16, marks["listen up"])
s2, first2 = small(2, marks["first byte"])
next2 = small(2, marks["next byte"])[1]
recent = int(np.argmax(odds(s16, 40) <= 5e-4))     # over this, the older 24 pips are looked at too
early = int(np.argmax(odds(s2, 20) <= 0.04))       # patterns kept after 20 pips
sure = int(np.argmax(odds(s2, 20) <= 1e-10))       # can't be luck: stop searching
row = lambda s: ", ".join(map(str, [0, *s] + [0] * (145 - 1 - len(s))))
(HERE / "tables.h").write_text(f"""// Made by receiver/tables.py. Don't edit.
#define MARK_LISTEN {marks['listen up']}
#define MARK_FIRST {marks['first byte']}
#define MARK_NEXT {marks['next byte']}
// The same with smaller scores, so they fit in a byte and more are added at once. Each mark is set so luck passes no more often.
#define MARK_LISTEN16 {listen16}
#define MARK_RECENT {recent}
#define MARK_FIRST2 {first2}
#define MARK_NEXT2 {next2}
#define MARK_EARLY {early}
#define MARK_SURE {sure}
// [n]: what being the n-th loudest is worth. Past 128, nothing. SCORE16: divided by 16, for listening. SCORE2: by 2, for reading
static const uint8_t SCORE16[145] = {{{row(s16)}}};
static const uint8_t SCORE2[145] = {{{row(s2)}}};
""")
