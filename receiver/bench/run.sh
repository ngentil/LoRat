#!/bin/sh
# Counts instructions on an emulated ESP32-S3. Needs Espressif's xtensa-esp-elf compiler and qemu-xtensa on the PATH.
cd "$(dirname "$0")" && T=$(mktemp -d)
xtensa-esp32s3-elf-gcc -O3 -c -mlongcalls -Dv_fft512=p_fft512 -Dv_window=p_window -Dv_fir15=p_fir15 -Dv_turn32=p_turn32 -Dv_take=p_take -Dv_levels=p_levels -Dv_add_rows=p_add_rows ../plain.c -o "$T/plain.o" &&
xtensa-esp32s3-elf-gcc -O3 -mlongcalls -nostartfiles -T link.ld start.S bench.c ../rx.c ../s3.S "$T/plain.o" -lm -lc -lgcc -o "$T/bench.elf" &&
timeout 60 qemu-system-xtensa -M esp32s3 -nographic -icount shift=0,sleep=off -kernel "$T/bench.elf" -serial mon:stdio 2>/dev/null | sed '/END/q'
