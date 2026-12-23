# SPDX-License-Identifier: AGPL-3.0-or-later
"""Draws the README pictures from the pattern code and results/results.json:  python -m sim.figures"""
import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

from lorat import pattern

ROOT = Path(__file__).resolve().parent.parent
GREEN, RED, INK = "#0f6e56", "#c2481f", "#1d2733"
plt.rcParams.update({"font.size": 11, "axes.spines.top": False, "axes.spines.right": False, "text.color": INK, "axes.labelcolor": INK, "figure.facecolor": "white"})


def main():
    fig, ax = plt.subplots(1, 3, figsize=(12, 4), sharey=True)
    key = b"gate-example-key"
    for a, (title, k, slot, col) in zip(ax, [("open gate, slot 1000", key, 1000, GREEN), ("open gate, slot 1001", key, 1001, GREEN), ("open gate, wrong key", b"someone-elses-key", 1000, RED)]):
        a.scatter(range(64), pattern(k, "open gate", slot), marker="s", s=14, color=col)
        a.set(title=title, xlabel="time (ms)", xlim=(-1, 64), ylim=(-2, 129))
        a.grid(alpha=0.25)
    ax[0].set_ylabel("frequency spot")
    fig.tight_layout()
    fig.savefig(ROOT / "docs/img/pattern.png", dpi=130)

    r = json.loads((ROOT / "results/results.json").read_text())
    fig, ax = plt.subplots(1, 2, figsize=(12, 4.2), gridspec_kw={"width_ratios": [1, 1.25]})
    c = r["curve"]["2.4 GHz"]
    ax[0].plot([float(x) for x in c], [100 * v for v in c.values()], color=GREEN, lw=2.5, marker="o")
    ax[0].axhline(99, color=INK, lw=0.8, ls=":")
    ax[0].set(title="Heard first time", xlabel="tone strength over noise, per pip (dB)", ylabel="% of commands", ylim=(0, 104))
    ax[0].grid(alpha=0.25)
    need = r["needs"]["2.4 GHz"]["threshold"] / r["max_score"] * 100
    names = ["the real command, strong"] + list(r["attacks"])
    vals = [100] + [v["best_score"] / r["max_score"] * 100 for v in r["attacks"].values()]
    ax[1].barh(names[::-1], vals[::-1], color=([RED] * (len(names) - 1) + [GREEN]))
    ax[1].axvline(need, color=INK, lw=1.5, ls="--")
    ax[1].text(need + 1, 1, "opens past\nthis line", va="center")
    ax[1].set(title="Best score out of 4,000 tries each", xlabel="% of a perfect score")
    fig.tight_layout()
    fig.savefig(ROOT / "docs/img/results.png", dpi=130)


if __name__ == "__main__":
    main()
