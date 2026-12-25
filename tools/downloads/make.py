# SPDX-License-Identifier: AGPL-3.0-or-later
"""Builds the two zips on the Downloads list.   python tools/downloads/make.py OUT [FIRMWARE_FOLDER]
FIRMWARE_FOLDER holds a firmware release: lorat.bin, lorat-esp32s3-n16r8.bin, SHA256SUMS and VERSION. Without it, only the simulation."""
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent


def build(out: Path, top: str, files: dict[str, Path]) -> None:
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for name, path in sorted(files.items()):
            info = zipfile.ZipInfo(f"{top}/{name}", (2026, 1, 1, 0, 0, 0))
            info.external_attr = (0o755 if name.endswith(".sh") else 0o644) << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, path.read_bytes())
    print(out, out.stat().st_size, "bytes")


def common(folder: str) -> dict[str, Path]:
    d = {p.name: p for p in (HERE / folder).iterdir() if p.is_file()}
    return d | {"setup_env.py": HERE / "setup_env.py", "LICENSE.txt": ROOT / "LICENSE"}


def main() -> None:
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    sim = common("simulation") | {"requirements.txt": ROOT / "requirements.txt"}
    for pattern in ("lorat/*.py", "sim/*.py", "receiver/*.py", "results/*.json", "docs/img/*.png", "tests/vectors.json"):
        sim |= {p.relative_to(ROOT).as_posix(): p for p in ROOT.glob(pattern)}
    build(out / "lorat-simulation.zip", "lorat-simulation", sim)
    if len(sys.argv) > 2:
        fw = Path(sys.argv[2])
        names = ("lorat.bin", "lorat-esp32s3-n16r8.bin", "SHA256SUMS", "VERSION")
        build(out / "lorat-flasher.zip", "lorat-flasher", common("flasher") | {f"firmware/{n}": fw / n for n in names})


if __name__ == "__main__":
    main()
