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
ESPRESSIF_FFT = 20139         # cycles, published for 256 points on the S3
PIP, SLOT = 65536 / 30e6, 10.0


def main():
    n = {k: int(v) for k, v in (l.split() for l in Path(sys.argv[1]).read_text().splitlines() if len(l.split()) == 2)}
    share = lambda cycles, seconds: cycles / (CORES * seconds)
    sound = n["resample_15"] * 256 / 15 * CPI                      # per pip
    fft = lambda name: (n[name] - n["fft256"]) * CPI + ESPRESSIF_FFT
    listen = lambda steps, fast: sound + steps * ((fft("spectrum") + fft("spectrum_half") if fast else (n["spectrum"] + n["spectrum_half"]) * CPI) + n["listen_quarter"] * CPI)
    ahead = share(10240 * n["pattern"] * CPI, SLOT)                # working out the first-byte patterns, once a slot
    first = share(sound + (n["spectrum_half"] + n["rank"] + n["add_first"]) * CPI, PIP) + 10240 / EXTRA_MEMORY / PIP / 2
    nxt = share(sound + (n["spectrum_half"] + n["rank"] + n["add_next"]) * CPI, PIP) + share(512 * n["pattern"] * CPI, PIP * 64)
    r = {
        "status": "estimate from an emulated ESP32-S3, not measured on a board",
        "cycles_per_instruction": CPI, "instructions": n,
        "share_of_both_cores": {
            "catching samples": CAPTURE, "working out patterns ahead": ahead,
            "listening, as written": listen(4, False) / (CORES * PIP), "listening, with Espressif's FFT": listen(4, True) / (CORES * PIP),
            "listening, with Espressif's FFT and half the start times": listen(2, True) / (CORES * PIP),
            "first byte": first, "each byte after": nxt},
    }
    s = r["share_of_both_cores"]
    r["totals"] = {**{k: s[k] + CAPTURE + ahead for k in s if k.startswith("listening")}, "first byte": first + CAPTURE, "each byte after": nxt + CAPTURE}
    r["totals without catching samples, as with a separate radio chip"] = {k: v - CAPTURE for k, v in r["totals"].items()}
    out = json.loads(json.dumps(r), parse_float=lambda x: round(float(x), 3))
    (Path(__file__).resolve().parent.parent / "results/s3-speed.json").write_text(json.dumps(out, indent=1) + "\n")
    print(json.dumps(out, indent=1))


if __name__ == "__main__":
    main()
