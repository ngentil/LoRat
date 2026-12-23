#!/bin/sh
# Counts what the SHA unit saves, on an emulated ESP32-S3. Needs the same tools as run.sh.
cd "$(dirname "$0")" && T=$(mktemp -d)
xtensa-esp32s3-elf-gcc -O3 -mlongcalls -nostartfiles -ffunction-sections -Wl,--gc-sections -T link.ld start.S sha.c ../rx.c ../s3.S -lm -lc -lgcc -o "$T/sha.elf" &&
timeout 60 qemu-system-xtensa -M esp32s3 -nographic -icount shift=0,sleep=off -kernel "$T/sha.elf" -serial mon:stdio 2>/dev/null | sed '/END/q'
