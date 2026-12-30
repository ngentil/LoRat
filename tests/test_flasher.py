"""The two installers for a computer write the same parts in the same order, and still know a board from before there was room for two firmwares."""
import hashlib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/downloads/flasher"))
JS = (ROOT / "tools/webflasher/flash.js").read_text()


def load(monkeypatch, tmp_path):
    import types
    monkeypatch.setitem(sys.modules, "setup_env", types.SimpleNamespace(ensure=lambda *a: None))
    sys.modules.pop("flash", None)
    import flash
    full = bytes(range(256)) * 0x100 + b"app" * 9000
    (tmp_path / "full").write_bytes(full)
    (tmp_path / "app").write_bytes(full[0x10000:])
    monkeypatch.setattr(flash, "FULL", tmp_path / "full")
    monkeypatch.setattr(flash, "APP", tmp_path / "app")
    return flash, full


def test_update_leaves_the_settings(monkeypatch, tmp_path):
    flash, full = load(monkeypatch, tmp_path)
    old = bytearray(b"\x11" * len(full))
    order = []

    def esptool(port, what, at, file, show=True):
        data = Path(file).read_bytes()
        order.append(int(at, 16))
        old[int(at, 16):int(at, 16) + len(data)] = data
    monkeypatch.setattr(flash, "esptool", esptool)
    flash.update("x")
    assert order == [0x10000, 0xE000, 0x8000, 0]
    assert old[0x9000:0xE000] == b"\x11" * 0x5000
    assert old[:0x9000] == full[:0x9000] and old[0xE000:] == full[0xE000:]


def test_old_boards_are_known(monkeypatch, tmp_path):
    flash, full = load(monkeypatch, tmp_path)
    app = full[0x10000:]
    for table, want in ((full[0x8000:0x8C00], True), (b"older" + bytes(0xC00 - 5), True), (b"not ours" + bytes(0xC00 - 8), False)):
        monkeypatch.setattr(flash, "OLD_TABLE", hashlib.sha256(b"older" + bytes(0xC00 - 5)).hexdigest())

        def esptool(port, what, at, n, file, show=True):
            Path(file).write_bytes(table if at == "0x8000" else app[:0x100])
        monkeypatch.setattr(flash, "esptool", esptool)
        assert flash.has_lorat("x") is want


def test_the_web_one_matches(monkeypatch, tmp_path):
    flash, _ = load(monkeypatch, tmp_path)
    assert re.search(r'OLD_TABLE = "([0-9a-f]{64})"', JS).group(1) == flash.OLD_TABLE
    part = JS[JS.index("const parts ="):]
    part = part[:part.index("];")]
    assert re.findall(r"address: (\w+)", part) == ["APP_AT", "SLOT_AT", "TABLE_AT", "0"]
    for name, js in (("APP_AT", "APP_AT"), ("TABLE_AT", "TABLE_AT"), ("SLOT_AT", "SLOT_AT"), ("TABLE_END", "TABLE_END")):
        assert int(re.search(js + r" = (0x[0-9a-f]+)", JS).group(1), 16) == getattr(flash, name)
