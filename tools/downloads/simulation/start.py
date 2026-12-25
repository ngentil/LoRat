# SPDX-License-Identifier: AGPL-3.0-or-later
"""LoRat's simulation, with a menu. Start it with start.bat (Windows) or start.sh (Mac, Linux)."""
import hashlib
import subprocess
import sys
from pathlib import Path

from setup_env import ensure

HERE = Path(__file__).resolve().parent
MENU = [
    ("See the pattern for a command (instant)", None),
    ("Main simulation: noise, crystal error, interference and attacks (a few minutes)", "sim.simulate"),
    ("Draft protocol: messages and answers (about five minutes)", "sim.protocol"),
    ("Redraw the pictures from the last results", "sim.figures"),
]


def show_pattern() -> None:
    from lorat import PIPS, SPOTS, pattern
    words = input("Key (any words, made up) [example]: ").strip() or "example"
    key = hashlib.sha256(words.encode()).digest()                      # any length of words makes a full-length key
    command = input("Command [on]: ").strip() or "on"
    slot = input("Time slot, a number [1000]: ").strip() or "1000"
    if not slot.isdigit():
        print("That isn't a number.")
        return
    spots = [int(s) for s in pattern(key, command, int(slot))]
    print(f"\n{PIPS} tones over {SPOTS} frequencies. Across is time, up is frequency:\n")
    for top in range(SPOTS - 8, -1, -8):
        print("  " + "".join("#" if top <= s < top + 8 else "." for s in spots))
    print("\nChange the key, the command or the time slot, and it's a different pattern.")


def main() -> None:
    ensure((HERE / "requirements.txt").read_text().split())
    print("LoRat simulation. It's a simulation, not a radio: real boards do worse.")
    while True:
        print()
        for i, (what, _) in enumerate(MENU, 1):
            print(f"  {i}. {what}")
        print("  q. Quit")
        try:
            a = input("Which? ").strip().lower()
        except EOFError:
            return
        if a in ("q", "quit"):
            return
        if not a.isdigit() or not 1 <= int(a) <= len(MENU):
            continue
        module = MENU[int(a) - 1][1]
        if module is None:
            show_pattern()
        elif subprocess.run([sys.executable, "-m", module], cwd=HERE).returncode == 0:
            print("\nDone. Numbers are in the results folder, pictures in docs/img.")


if __name__ == "__main__":
    main()
