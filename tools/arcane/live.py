"""Builds the model behind the game's tuning panel: the full-density sculpt, painted per vertex, with no unwrap or bake.

blender -b -P live.py -- <parts dir> <new brush> <first brush> <baked maps of an earlier build> <out.glb>

Besides the paint, every vertex carries what the panel needs to change the elephant live:
  _SOFT  xyz: normal of a smoothed copy of the sculpt, w: how far the carving stands off it
  _FORM  x: relief (crest +, crease -), y: occlusion, z: gold line work, w: green cloth
  _OLD   the first, more weathered paint
"""
import json
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
import build  # noqa: E402
import dress  # noqa: E402
import finish  # noqa: E402
import form  # noqa: E402

SURFACE = {dress.HIDE: "skin", dress.NAIL: "skin", dress.MOUTH: "skin", dress.IVORY: "tusk", dress.GOLD: "gold",
           dress.CLOTH: "cloth", dress.EYEBALL: "eye", dress.TASSEL: "cloth", dress.ROPE: "gold", dress.GEM: "gem"}
ROUGH = [0.78, 0.55, 0.5, 0.42, 0.36, 0.7, 0.12, 0.8, 0.8, 0.08]
METAL = [0, 0, 0, 0, 0.6, 0.1, 0, 0, 0, 0]
REACH = 3.2  # how wide a crease the smoothed copy irons out


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def spread(x, f, rounds, keep):
    """Averages a value with its neighbours, over and over."""
    a, b = f[:, [0, 1, 2]].ravel(), f[:, [1, 2, 0]].ravel()
    deg = np.maximum(np.bincount(a, minlength=len(x)), 1)
    for _ in range(rounds):
        x = keep * x + (1 - keep) * np.stack([np.bincount(a, c, len(x)) for c in x[b].T], -1) / deg[:, None]
    return x


def shade(folder):
    """Occlusion by place, looked up from maps that were already baked."""
    def key(p, n):
        q = np.floor((p + 400) / 2.5).astype(np.int64)
        return ((q[:, 0] * 512 + q[:, 1]) * 512 + q[:, 2]) * 8 + (n > 0) @ [4, 2, 1]

    keys, values = [], []
    for group in ("hide", "dress"):
        read = lambda name, w: np.fromfile(Path(folder) / group / f"{name}.raw", np.float32).reshape(-1, w)[::3]  # noqa: B023, E731
        used = read("info", 3)[:, 0] >= 0
        keys.append(key(read("pos", 3)[used], read("nrm", 3)[used]))
        values.append(read("ao", 1)[used, 0])
    cells, at = np.unique(np.concatenate(keys), return_inverse=True)
    mean = np.bincount(at, np.concatenate(values)) / np.bincount(at)

    def look(p, n):
        total, count = np.zeros(len(p)), np.zeros(len(p))
        for d in np.stack(np.meshgrid(*[(-1.25, 1.25)] * 3), -1).reshape(-1, 3):
            k = key(p + d, n)
            i = np.clip(np.searchsorted(cells, k), 0, len(cells) - 1)
            hit = cells[i] == k
            total += np.where(hit, mean[i], 0)
            count += hit
        return np.where(count > 0, total / np.maximum(count, 1), 0.85)

    return look


def soften(name, v, f, n):
    if name.startswith("metal"):  # beads and rings are all detail; there is no smoother version of them
        return np.column_stack([n, np.zeros(len(v))])
    edge = np.linalg.norm(v[f[:, 0]] - v[f[:, 1]], axis=1).mean()
    p = spread(v, f, min(160, round(2 * (REACH / edge) ** 2)), 0.4)
    soft = finish.normals(p, f)
    # Mostly inwards, or deeper carving would push the hide out through the armour lying on it.
    return np.column_stack([soft, np.clip(((v - p) * soft).sum(1), -4, 1.2)])


def piece(path, occlusion):
    d = dict(np.load(path))
    mat = int(d["mat"])
    if mat == dress.EYEBALL:  # finer, so the iris stays round
        ball, dress.ball = dress.ball, lambda n=8, m=6: ball(200, 130)
        (rest, f), = build.merge(dress.eyeballs()).values()
        dress.ball = ball
        d = {"v": form.pose(rest), "rest": rest, "f": f}
    v = d["v"].astype(float)
    f = finish.outward(v, d["f"])
    n = finish.normals(v, f)
    kind, accent, relief = finish.info(path.stem, mat, v, f, d["rest"].astype(float))[:, :3].T
    relief = relief * 2 - 1
    ao = spread(occlusion(v, n)[:, None], f, 40, 0.4)[:, 0]
    green = (accent > 1.5) & (mat == dress.CLOTH)
    line = {dress.HIDE: step(0.4, 0.6, kind / 0.45), dress.CLOTH: step(0.3, 0.5, accent - 2 * green)}.get(mat, np.zeros(len(v)))
    return {"mat": mat, "f": f, "pos": v, "nrm": n, "way": finish.grain(v, f, n)[:, :3] - 2,
            "info": np.column_stack([kind, accent, relief]), "ao": ao,
            "soft": soften(path.stem, v, f, n), "form": np.column_stack([relief, ao, line, green])}


def paint(pieces, brush, work):
    """The brush paints square maps, so the vertices are laid out as one."""
    work.mkdir(parents=True, exist_ok=True)
    total = sum(len(p["pos"]) for p in pieces)
    side = int(np.ceil(np.sqrt(total)))
    for name, width in (("pos", 3), ("nrm", 3), ("way", 3), ("info", 3), ("ao", 1)):
        out = np.full((side * side, width), -1 if name == "info" else 0, np.float32)
        out[:total] = np.concatenate([p[name] for p in pieces]).reshape(-1, width)
        out.tofile(work / f"{name}.raw")
    subprocess.run([brush, str(work), str(side)], check=True)
    c = np.fromfile(work / "base.rgb", np.uint8).reshape(-1, 3)[:total] / 255
    for f in work.glob("*.r*"):
        f.unlink()
    linear = np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
    return np.split(linear, np.cumsum([len(p["pos"]) for p in pieces])[:-1])


def write(path, pieces, new, old):
    chunks, views, accessors, prims = [], [], [], []

    def put(a, kind, comp, target, **extra):
        views.append({"buffer": 0, "byteOffset": sum(map(len, chunks)), "byteLength": a.nbytes, "target": target})
        chunks.append(a.tobytes())
        accessors.append({"bufferView": len(views) - 1, "componentType": comp, "count": a.size if kind == "SCALAR" else len(a),
                          "type": kind} | extra)
        return len(accessors) - 1

    def floats(a, **extra):
        return put(a.astype(np.float32), f"VEC{a.shape[1]}", 5126, 34962, **extra)

    def bytes4(a):  # 16-bit fractions, -1 to 1 or 0 to 1
        a = np.column_stack([a, np.ones(len(a))]) if a.shape[1] == 3 else a
        return put(np.round(np.clip(a, 0, 1) * 65535).astype(np.uint16), "VEC4", 5123, 34962, normalized=True)

    up = lambda a: np.column_stack([a[:, 0], a[:, 2], -a[:, 1]])  # noqa: E731
    for p, a, b in zip(pieces, new, old):
        pos = up(p["pos"]).astype(np.float32)
        prims.append({"material": p["mat"], "indices": put(p["f"].astype(np.uint32).ravel(), "SCALAR", 5125, 34963), "attributes": {
            "POSITION": floats(pos, min=pos.min(0).tolist(), max=pos.max(0).tolist()), "NORMAL": floats(up(p["nrm"])),
            "COLOR_0": bytes4(a), "_OLD": bytes4(b),
            "_SOFT": floats(np.column_stack([up(p["soft"][:, :3]), p["soft"][:, 3]])), "_FORM": floats(p["form"])}})
    materials = [{"name": SURFACE[i], "pbrMetallicRoughness": {"roughnessFactor": r, "metallicFactor": m}}
                 for i, (r, m) in enumerate(zip(ROUGH, METAL))]
    doc = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}], "meshes": [{"primitives": prims}],
           "materials": materials, "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": sum(map(len, chunks))}]}
    text = json.dumps(doc).encode()
    text += b" " * (-len(text) % 4)
    size = sum(map(len, chunks))
    with open(path, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + size) + struct.pack("<I4s", len(text), b"JSON") + text)
        f.write(struct.pack("<I4s", size, b"BIN\0"))
        f.writelines(chunks)


if __name__ == "__main__":
    parts, brush, first, maps, out = sys.argv[sys.argv.index("--") + 1:]
    occlusion = shade(maps)
    pieces = [piece(p, occlusion) for p in sorted(Path(parts).glob("*.npz"))]
    work = Path(out).with_suffix("")
    write(out, pieces, paint(pieces, brush, work), paint(pieces, first, work))
    work.rmdir()
    print("vertices", sum(len(p["pos"]) for p in pieces))
