# SPDX-License-Identifier: AGPL-3.0-or-later
import json
import subprocess
import sys
from pathlib import Path

import numpy as np
import pytest

from lorat import PIPS, SPOTS, Detector, pattern
from lorat.detect import tail

KEY = b"gate-example-key"
RATE = 23_160_000


def test_vectors():
    """Any other version (firmware, app) must give exactly these."""
    for v in json.loads((Path(__file__).parent / "vectors.json").read_text()):
        assert pattern(bytes.fromhex(v["key_hex"]), v["command"], v["slot"]) == v["spots"]


def test_anything_changed_changes_everything():
    a = pattern(KEY, "open gate", 1000)
    for b in (pattern(KEY, "open gate", 1001), pattern(KEY, "close gate", 1000), pattern(KEY[:-1] + b"z", "open gate", 1000)):
        assert sum(x == y for x, y in zip(a, b)) < 6


@pytest.mark.parametrize("args", [(b"short", "open", 1), (KEY, "", 1), (KEY, "a|b", 1), (KEY, "open", -1)])
def test_bad_input_refused(args):
    with pytest.raises(ValueError):
        pattern(*args)


def test_odds_match_random_patterns():
    """The worked-out odds against what really happens, where it's common enough to count."""
    rng = np.random.default_rng(1)
    d = Detector(RATE)
    scores = d.score(rng.exponential(size=(40000, PIPS, SPOTS)), rng.integers(0, SPOTS, (40000, PIPS)))
    odds = tail(np.full(SPOTS, 1 / SPOTS))
    for p in (0.1, 0.01):
        k = int(np.argmax(odds < p))
        assert (scores >= k).mean() == pytest.approx(p, rel=0.25)


def test_pass_mark_keeps_the_promise():
    d = Detector(RATE, years_per_false_open=100)
    assert tail(np.full(SPOTS, 1 / SPOTS))[d.threshold] * RATE * 365.25 * 86400 * 100 <= 1


def test_real_command_opens_and_silence_or_flat_blast_does_not():
    d, s = Detector(RATE), pattern(KEY, "open gate", 1000)
    rng = np.random.default_rng(2)
    quiet = rng.exponential(size=(PIPS, SPOTS))
    real = quiet.copy()
    real[np.arange(PIPS), s] += 100
    assert d.heard(real, s)
    assert not d.heard(quiet, s)
    assert not d.heard(np.full((PIPS, SPOTS), 1e6), s)  # all equally loud: ties count against
    assert not d.heard(np.zeros((PIPS, SPOTS)), s)


def test_readme_example():
    """The README's Python example gives what the README says it does, with no packages installed."""
    root = Path(__file__).resolve().parent.parent
    text = (root / "README.md").read_text(encoding="utf-8")
    code = text.split("```python\n")[1].split("```")[0]
    shown = text.split("You should see:\n\n```\n")[1].split("```")[0]
    r = subprocess.run([sys.executable, "-S", "-c", code], cwd=root, capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
    assert r.stdout == shown
