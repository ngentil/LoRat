# SPDX-License-Identifier: AGPL-3.0-or-later
"""What the S3's SHA-256 unit would save: receiver/bench/sha.sh > sha.txt && python -m receiver.sha_speed sha.txt

An estimate. The instructions are counted on an emulated S3. The unit's own time is a published figure, not measured by us.
"""
import json
import sys
from pathlib import Path

from .speed import CORES, CPI, PIP, SLOT

UNIT = 700                    # cycles a block, loading and saving included: the slow end of a published 400 to 700 (docs/SHA-SPEED.md)
ROOT = Path(__file__).resolve().parent.parent


def main():
    n = {k: int(v) for k, v in (l.split() for l in Path(sys.argv[1]).read_text().splitlines() if len(l.split()) == 2)}
    if n["differences_dropin"] or n["differences_tight"]:
        sys.exit("the unit gave different patterns")
    old = json.loads((ROOT / "results/s3-speed-first.json").read_text())
    parts, was = old["share_of_both_cores"], old["instructions"]["pattern"] * CPI
    out = {"status": "estimate: instructions counted on an emulated ESP32-S3, the SHA unit's time from published figures", "counts": n,
           "cycles_a_pattern": {"now": round(was)}, "totals": {"now": old["totals"]}}
    for name in ("dropin", "tight"):
        c = n["pattern_" + name] * CPI + 4 * UNIT              # four blocks a pattern
        ahead, later = (k * c / (CORES * t) for k, t in ((10240, SLOT), (512, PIP * 64)))
        rest = parts["each byte after"] - 512 * was / (CORES * PIP * 64)
        base = parts["catching samples"] + ahead
        out["cycles_a_pattern"][name] = round(c)
        out["totals"][name] = {"listening": round(base + parts["listening"], 3), "first byte": round(base + parts["first byte"], 3),
                               "each byte after": round(base + rest + later, 3)}
    (ROOT / "results/sha-speed.json").write_text(json.dumps(out, indent=1) + "\n")
    print(json.dumps(out, indent=1))


if __name__ == "__main__":
    main()
