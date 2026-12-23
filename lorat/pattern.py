# SPDX-License-Identifier: AGPL-3.0-or-later
"""The command is the pattern: a key, a command and a time slot decide which 64 of 128 frequency spots light up, in order."""
import hashlib
import hmac

PIPS = 64    # short tones per command, one after another
SPOTS = 128  # frequency spots a tone can land on


def pattern(key: bytes, command: str, slot: int) -> list[int]:
    """The 64 spots (0 to 127) for this command in this time slot. HMAC-SHA256 gives 32 bytes a go, so it runs twice."""
    if len(key) < 16:
        raise ValueError("key must be at least 16 bytes")
    if not command or "|" in command:
        raise ValueError("command can't be empty or contain |")
    if slot < 0:
        raise ValueError("slot can't be negative")
    raw = b"".join(hmac.new(key, f"{command}|{slot}|{n}".encode(), hashlib.sha256).digest() for n in (0, 1))
    return [b % SPOTS for b in raw]  # 256 divides evenly by 128, so every spot is equally likely
