#!/bin/sh
# Checks the radio's filter in Espressif's emulator. Needs the same tools as receiver/bench/run.sh. Fails if any sample differs.
cd "$(dirname "$0")" && B=../../receiver/bench && T=$(mktemp -d)
G="xtensa-esp32s3-elf-gcc -O2 -mlongcalls -ffreestanding -fno-builtin -I../sdr"
$G -c -DDSP_FUNC=dsp_unit_new '-DDSP_NAME(x)=x' -DDSP_ATTR= ../sdr/dsp_fast.c -o "$T/new.o" &&
$G -nostartfiles -T $B/link.ld $B/start.S dsp_check.c ../sdr/dsp.c ../sdr/dsp_fast.S "$T/new.o" -lc -lgcc -o "$T/check.elf" &&
timeout 100 "${1:-qemu-system-xtensa}" -M esp32s3 -nographic -icount shift=0,sleep=off -kernel "$T/check.elf" -serial mon:stdio 2>/dev/null </dev/null | sed '/END/q' | tee "$T/out"
grep -q "differences_in_filter 0$" "$T/out"
