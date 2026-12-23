# SPDX-License-Identifier: AGPL-3.0-or-later
"""Deciding whether a command was really sent.

For each pip, rank the 128 spots from loudest to quietest and look at where the expected spot came. Loudest scores
most, quietest scores nothing. Add up 64 scores and compare with a threshold.

Why ranks and not loudness: without the key, nobody knows which spots are expected. So whatever they send, the expected
spot is equally likely to come anywhere in the ranking. That makes the chance of a false opening the same for noise,
interference or someone blasting every frequency, and it can be worked out exactly instead of guessed.

First each spot is compared with its own usual loudness across the command, so something that sits on the same
frequencies the whole time doesn't outrank the pips. That uses nothing about which spots are expected, so the odds hold.
"""
import numpy as np

from .pattern import PIPS, SPOTS

STEP = 0.01  # scores are rounded down to this, so the odds can be added up exactly
SCORE = np.floor(-np.log(np.arange(1, SPOTS + 1) / SPOTS) / STEP).astype(int)  # by rank, loudest first
YEAR = 365.25 * 24 * 3600


def tail(rank_odds):
    """P(total score >= k) for every k, when each pip's rank has these odds. Adding 64 of them = doubling 6 times."""
    p = np.zeros(SCORE.max() + 1)
    np.add.at(p, SCORE, rank_odds)
    for _ in range(int(np.log2(PIPS))):
        p = np.convolve(p, p)
    return np.cumsum(p[::-1])[::-1]


class Detector:
    def __init__(self, checks_per_second: float, years_per_false_open: float = 100):
        """checks_per_second: every start time x frequency shift x command x time slot the receiver tries."""
        self.odds = 1 / (checks_per_second * YEAR * years_per_false_open)  # allowed per check
        null = tail(np.full(SPOTS, 1 / SPOTS))
        self.threshold = int(np.argmax(null < self.odds))

    def score(self, energy, spots):
        """energy: (..., 64, 128) loudness of every spot during every pip. Ties count against opening."""
        energy = np.asarray(energy)
        energy = energy / (np.median(energy, axis=-2, keepdims=True) + 1e-12)
        want = np.take_along_axis(energy, np.broadcast_to(np.asarray(spots)[..., None], energy.shape[:-1] + (1,)), -1)
        rank = (energy >= want).sum(-1) - 1  # 0 = loudest
        return SCORE[rank].sum(-1)

    def heard(self, energy, spots):
        return self.score(energy, spots) >= self.threshold
