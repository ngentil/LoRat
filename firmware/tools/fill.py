#!/usr/bin/env python3
"""How full the chip is, from the linked ELF: each memory region, what's in it and what's left. Run by `make size`."""
import subprocess, sys

REGIONS = [  # name, start, length, what it is
    ("flash code (irom)", 0x42000020, 0xFFFE0, "code that runs from flash through the instruction cache"),
    ("flash constants (drom)", 0x3C100020, 0xFFFE0, "constants read from flash through the data cache"),
    ("exception vectors", 0x40378000, 0x800, ""),
    ("core 1 code", 0x40378800, 0x1800, "core 1's sample-catching loop and its own decimator"),
    ("stacks, console, feed", 0x3FC8A000, 0x6000, "both cores' stacks, the console's lines, the samples on their way"),
    ("core 0 code", 0x40380000, 0x7000, "the receiver, the decimator, the sample feed, settings in flash"),
    ("data and the receiver", 0x3FC97000, 0x19000, "constants, variables and the receiver's working memory"),
    ("SRAM2 below the cache", 0x3FCF0000, 0x8000, "the board's settings and console buffers"),
    ("capture banks", 0x3FCB0000, 0x40000, "the radio's samples, 16 Msps, four 64 KB banks (fixed)"),
]
out = subprocess.run(["readelf", "-S", "-W", sys.argv[1]], capture_output=True, text=True, check=True).stdout
secs = []
for line in out.splitlines():
    parts = line.replace("[ ", "[").split()
    if len(parts) > 6 and parts[0].startswith("[") and parts[0] != "[Nr]":
        try:
            name, addr, size = parts[1], int(parts[3], 16), int(parts[5], 16)
        except ValueError:
            continue
        if addr and size:
            secs.append((name, addr, size))
print(f"{'region':26} {'used':>9} {'of':>9} {'left':>9}  {'%':>4}")
for name, start, length, what in REGIONS:
    used = sum(size for s, a, size in secs if start <= a < start + length)
    print(f"{name:26} {used:9d} {length:9d} {length - used:9d}  {100 * used // length:3d}%")
print("PSRAM: first-byte patterns 3 x 640 KB, next-byte 32 KB, lost 160 KB, scores 20 KB, ROM data 16 KB, tone finder 4 KB, a batch of patterns 2 KB, JSON 6 KB = 2160 KB of 8192 KB (26%), at 0x3C800000")
