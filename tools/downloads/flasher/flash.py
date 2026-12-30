# SPDX-License-Identifier: AGPL-3.0-or-later
"""Puts LoRat's firmware on an ESP32-S3 N16R8 over USB. Start it with flash.bat (Windows) or flash.sh (Mac, Linux)."""
import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path

from setup_env import ensure

HERE = Path(__file__).resolve().parent
FW = HERE / "firmware"
FULL, APP = FW / "lorat-esp32s3-n16r8.bin", FW / "lorat.bin"
APP_AT, TABLE_AT, TABLE_LEN, TABLE_END, SLOT_AT = 0x10000, 0x8000, 0xC00, 0x9000, 0xE000
# The layout before there was room for two firmwares (up to 0.1.59). Those boards can be updated too
OLD_TABLE = "e5e0d1c1be36ce41f2aa056dc1057217f85757b2b637930aab238679029cb17b"


def esptool(port: str, *args: str, show: bool = True) -> str:
    cmd = [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", port, *args]
    if show:
        if subprocess.run(cmd).returncode:
            sys.exit("\nThat didn't work. Hold BOOT, tap RST, let go of BOOT, and run this again.")
        return ""
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        print(r.stdout[-600:], r.stderr[-600:])
        sys.exit("\nCouldn't talk to the board. Close anything else using it. Or hold BOOT, tap RST, let go of BOOT, and run this again.")
    return r.stdout


def check_files() -> None:
    for line in (FW / "SHA256SUMS").read_text().splitlines():
        want, name = line.split()
        if hashlib.sha256((FW / name.lstrip("*")).read_bytes()).hexdigest() != want:
            sys.exit(f"{name} is damaged. Download the zip again.")


def pick_port() -> str:
    from serial.tools import list_ports
    ports = [p for p in list_ports.comports() if p.vid == 0x303A]        # Espressif's own USB
    if not ports:
        sys.exit("No ESP32-S3 found. Use the board's USB port (not UART or COM), and a cable that carries data: many only charge.")
    if len(ports) == 1:
        return ports[0].device
    for i, p in enumerate(ports, 1):
        print(f"  {i}. {p.device}  {p.serial_number or ''}")
    while True:
        a = input("Which board? ").strip()
        if a.isdigit() and 1 <= int(a) <= len(ports):
            return ports[int(a) - 1].device


def right_board(text: str) -> str | None:
    """None if it's an N16R8, or what's wrong."""
    if "ESP32-S3" not in text:
        return "This isn't an ESP32-S3."
    if "16MB" not in text:
        return "This board doesn't have 16 MB of flash. LoRat needs an ESP32-S3 N16R8."
    if "8MB" not in text.split("Features:")[-1].split("\n")[0]:
        return "This board doesn't show 8 MB of PSRAM. LoRat needs an ESP32-S3 N16R8."
    return None


def has_lorat(port: str) -> bool:
    """LoRat's layout is on it already, so the app can be swapped and the settings left alone."""
    with tempfile.TemporaryDirectory() as d:
        f = Path(d) / "part.bin"
        esptool(port, "read-flash", hex(TABLE_AT), hex(TABLE_LEN), str(f), show=False)
        table = f.read_bytes()
        esptool(port, "read-flash", hex(APP_AT), "0x100", str(f), show=False)
        known = table == FULL.read_bytes()[TABLE_AT:TABLE_AT + TABLE_LEN] or hashlib.sha256(table).hexdigest() == OLD_TABLE
        return known and f.read_bytes()[0x30:0x70] == APP.read_bytes()[0x30:0x70]


def update(port: str) -> None:
    """In an order that leaves a board that starts if the power goes between two parts: the firmware, then which firmware to start, then the layout and
    the startup program. The settings are between them and aren't touched."""
    full = FULL.read_bytes()
    with tempfile.TemporaryDirectory() as d:
        for i, (at, data) in enumerate([(APP_AT, APP.read_bytes()), (SLOT_AT, full[SLOT_AT:APP_AT]), (TABLE_AT, full[TABLE_AT:TABLE_END]), (0, full[:TABLE_AT])]):
            f = Path(d) / f"part{i}.bin"
            f.write_bytes(data)
            esptool(port, "write-flash", hex(at), str(f))


def main() -> None:
    ensure(["esptool==5.7.0"])
    print(f"LoRat flasher, firmware {(FW / 'VERSION').read_text().strip()}\nExperimental: don't use it to control anything real.\n")
    check_files()
    port = pick_port()
    print(f"Looking at the board on {port}...")
    wrong = right_board(esptool(port, "flash-id", show=False))
    if wrong:
        sys.exit(wrong)
    if has_lorat(port):
        print("It has LoRat on it already.\n  1. Update it, and keep its settings\n  2. Fresh install: wipes its settings, key and peer\n  3. Stop")
        a = input("Which? ").strip()
    else:
        print("It doesn't have LoRat on it, so this is a fresh install. Everything on the board is replaced.")
        a = "2"
    if a == "1":
        update(port)
    elif a == "2":
        if input("Type WIPE to go on, or anything else to stop: ").strip() != "WIPE":
            sys.exit("Stopped. Nothing was changed.")
        esptool(port, "erase-flash")
        esptool(port, "write-flash", "0x0", str(FULL))
    else:
        sys.exit("Stopped. Nothing was changed.")
    print("\nDone. If the board's light stays off, press RST. Set the board up with the LoRat app.")


if __name__ == "__main__":
    main()
