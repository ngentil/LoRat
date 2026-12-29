# SPDX-License-Identifier: AGPL-3.0-or-later
"""The exact text that goes into each pattern, and the keys. docs/PROTOCOL.md says what each one is for.

Where the protocol left a detail open, this file is the reading used by the firmware, marked "filled in" in PROTOCOL.md. It needs
agreeing before a second version is written. tests/protocol-vectors.json holds examples that every version must match.
"""
import hashlib
import hmac

from .pattern import pattern

SLOT_SECONDS = 10
NUMBERS, TRIES = 4, 5

DONE, REFUSED, BUSY, UNKNOWN = 0, 1, 2, 3                          # the first answer byte
RAW, OPEN, CLOSE, STOP, ON, OFF = 0, 1, 2, 3, 4, 5                 # first bytes of messages
INPUT, TEMPERATURE, HUMIDITY, VIBRATION, TEXT = 16, 32, 33, 34, 64
YOURS = range(128, 240)
PING, SIGNAL, STATUS, TIME, DUMMY, HEALTH, LEVELS = 240, 241, 242, 243, 244, 245, 246


def check_name(name: str) -> str:
    if not name or "/" in name or "|" in name or ">" in name:
        raise ValueError("a board name can't be empty or contain / | or >")
    return name


def pair_key(group_key: bytes, a: str, b: str) -> bytes:
    """Each pair's own key, from the group's. The names go in sorted, so both boards make the same one. Filled in: the order and the /."""
    lo, hi = sorted((check_name(a), check_name(b)))
    if lo == hi:
        raise ValueError("a board can't pair with itself")
    return hmac.new(group_key, f"lorat-v1/{lo}/{hi}".encode(), hashlib.sha256).digest()


def session_key(pair: bytes, caller4: bytes, answerer4: bytes) -> bytes:
    """After a lost clock: every pattern is made with this until one side loses power again. Both boards put in random bytes, so
    playing an old "lost" back can't bring an old session back."""
    if len(caller4) != 4 or len(answerer4) != 4:
        raise ValueError("4 random bytes from each board")
    return hmac.new(pair, f"v2/session/{caller4.hex()}/{answerer4.hex()}".encode(), hashlib.sha256).digest()


def slot_of(ms: int) -> int:
    """Time slots count from 1. Slot 0 is kept for "lost", which works without a clock."""
    return ms // (SLOT_SECONDS * 1000) + 1


def listen_up(tx: str, rx: str) -> str:
    return f"v1/{check_name(tx)}>{check_name(rx)}/listen up"


def lost(tx: str, rx: str) -> str:
    return f"v1/{check_name(tx)}>{check_name(rx)}/lost"


def data(tx: str, rx: str, number: int, attempt: int, before: bytes, byte: int, last: bool) -> str:
    """A message's byte. tx sent the message."""
    _check(number, attempt, before, byte)
    return f"v1/{tx}>{rx}/data/{number}/{attempt}/{len(before)}/{before.hex()}/{byte:02x}/{'last' if last else 'more'}"


def answer(tx: str, rx: str, number: int, attempt: int, message: bytes, before: bytes, byte: int, last: bool) -> str:
    """An answer's byte. tx sent the message, rx answers it, so the names go rx>tx. Filled in: the message it answers is
    baked in ahead of the answer's own earlier bytes, with a dot between, so an answer can't be moved to another message."""
    _check(number, attempt, before, byte)
    if not 1 <= len(message) <= 64:
        raise ValueError("a message is 1 to 64 bytes")
    return f"v1/{rx}>{tx}/answer/{number}/{attempt}/{len(before)}/{message.hex()}.{before.hex()}/{byte:02x}/{'last' if last else 'more'}"


def _check(number, attempt, before, byte):
    if not (0 <= number and 0 <= attempt < TRIES and 0 <= byte < 256 and len(before) < 64):
        raise ValueError("number, try, position or byte out of range")


def send(key: bytes, tx: str, rx: str, slot: int, number: int, attempt: int, msg: bytes) -> list[list[int]]:
    """Every symbol of a message, as spots: the listen-up, then the bytes."""
    out = [pattern(key, listen_up(tx, rx), slot)]
    out += [pattern(key, data(tx, rx, number, attempt, msg[:i], b, i == len(msg) - 1), slot) for i, b in enumerate(msg)]
    return out


def send_lost(key: bytes, tx: str, rx: str, attempt: int, random4: bytes) -> list[list[int]]:
    """A board that lost its clock: "lost", then 4 random bytes as message 0, all in slot 0, with the pair's key."""
    out = [pattern(key, lost(tx, rx), 0)]
    out += [pattern(key, data(tx, rx, 0, attempt, random4[:i], b, i == 3), 0) for i, b in enumerate(random4)]
    return out


def reply(key: bytes, tx: str, rx: str, slot: int, number: int, attempt: int, msg: bytes, ans: bytes) -> list[list[int]]:
    """Every symbol of an answer. There's no listen-up: the TX knows when it comes."""
    return [pattern(key, answer(tx, rx, number, attempt, msg, ans[:i], b, i == len(ans) - 1), slot) for i, b in enumerate(ans)]


def lost_reply(slot: int, random4: bytes) -> bytes:
    """What answers "lost": done, the time slot as 3 bytes, highest first, then the answerer's own 4 random bytes. Sent with the
    pair's key, in slot 0."""
    if len(random4) != 4:
        raise ValueError("4 random bytes")
    return bytes([DONE]) + slot.to_bytes(3, "big") + random4


def signal_reply(dbm: int, above_noise_db: float) -> bytes:
    """Strength in 1 dB steps from -150, and dB above the noise in half dB steps."""
    return bytes([DONE, max(0, min(255, dbm + 150)), max(0, min(255, round(above_noise_db * 2)))])


def status_reply(battery: int, health: int, output_on: bool, restarted: bool) -> bytes:
    """Filled in: bits 0-1 battery (mains, good, low, nearly flat), 2-3 health (fine, warning, fault), 4 main output on, 5 restarted
    since last asked."""
    if not (0 <= battery < 4 and 0 <= health < 3):
        raise ValueError("battery 0 to 3, health 0 to 2")
    return bytes([DONE, battery | health << 2 | int(output_on) << 4 | int(restarted) << 5])


def health_reply(temp_c: int, up_minutes: int, drops: int, clock_jumps: int) -> bytes:
    """Chip temperature from -40 C, minutes since power-up (highest byte first), locks lost and clock jumps. Each stops at its top."""
    return bytes([DONE, max(0, min(255, temp_c + 40)), *min(65535, up_minutes).to_bytes(2, "big"), min(255, drops), min(255, clock_jumps)])


def levels_message(dbm: int | None = None, gain: int | None = None) -> bytes:
    """Asks for the other board's TX power and RX gain, or sets one or both of them."""
    if dbm is None and gain is None:
        return bytes([LEVELS])
    if (dbm is not None and not 0 <= dbm <= 20) or (gain is not None and not 35 <= gain <= 76):
        raise ValueError("power 0 to 20 dBm, gain 35 to 76")
    return bytes([LEVELS, 255 if dbm is None else dbm, gain or 0])


def levels_reply(dbm: int, boost: int, gain: int, state: int) -> bytes:
    """TX power, boost, RX gain, and 0 kept, 1 on trial or 2 went back."""
    return bytes([DONE, dbm, boost, gain, state])


def time_reply(ms_into_slot: int) -> bytes:
    """Filled in: how many ms after the start of the asker's slot the listen-up was heard, 0 to 9999, highest byte first."""
    if not 0 <= ms_into_slot < SLOT_SECONDS * 1000:
        raise ValueError("0 to 9999 ms")
    return bytes([DONE]) + ms_into_slot.to_bytes(2, "big")


def input_message(number: int, on: bool) -> bytes:
    if not 0 <= number < 128:
        raise ValueError("input 0 to 127")
    return bytes([INPUT, number * 2 + int(on)])
