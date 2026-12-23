#!/bin/sh
# Counts instructions on an emulated ESP32-S3. Needs Espressif's xtensa-esp-elf compiler and qemu-xtensa on the PATH.
cd "$(dirname "$0")" && T=$(mktemp -d)
xtensa-esp32s3-elf-gcc -O3 -mlongcalls -nostartfiles -T link.ld start.S bench.c ../rx.c -lm -lc -lgcc -o "$T/bench.elf" &&
timeout 60 qemu-system-xtensa -M esp32s3 -nographic -icount shift=0,sleep=off -kernel "$T/bench.elf" -serial mon:stdio 2>/dev/null | sed '/END/q'
