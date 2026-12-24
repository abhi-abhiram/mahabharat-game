"""Sculpt every piece of the elephant and save it as arrays. Runs on plain Python and OpenVDB."""

import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

import dress
import form


def triangles(faces):
    if isinstance(faces, np.ndarray):
        return faces
    return np.array([(f[0], f[i], f[i + 1]) for f in faces for i in range(1, len(f) - 1)], np.int32)


def merge(parts):
    """Join pieces that share a material into one (vertices, triangles) pair each."""
    out = {}
    for v, f, mat in parts:
        out.setdefault(mat, []).append((v, triangles(f)))
    joined = {}
    for mat, some in out.items():
        base = np.cumsum([0, *(len(v) for v, _ in some)])
        joined[mat] = np.vstack([v for v, _ in some]).astype(np.float32), np.vstack([f + b for (_, f), b in zip(some, base)])
    return joined


def piece(name, h, folder):
    """`h` scales the voxel size of every piece; fine metalwork gets the finest clay."""
    if name in ("cap", "collar", "metal", "trunk"):
        bust = form.bust(max(h, 1.0)).smooth(5)
    if name in ("metal", "collar"):
        body = form.build(1.4)
    if name == "head":
        parts = [(*form.head(0.5 * h).mesh(), dress.HIDE)]
    elif name == "body":
        parts = [(*form.body(0.65 * h).mesh(), dress.HIDE)]
    elif name == "saddle":
        cloth = dress.saddle(dress.drape(), 0.42 * h)
        parts = [cloth, *dress.saddle_trim(cloth[0])]
    elif name == "cap":
        parts = [dress.cap(bust, 0.3 * h)]
    elif name == "collar":
        parts = [dress.collar(bust, body, 0.3 * h)]
    elif name == "trunk":
        parts = [*dress.trunk_armour(0.36 * h), *dress.crown(bust)]
    else:
        parts = [
            *dress.ivory(), *dress.eyeballs(), dress.tongue(), *dress.anklets(body), *dress.head_tassels(body),
            *dress.crupper(body), *dress.neckwear(bust, body), *dress.girth(body), *dress.brush(),
        ]
    done = merge(parts)
    for old in folder.glob(f"{name}-*.npz"):
        old.unlink()
    for mat, (v, f) in done.items():
        np.savez(folder / f"{name}-{mat}.npz", v=form.pose(v).astype(np.float32), rest=v, f=f, mat=mat)
    return name, {m: len(f) for m, (_, f) in done.items()}


PIECES = "body", "head", "saddle", "cap", "collar", "metal", "trunk"

if __name__ == "__main__":
    folder, h = Path(sys.argv[1]), float(sys.argv[2])
    names = sys.argv[3:] or PIECES
    folder.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(4) as pool:
        for job in [pool.submit(piece, n, h, folder) for n in names]:
            print(*job.result())
