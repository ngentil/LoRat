#!/usr/bin/env python3
"""A board made to crash at one stage of starting (LORAT_CRASH_AT), in Espressif's QEMU: it must restart, leave that stage out,
stay up, and say where it stopped.   python3 tools/qemu_crash.py qemu-system-xtensa bootloader.bin build-qemu-2 2"""
import os, socket, subprocess, sys, tempfile, time

qemu, bootloader, build, stage = sys.argv[1:5]
flash = os.path.join(tempfile.mkdtemp(), "flash.bin")
subprocess.run([sys.executable, "-m", "esptool", "--chip", "esp32s3", "merge-bin", "-o", flash, "--flash-size", "16MB",
                "--pad-to-size", "16MB", "0x0", bootloader, "0x8000", os.path.join(build, "partitions.bin"),
                "0x10000", os.path.join(build, "lorat.bin")], check=True, capture_output=True)
port = 6600 + os.getpid() % 1000
q = subprocess.Popen([qemu, "-M", "esp32s3", "-nographic", "-display", "none", "-monitor", "none",
                      "-drive", f"file={flash},if=mtd,format=raw",
                      "-chardev", f"socket,id=s0,host=127.0.0.1,port={port},server=on,wait=on", "-serial", "chardev:s0"],
                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
buf, s = b"", None
try:
    for _ in range(50):
        try:
            s = socket.create_connection(("127.0.0.1", port)); s.settimeout(0.5); break
        except OSError:
            time.sleep(0.2)
    want = b"stopped at" if stage == "1" else b'"start":"The last start stopped at'
    end, asked = time.time() + 90, 0
    while time.time() < end and want not in buf:
        try:
            buf += s.recv(4096)
        except socket.timeout:
            pass
        if stage != "1" and b"vectors pass" in buf.split(b"The last start")[-1] and b"The last start" in buf and time.time() - asked > 5:
            s.sendall(b'{"cmd":"info"}\n'); asked = time.time()
    quiet = time.time() + 5
    while time.time() < quiet:
        try:
            buf += s.recv(4096)
        except socket.timeout:
            pass
finally:
    q.kill()
text = buf.decode(errors="replace")
starts = 4 if stage == "2" else 2      # the PSRAM gets three set-ups before it's left out
ok = want in buf and text.count("rst:0x") == starts
print(("ok   " if ok else "FAIL ") + f"crash at stage {stage}: {starts - 1} restart(s), then it stays up")
for line in text.splitlines():
    if "stopped at" in line or "crashed" in line or (not ok and line.strip()):
        print("     " + line[-330:])
sys.exit(0 if ok else 1)
