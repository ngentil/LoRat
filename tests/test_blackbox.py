"""The black box reader: a page as the board writes it (firmware/src/box.h) comes back as rows, and a damaged one doesn't."""
import importlib.util
import pathlib
import zlib

SPEC = importlib.util.spec_from_file_location("blackbox", pathlib.Path(__file__).parents[1] / "tools" / "blackbox.py")
box = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(box)


def made(seq=7, rows=2, noise=0):
    body = b"".join(box.ROW.pack(100 + 5 * i, -3, 25, -14000, -61, 1 | 2 | 4 | 32, 1, 1, 0, 2, 3, 60) for i in range(rows))
    raw = box.HEAD.pack(0x31584F42, seq, 0, 220000000, 105000, 4, 57, rows, 1, 0, noise) + body.ljust(224, b"\xff")
    return raw[:8] + zlib.crc32(raw).to_bytes(4, "little") + raw[12:]


def test_page():
    seq, rows = box.page(made())
    assert seq == 7 and len(rows) == 2
    assert rows[0][:2] == [4, 100] and rows[0][3:9] == [-3, 12.5, -28000, -61, 1, "locked"]
    assert (rows[1][2] - rows[0][2]).total_seconds() == 5


def test_noise():
    assert box.page(made())[1][0][-4:] == [""] * 4
    row = box.page(made(noise=120 | 131 << 8 | 7 << 16 | 40 << 24))[1][1]
    assert row[-4:] == [60, 65.5, 7, 40] and len(row) == len(box.COLUMNS)


def test_damaged_or_empty():
    raw = bytearray(made())
    raw[40] ^= 1
    assert box.page(bytes(raw)) is None
    assert box.page(b"\xff" * 256) is None and box.page(b"") is None


def test_every_page_is_asked_for_newest_first():
    for following in range(0, 40):
        asked = [box.block(following, back, 32) for back in range(0, 32, 4)]
        assert sorted(asked) == list(range(0, 32, 4))
        assert asked[0] <= (following - 1) % 32 < asked[0] + 4
