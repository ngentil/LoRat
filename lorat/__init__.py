# SPDX-License-Identifier: AGPL-3.0-or-later
"""LoRat reference code: the pattern, and how a receiver decides. Plain Python, for checking other versions against."""
from .pattern import PIPS, SPOTS, pattern
from .detect import Detector
