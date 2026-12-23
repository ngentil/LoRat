# SPDX-License-Identifier: AGPL-3.0-or-later
"""Writes tables.h from the Python detector, so both score the same.   python -m receiver.tables"""
import json
from pathlib import Path

from lorat.detect import SCORE

HERE = Path(__file__).resolve().parent
marks = json.loads((HERE.parent / "results/protocol.json").read_text())["pass_marks"]
(HERE / "tables.h").write_text(f"""// Made by receiver/tables.py. Don't edit.
#define MARK_LISTEN {marks['listen up']}
#define MARK_FIRST {marks['first byte']}
#define MARK_NEXT {marks['next byte']}
static const uint16_t SCORE[{129 + 16}] = {{0, {', '.join(map(str, SCORE))}}};   // [n]: what being the n-th loudest is worth. Past 128, nothing
""")
