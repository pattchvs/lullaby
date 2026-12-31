#!/usr/bin/env python3
"""Put Rhubarb Lip Sync in plugins/lipsync-audio/bin/<os>/ so the packages carry it.

Run before configuring the build: the plugins folder is copied when CMake configures.
Only the phonetic recognizer's files are kept (the plugin's default, and the one that
works for any language): about 64 MB instead of 90.

    python3 packaging/fetch-rhubarb.py linux|windows|macos [--cache DIR]
"""

import argparse
import hashlib
import shutil
import stat
import sys
import urllib.request
import zipfile
from pathlib import Path

VERSION = "1.14.0"
URL = "https://github.com/DanielSWolf/rhubarb-lip-sync/releases/download/v{v}/Rhubarb-Lip-Sync-{v}-{os}.zip"
RELEASES = {
    # os folder: (name in the release, sha256 of the zip, executable)
    "linux": ("Linux", "a9a9074862cff47b2d59b8bf399a678a3b0b74f9452ad6ad94cb292913dd8667", "rhubarb"),
    "windows": ("Windows", "62fa416a8d5e382a3828ee4bef358ce520d0b4cabdeaea75a7ac266d098d1fe3", "rhubarb.exe"),
    # x86_64 only: Apple Silicon runs it through Rosetta 2
    "macos": ("macOS", "f991deacac6c973a14a4431a16a58b842f436531e120cfaea142c87c0d3ab4c5", "rhubarb"),
}
KEEP = ("LICENSE.md", "res/sphinx/acoustic-model/", "res/sphinx/en-us-phone.lm.bin", "res/sphinx/cmudict-en-us.dict")
ROOT = Path(__file__).resolve().parent.parent


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def fetch(os_name, cache):
    release, expected, exe = RELEASES[os_name]
    cache.mkdir(parents=True, exist_ok=True)
    archive = cache / f"Rhubarb-Lip-Sync-{VERSION}-{release}.zip"
    if not archive.exists() or sha256(archive) != expected:
        print(f"Downloading Rhubarb {VERSION} for {release}...")
        with urllib.request.urlopen(URL.format(v=VERSION, os=release)) as response, open(archive, "wb") as out:
            shutil.copyfileobj(response, out)
    if sha256(archive) != expected:
        sys.exit(f"Rhubarb archive does not match its checksum: {archive}")

    dest = ROOT / "plugins" / "lipsync-audio" / "bin" / os_name
    if dest.exists():
        shutil.rmtree(dest)
    prefix = f"Rhubarb-Lip-Sync-{VERSION}-{release}/"
    with zipfile.ZipFile(archive) as zf:
        for info in zf.infolist():
            if info.is_dir() or not info.filename.startswith(prefix):
                continue
            rel = info.filename[len(prefix):]
            if rel != exe and not any(rel == k or (k.endswith("/") and rel.startswith(k)) for k in KEEP):
                continue
            target = dest / rel
            target.parent.mkdir(parents=True, exist_ok=True)
            with zf.open(info) as src, open(target, "wb") as out:
                shutil.copyfileobj(src, out)
    binary = dest / exe
    binary.chmod(binary.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
    size = sum(p.stat().st_size for p in dest.rglob("*") if p.is_file())
    print(f"Rhubarb {VERSION} in {dest} ({size // (1 << 20)} MB)")
    return dest


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("os", choices=sorted(RELEASES))
    parser.add_argument("--cache", type=Path, default=Path.home() / ".cache" / "lullaby-rhubarb")
    args = parser.parse_args(argv)
    fetch(args.os, args.cache)


if __name__ == "__main__":
    main()
