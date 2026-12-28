# SPDX-License-Identifier: AGPL-3.0-or-later
"""LoRat reference code: the pattern, and how a receiver decides. Plain Python, for checking other versions against."""
from .pattern import PIPS, SPOTS, pattern


def __getattr__(name: str):
    """Detector needs numpy, so it's only loaded when it's asked for. The pattern works in plain Python."""
    if name == "Detector":
        from .detect import Detector
        return Detector
    raise AttributeError(f"module {__name__!r} has no attribute {name!r}")
