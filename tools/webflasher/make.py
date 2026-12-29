# SPDX-License-Identifier: AGPL-3.0-or-later
"""Builds the web flasher's page.   python tools/webflasher/make.py OUT FIRMWARE_FOLDER
FIRMWARE_FOLDER holds a firmware release: lorat.bin, lorat-esp32s3-n16r8.bin, SHA256SUMS and VERSION.
Espressif's esptool-js isn't kept in this repo: this fetches one exact version of it and checks it."""
import base64
import hashlib
import io
import shutil
import sys
import tarfile
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
URL = "https://registry.npmjs.org/esptool-js/-/esptool-js-0.8.0.tgz"
SHA512 = "y6hEAzwBgL4rdIoo1/SNQ08t9PrgjsziDkiPLZyKUK9cJHs6PUct8VHupNBt+mAaRk7DE49C7lyNORS91od4aQ=="
# esptool.js has these built in. Their licences were checked on 28 December 2026
PARTS = """The web flasher is part of LoRat, AGPL-3.0-or-later: https://github.com/ngentil/LoRat

esptool.js is esptool-js 0.8.0, by Espressif, unchanged: https://github.com/espressif/esptool-js
It's under the Apache License 2.0, below. It contains esp-flasher-stub (Apache-2.0 or MIT, Espressif),
pako (MIT and Zlib, Vitaly Puzrin, Andrei Tuputcyn, Jean-loup Gailly and Mark Adler) and atob-lite (MIT).

"""


def main() -> None:
    out, fw = Path(sys.argv[1]), Path(sys.argv[2])
    raw = urllib.request.urlopen(URL, timeout=60).read()
    if base64.b64encode(hashlib.sha512(raw).digest()).decode() != SHA512:
        sys.exit("esptool-js isn't the version that was checked")
    with tarfile.open(fileobj=io.BytesIO(raw)) as t:
        library, licence = (t.extractfile(f"package/{n}").read() for n in ("bundle.js", "LICENSE"))
    (out / "firmware").mkdir(parents=True, exist_ok=True)
    for f in (HERE / "index.html", HERE / "flash.js", ROOT / "docs/img/rat.svg", ROOT / "llms.txt"):
        shutil.copy(f, out)
    (out / "esptool.js").write_bytes(library)
    (out / "licences.txt").write_bytes(PARTS.encode() + licence)
    for n in ("lorat.bin", "lorat-esp32s3-n16r8.bin", "SHA256SUMS", "VERSION"):
        shutil.copy(fw / n, out / "firmware")
    print(out, "firmware", (fw / "VERSION").read_text().strip())


if __name__ == "__main__":
    main()
