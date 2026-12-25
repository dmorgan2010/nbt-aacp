"""The USB stick's file for slot B: upstream's release with nbt_cluster and the plugin from build_foundry.py.

Upstream's release brings everything else, above all the start-up guard and the loader, which both slots share: iDrive does
not start with a bad one, and the Foundry build's own were never tried in a car. Its own installer writes the file.
    python scripts/build_foundry.py && python scripts/usb_package.py --version 2026.12.25.1-abcdef12+MGAUGE
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parent.parent
RELEASE = "2026.12.24.150-31509936"
NAME = "NBT-AndroidAuto-Installer-%s-python" % RELEASE
URL = "https://github.com/valinet/nbt-aacp/releases/download/v%s/%s.zip" % (RELEASE, NAME)
SHA256 = "2cb6249a58264de8d832bf4988f5bcd48760d82e3c45a8e402f9477d48b2a053"
OURS = ("nbt_cluster", "libNbtAndroidAutoMain.so")
GAUGE = {"source": "rt/m-gauge", "target": "/var/opt/hmi/data/rw/NbtAndroidAutoRT/m-gauge", "mode": "644"}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--version", required=True, help="shown on iDrive's About page; another one each time")
    ap.add_argument("--programs", type=Path, default=ROOT / "build/foundry/programs")
    ap.add_argument("--gauge", nargs=2, default=("7000", "6500"), metavar=("FULL", "RED"), help="rpm, as in build_foundry.py")
    ap.add_argument("--work", type=Path, default=ROOT / "build/foundry/usb-work")
    ap.add_argument("--out", type=Path, default=ROOT / "build/foundry/usb")
    a = ap.parse_args()
    for folder in (a.work, a.out):
        folder.mkdir(parents=True, exist_ok=False)
    archive = a.work / "release.zip"
    urllib.request.urlretrieve(URL, archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != SHA256:
        raise SystemExit("Not upstream's release " + RELEASE)
    with zipfile.ZipFile(archive) as z:
        z.extractall(a.work)
    payload = a.work / NAME / "payload"
    manifest = json.loads((payload / "manifest.json").read_text(encoding="utf-8"))
    files = {e["source"]: e for e in manifest["files"]}
    if manifest["layout"] != "slots" or GAUGE["source"] in files:
        raise SystemExit("Unexpected release manifest")
    changed = {"slot/" + name: (a.programs / name).read_bytes() for name in OURS}
    changed[GAUGE["source"]] = (" ".join(a.gauge) + "\n").encode()
    manifest["files"].append(dict(GAUGE))
    files[GAUGE["source"]] = manifest["files"][-1]
    for source, data in changed.items():
        files[source].update(size=len(data), sha256=hashlib.sha256(data).hexdigest())   # KeyError: not in the release
        (payload / source).parent.mkdir(parents=True, exist_ok=True)
        (payload / source).write_bytes(data)
    for source, e in files.items():
        data = (payload / source).read_bytes()
        if len(data) != e["size"] or hashlib.sha256(data).hexdigest() != e["sha256"]:
            raise SystemExit("Checksum mismatch: " + source)
    manifest["version"] = a.version
    (payload / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    # the release's own installer writes the update, as for its own USB stick
    subprocess.run([sys.executable, a.work / NAME / "nbt_aa_installer.py", "--cli", "install", "--method", "usb", "--srm",
                    "--slot", "b", "--drive", a.out], check=True)
    for name in ("LICENSE", "LICENSE-GPL-3.0.txt", "NOTICE.md"):
        shutil.copyfile(ROOT / name, a.out / name)
    stick = a.out / "UPD12345.BIN"
    print(a.version, "over", RELEASE)
    print(stick.stat().st_size, "bytes, sha256", hashlib.sha256(stick.read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
