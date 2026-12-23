# SPDX-License-Identifier: AGPL-3.0-or-later
"""Can an ESP32-S3 keep up? Turns the instruction counts from receiver/bench/run.sh into time.

    receiver/bench/run.sh > counts.txt && python -m receiver.speed counts.txt      # writes results/s3-speed.json

An estimate. The emulator counts instructions, not time, so they're scaled by code with a published time on a real S3.
"""
import json
import sys
from pathlib import Path

CPI = 1.5                     # cycles per instruction. Espressif's own code came out from 1.0 to 1.5, so this is the cautious end
CORES = 2 * 240e6             # cycles a second, both cores
CAPTURE = 0.59                # share of both cores spent catching samples: measured on a real S3 by esp32-sdr-trx (docs/receiver.md)
EXTRA_MEMORY = 20e6           # bytes a second out of PSRAM: assumed, on the slow side
PIP, SLOT = 65536 / 30e6, 10.0        # SLOT is for sha_speed.py


SHA_UNIT = 700                # cycles a block in the chip's SHA unit, loading and saving included (docs/SHA-SPEED.md)
SHA_CODE = 1358               # instructions a pattern round it (receiver/bench/sha.sh)
QUARTER = PIP / 4


def main():
    n = {k: int(v) for k, v in (l.split() for l in Path(sys.argv[1]).read_text().splitlines() if len(l.split()) == 2)}
    wrong = {k: v for k, v in n.items() if k.startswith("differences") and v}
    if wrong or abs(n["million"] - 1e6) > 1e4:
        sys.exit(f"don't trust these counts: {wrong or n['million']}")
    share = lambda cycles, seconds: cycles / (CORES * seconds)
    pattern = SHA_CODE * CPI + 4 * SHA_UNIT
    check = n["early_64"] / 64 * CPI + 32 / EXTRA_MEMORY * CORES / 2          # one pattern's first 20 pips: one 32-byte read
    sound = (n["resample_15"] * 64 / 15 + n["take_64"]) * CPI                 # each quarter pip
    reading = share(sound, QUARTER) + share((n["spectrum"] + n["loud_128"]) * CPI, PIP)
    parts = {"catching samples": CAPTURE,
             "listening": share(sound + (n["spectrum"] + n["hear_quarter"]) * CPI, QUARTER) + share(pattern, 2 * QUARTER),   # and a pattern for later every other quarter
             "first byte": reading + share(48 * check, QUARTER),
             "each byte after": reading + share(3 * pattern, QUARTER)}
    both = {k: parts[k] + CAPTURE for k in parts if k != "catching samples"}
    r = {"status": "estimate from an emulated ESP32-S3, not measured on a board", "cycles_per_instruction": CPI, "instructions": n,
         "share_of_both_cores": parts, "totals_shared_evenly": both,
         "first_core_if_it_does_all_of_lorats_work": {k: CAPTURE + 2 * (v - CAPTURE) for k, v in both.items()}}
    out = json.loads(json.dumps(r), parse_float=lambda x: round(float(x), 3))
    (Path(__file__).resolve().parent.parent / "results/s3-speed.json").write_text(json.dumps(out, indent=1) + "\n")
    print(json.dumps(out, indent=1))


if __name__ == "__main__":
    main()
