#!/usr/bin/env python3
"""The firmware on an emulated ESP32-S3 (Espressif's QEMU), built without the radio: it boots from flash with ESP-IDF's
bootloader, checks its patterns against the vectors with the chip's SHA unit, answers the console on UART0, refuses
what it must, and keeps its settings in flash through a restart. QEMU has no radio and no octal PSRAM, so those parts
can only be checked on a board.   python3 tools/qemu_check.py qemu-system-xtensa bootloader.bin build-qemu"""
import json, os, socket, subprocess, sys, tempfile, time

qemu, bootloader, build = sys.argv[1:4]
tmp = tempfile.mkdtemp()
flash = os.path.join(tmp, "flash.bin")
subprocess.run([sys.executable, "-m", "esptool", "--chip", "esp32s3", "merge-bin", "-o", flash, "--flash-size", "16MB",
                "--pad-to-size", "16MB", "0x0", bootloader, "0x8000", os.path.join(build, "partitions.bin"),
                "0x10000", os.path.join(build, "lorat.bin")], check=True, capture_output=True)
port = 5555 + os.getpid() % 1000
def start():
    return subprocess.Popen([qemu, "-M", "esp32s3", "-nographic", "-display", "none", "-monitor", "none",
                             "-drive", f"file={flash},if=mtd,format=raw",
                             "-chardev", f"socket,id=s0,host=127.0.0.1,port={port},server=on,wait=on", "-serial", "chardev:s0"],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
def connect():
    for _ in range(50):
        try:
            c = socket.create_connection(("127.0.0.1", port)); c.settimeout(0.5); return c
        except OSError:
            time.sleep(0.2)
q = start()
fails = []
def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond: fails.append(what)
try:
    s = connect()
    buf = b""
    def read_until(token, secs):
        global buf
        end = time.time() + secs
        while time.time() < end:
            if token.encode() in buf:
                i = buf.index(token.encode()); j = buf.find(b"\n", i)
                if j >= 0:
                    line = buf[buf.rfind(b"\n", 0, i) + 1:j]; buf = buf[j + 1:]
                    return line.decode(errors="replace")
            try:
                buf += s.recv(4096)
            except socket.timeout:
                pass
        return None
    def cmd(obj):
        global buf
        buf = b""
        s.sendall((json.dumps(obj) + "\n").encode())
        line = read_until('"ok"', 20)
        return json.loads(line) if line else {}
    boot = read_until("vectors", 60)
    check(boot is not None and "vectors pass" in boot, f"boots and its patterns match the vectors: {boot}")
    check(boot is not None and "sha unit 1" in boot, "the SHA unit gives the same answers as the plain C")
    check("not" not in (read_until("rest of", 20) or "not"), "a core can sleep, and its timer wakes it on time")
    r = cmd({"cmd": "info"})
    check(r.get("link") == "lorat" and r.get("ok") is True, "info says the link is LoRat")
    check(r.get("lorat", {}).get("psram") is False, "and that there's no PSRAM here (QEMU)")
    r = cmd({"cmd": "selftest"})
    check("patterns match" in r.get("detail", ""), f"selftest: {r.get('detail')}")
    r = cmd({"cmd": "config", "config": {"name": "rx", "role": "RX", "outputs": [{"ch": 1, "pin": 33}]}})
    check(r.get("ok") is False and "pin" in r.get("error", ""), "a forbidden pin is refused")
    r = cmd({"cmd": "ble_keep"})
    check(r.get("ok") is False and "Bluetooth" in r.get("error", ""), "Bluetooth commands say why not")
    good = {"cmd": "config", "config": {"name": "Example pump", "role": "RX", "group": "0a0b0c0d",
            "key": "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff",
            "outputs": [{"ch": 1, "pin": 5, "name": "Relay 1"}], "lorat": {"peers": ["11111111"]}}}
    r = cmd(good)
    check(r.get("ok") is True, "a good setup is saved")
    r = cmd({"cmd": "lorat", "do": "ping"})
    check(r.get("ok") is False and "PSRAM" in r.get("error", ""), "ping says why it can't run without PSRAM")
    # the power is cut, and comes back (the flash file stays)
    q.kill(); q.wait(); s.close()
    q = start(); s = connect(); buf = b""
    boot = read_until("vectors", 60)
    check(boot is not None, "starts again after a power cut")
    r = cmd({"cmd": "info"})
    check(r.get("config", {}).get("name") == "Example pump", "the settings are still there after the restart")
    check("00112233" not in json.dumps(r), "and the key never comes back")
finally:
    q.kill()
print("qemu test " + ("passed" if not fails else f"FAILED: {len(fails)}"))
sys.exit(1 if fails else 0)
