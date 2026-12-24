#!/usr/bin/env python3
"""Builds the elephant and downloads CC0 Poly Haven assets into assets/. Safe to re-run."""

import json
import subprocess
import sys
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent / "assets"
API = "https://api.polyhaven.com/files/"
AGENT = {"User-Agent": "mahabharat-game-asset-fetch"}
RES = "2k"

HDRIS: list[str] = []
TEXTURES: list[str] = []


def fetch(url: str) -> bytes:
    with urllib.request.urlopen(urllib.request.Request(url, headers=AGENT)) as r:
        return r.read()


def save(url: str, dest: Path) -> None:
    if dest.exists():
        return
    dest.parent.mkdir(parents=True, exist_ok=True)
    print(f"  {dest.relative_to(ROOT)}")
    tmp = dest.with_suffix(dest.suffix + ".part")
    tmp.write_bytes(fetch(url))
    tmp.rename(dest)


def files(asset: str) -> dict:
    return json.loads(fetch(API + asset))


def main() -> int:
    if not (ROOT / "models/arcane_elephant/arcane_elephant.glb").exists():
        subprocess.run([Path(__file__).parent / "arcane/make.sh"], check=True)

    for a in HDRIS:
        save(files(a)["hdri"][RES]["hdr"]["url"], ROOT / "hdri" / f"{a}_{RES}.hdr")

    for a in TEXTURES:
        f = files(a)
        for key, name in [("Diffuse", "diff"), ("nor_gl", "nor_gl"), ("arm", "arm")]:
            save(f[key][RES]["jpg"]["url"], ROOT / "textures" / a / f"{name}.jpg")

    print("assets ready")
    return 0


if __name__ == "__main__":
    sys.exit(main())
