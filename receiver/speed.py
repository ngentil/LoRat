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
PIP, SLOT = 65536 / 30e6, 10.0


def main():
    n = {k: int(v) for k, v in (l.split() for l in Path(sys.argv[1]).read_text().splitlines() if len(l.split()) == 2)}
    wrong = {k: v for k, v in n.items() if k.startswith("differences") and v}
    if wrong or abs(n["million"] - 1e6) > 1e4:
        sys.exit(f"don't trust these counts: {wrong or n['million']}")
    share = lambda instructions, seconds: instructions * CPI / (CORES * seconds)
    sound = 4 * (n["resample_15"] * 64 / 15 + n["take_64"])        # each of these is for one pip
    listening = share(sound + 4 * (n["spectrum"] + 2 * n["rank_all"] + n["add_listen"]), PIP)
    first = share(sound + n["spectrum"] + n["rank_spots"] + n["add_first"], PIP) + 10240 / EXTRA_MEMORY / PIP / 2
    after = share(sound + n["spectrum"] + n["rank_spots"] + n["add_next"], PIP) + share(512 * n["pattern"], PIP * 64)
    ahead = share(10240 * n["pattern"], SLOT)                      # working out the first-byte patterns, once a slot
    parts = {"catching samples": CAPTURE, "working out patterns ahead": ahead, "listening": listening, "first byte": first, "each byte after": after}
    r = {"status": "estimate from an emulated ESP32-S3, not measured on a board", "cycles_per_instruction": CPI, "instructions": n,
         "share_of_both_cores": parts,
         "totals": {k: parts[k] + CAPTURE + ahead for k in ("listening", "first byte", "each byte after")}}
    out = json.loads(json.dumps(r), parse_float=lambda x: round(float(x), 3))
    (Path(__file__).resolve().parent.parent / "results/s3-speed.json").write_text(json.dumps(out, indent=1) + "\n")
    print(json.dumps(out, indent=1))


if __name__ == "__main__":
    main()
