#!/usr/bin/env python3
"""Two firmwares, on an emulated ESP32-S3: a new one is tried, kept or undone, and one that's damaged is never left running. Also, a board from
before there was room for two keeps its settings when it's changed over.   python3 tools/qemu_slots.py qemu-system-xtensa bootloader.bin build-qemu
The emulator doesn't restart the second core by itself, so every restart here is a power cut."""
import hashlib, json, os, shutil, socket, struct, subprocess, sys, tempfile, time, zlib

qemu, bootloader, build = sys.argv[1:4]
tmp = tempfile.mkdtemp(); flash = os.path.join(tmp, "flash.bin"); fails = []; port = 6600 + os.getpid() % 1000
read = lambda f: open(f, "rb").read()
def merged(table):
    subprocess.run([sys.executable, "-m", "esptool", "--chip", "esp32s3", "merge-bin", "-o", flash, "--flash-mode", "dio", "--flash-freq", "80m", "--flash-size", "16MB",
                    "--pad-to-size", "16MB", "0x0", bootloader, "0x8000", table, "0x10000", os.path.join(build, "lorat.bin")], check=True, capture_output=True)
    return bytearray(read(flash))
def check(ok, what):
    print(("ok   " if ok else "FAIL ") + what, flush=True)
    if not ok: fails.append(what)
class Board:
    def __enter__(self):
        self.p = subprocess.Popen([qemu, "-M", "esp32s3", "-nographic", "-display", "none", "-monitor", "none", "-drive", f"file={flash},if=mtd,format=raw",
                                   "-chardev", f"socket,id=s0,host=127.0.0.1,port={port},server=on,wait=on", "-serial", "chardev:s0"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(60):
            try: self.c = socket.create_connection(("127.0.0.1", port)); break
            except OSError: time.sleep(.1)
        self.c.settimeout(.3); self.b = b""
        if not self.line(b"vectors", 60): self.__exit__(); raise RuntimeError("the board didn't start")
        self.line(b"rest of", 10); return self
    def __exit__(self, *a): self.p.kill(); self.p.wait(); self.c.close()
    def cut(self): self.__exit__(); time.sleep(.3); self.__enter__()
    def line(self, token, secs):
        end = time.time() + secs
        while time.time() < end:
            if token in self.b:
                i = self.b.index(token); j = self.b.find(b"\n", i)
                if j >= 0: l = self.b[self.b.rfind(b"\n", 0, i) + 1:j]; self.b = self.b[j + 1:]; return l
            try: self.b += self.c.recv(4096)
            except socket.timeout: pass
    def cmd(self, o): self.b = b""; self.c.sendall(json.dumps(o).encode() + b"\n"); l = self.line(b'"ok"', 60); return json.loads(l) if l else {}
    def slot(self, do="", **k): return self.cmd(dict(cmd="slot", do=do, **k))
def table(*rows):                                             # ESP-IDF's format
    b = b"".join(b"\xaa\x50" + struct.pack("<BBII", t, s, at, n) + name.encode().ljust(16, b"\0") + bytes(4) for name, t, s, at, n in rows)
    return b + b"\xeb\xeb" + b"\xff" * 14 + hashlib.md5(b).digest()
try:
    app = read(os.path.join(build, "lorat.bin")); n = len(app); new = merged(os.path.join(build, "partitions.bin"))
    old = os.path.join(tmp, "old.bin")
    open(old, "wb").write(table(("nvs", 1, 2, 0x9000, 0x6000), ("phy_init", 1, 1, 0xF000, 0x1000), ("factory", 0, 0, 0x10000, 0x200000)).ljust(0xC00, b"\xff"))
    merged(old)
    with Board() as q:
        check(q.cmd({"cmd": "config", "config": {"name": "Shed", "role": "RX", "group": "0a0b0c0d", "key": "00112233445566778899aabbccddeeff" * 2, "lorat": {"peers": ["11111111"], "slow": True}}}).get("ok") is True
              and q.slot().get("slot", -1) == -1, "a board with room for one firmware is set up")
    f = bytearray(read(flash))
    for at, end in ((0x10000, 0x10000 + n), (0xE000, 0x10000), (0x8000, 0x9000), (0, 0x8000)): f[at:end] = new[at:end]
    open(flash, "wb").write(f)
    with Board() as q:
        i = q.cmd({"cmd": "info"}); c = i.get("config", {})
        check(c.get("name") == "Shed" and c.get("lorat", {}).get("peers") == ["11111111"] and i.get("has_key") is True, "changed over to two: its name, peer and key are still there")
        r = q.slot("copy", n=n, sha=n, of=1); check(r.get("sha256") == hashlib.sha256(app).hexdigest(), "the second one is written, and checks out")
        q.slot("try"); q.cut(); r = q.slot(); check(r.get("slot") == 1 and r.get("trial") is True, "told to try it: it runs, on trial")
        q.cut(); check(q.slot().get("slot") == 0, "never confirmed: back on the old one")
        q.slot("try"); q.cut(); q.slot("keep"); q.cut(); r = q.slot(); check(r.get("slot") == 1 and not r.get("trial"), "tried and kept: it stays")
    entry = lambda seq, state: struct.pack("<I", seq) + b"\xff" * 20 + struct.pack("<II", state, zlib.crc32(struct.pack("<I", seq), 0xFFFFFFFF) & 0xFFFFFFFF)
    bad = bytearray(app); bad[90000] ^= 1
    for what, image in (("one wrong bit in the new one", bad), ("half of the new one", app[:n // 2])):
        f = bytearray(new); f[0x310000:0x310000 + len(image)] = image; f[0xE000:0xE020] = entry(1, 2); f[0xF000:0xF020] = entry(2, 0)
        open(flash, "wb").write(f)
        with Board() as q: check(q.slot().get("slot") == 0, what + ": it never runs")
finally:
    shutil.rmtree(tmp)
print("slots:", "failed" if fails else "all ok"); sys.exit(bool(fails))
