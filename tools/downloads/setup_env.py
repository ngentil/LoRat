# SPDX-License-Identifier: AGPL-3.0-or-later
"""Makes a private Python environment beside this file the first time, so nothing else on the computer changes. Then runs in it."""
import os
import subprocess
import sys
import venv
from pathlib import Path

HERE = Path(__file__).resolve().parent


def ensure(packages: list[str]) -> None:
    """Returns only inside the environment, with the packages there."""
    if sys.version_info < (3, 10):
        sys.exit("This needs Python 3.10 or newer: https://www.python.org/downloads/")
    env = HERE / "python-env"
    py = env / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    if Path(sys.prefix).resolve() == env.resolve():
        return
    ready, want = env / "ready.txt", "\n".join(packages)
    if not (py.exists() and ready.exists() and ready.read_text() == want):
        print("First run: getting what it needs from the internet. This takes a minute.", flush=True)
        try:
            venv.create(env, with_pip=True, clear=True)
            subprocess.run([str(py), "-m", "pip", "install", "-q", "--disable-pip-version-check", *packages], check=True)
        except subprocess.CalledProcessError:
            sys.exit("Couldn't set it up. Check the internet connection. On Ubuntu or Debian, this may be needed first: sudo apt install python3-venv")
        ready.write_text(want)
    raise SystemExit(subprocess.run([str(py), *sys.argv]).returncode)
