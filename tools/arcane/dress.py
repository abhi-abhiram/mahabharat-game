"""Tusks, eyes, cloth and jewellery. Each piece is (vertices, faces, material)."""

import numpy as np
from field import Clay, polygon, smax, spline, step, tube, unit
from form import EYE, FEET, GROUND, NECK_DOWN, NECK_LOW, NECK_WAY, TRUNK, TUSK
from form import at, below_neck, flip, limbs, round_trunk, settle, torso, trunk_frame, world

HIDE, NAIL, MOUTH, IVORY, GOLD, CLOTH, EYEBALL, TASSEL, ROPE, GEM = range(10)


# ---------------------------------------------------------------- turned pieces


def rotation(up, front=(1, 0, 0)):
    z = unit(up)
    x = np.asarray(front, float) - np.dot(front, z) * z
    x = unit(x if np.linalg.norm(x) > 1e-3 else np.cross(z, (0, 1, 0)))
    return np.array([x, np.cross(z, x), z])


def grid(rows, closed=True):
    """Skin a stack of rings, capping both ends."""
    rows = np.asarray(rows, float)
    m, n = rows.shape[:2]
    faces = [
        (j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n, (j + 1) * n + i)
        for j in range(m - 1) for i in range(n)
    ]
    if closed:
        faces += [tuple(range(n - 1, -1, -1)), tuple(range((m - 1) * n, m * n))]
    return rows.reshape(-1, 3), faces


def lathe(profile, n=12, flute=0.0, count=8):
    """Profile rows are (radius, height), bottom to top."""
    a = np.linspace(0, 2 * np.pi, n, endpoint=False)
    k = 1 + flute * np.cos(count * a)
    return grid([np.column_stack([r * k * np.cos(a), r * k * np.sin(a), np.full(n, z)]) for r, z in profile])


def ball(n=16, m=10):
    t = np.linspace(-np.pi / 2, np.pi / 2, m + 1)
    return lathe([(max(np.cos(a), 0.05), np.sin(a)) for a in t], n)


BEAD = ball()
COIN = lathe([(0.93, -0.2), (1, 0.1), (0.9, 0.3), (0.72, 0.16), (0.55, 0.2), (0.48, 0.42), (0.2, 0.56)], 30)
DROP = lathe([(0.12, -1.5), (0.42, -1.15), (0.55, -0.75), (0.42, -0.3), (0.16, 0), (0.22, 0.14), (0.1, 0.3)], 20)
BELL = lathe(
    [(0.1, -1.95), (0.24, -1.85), (0.22, -1.6), (0.5, -1.55), (1.02, -1.62), (0.94, -1.38), (0.72, -1.05), (0.62, -0.55), (0.42, -0.22), (0.16, -0.12), (0.22, 0.04), (0.12, 0.2)],
    28,
)
KNOT = lathe([(0.55, -1.02), (0.75, -0.9), (0.72, -0.7), (0.5, -0.6), (0.62, -0.42), (0.58, -0.2), (0.3, -0.05), (0.16, 0.1)], 14)
SKIRT = lathe([(0.86, -3.2), (0.98, -3.1), (0.9, -2.3), (0.72, -1.4), (0.6, -0.95)], 28, 0.1, 9)


def put(kind, p, size=1.0, up=(0, 0, 1), front=(1, 0, 0), mat=GOLD):
    v, f = kind
    return v * size @ rotation(up, front) + p, f, mat


def tassel(p, size, up=(0, 0, 1)):
    return [put(KNOT, p, size, up), put(SKIRT, p, size, up, mat=TASSEL)]


def frames(p):
    """Rotation-minimising frames along a polyline."""
    t = unit(np.gradient(p, axis=0))
    side = np.zeros_like(p)
    side[0] = rotation(t[0], (0.1, 1, 0.1))[0]
    for i in range(1, len(p)):
        side[i] = unit(side[i - 1] - np.dot(side[i - 1], t[i]) * t[i])
    return t, side, np.cross(t, side)


def hose(p, r, n=8, twist=0.0, strands=3, depth=0.0, mat=GOLD):
    """A tube through points; twist and depth lay it up like rope."""
    p = np.asarray(p, float)
    r = np.broadcast_to(r, len(p))
    _, u, v = frames(p)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    a = np.linspace(0, 2 * np.pi, n, endpoint=False)
    rows = []
    for q, ri, ui, vi, s in zip(p, r, u, v, run):
        k = ri * (1 + depth * np.cos(strands * (a - twist * s)))
        rows.append(q + (k * np.cos(a))[:, None] * ui + (k * np.sin(a))[:, None] * vi)
    return *grid(rows), mat


def even(p, gap):
    """Resample a polyline to an equal spacing close to `gap`."""
    p = np.asarray(p, float)
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    t = np.linspace(0, s[-1], max(2, round(s[-1] / gap) + 1))
    return np.column_stack([np.interp(t, s, p[:, i]) for i in range(3)])


def rope(p, r):
    return hose(even(p, r * 0.4), r, 15, 0.95 / r, 3, 0.16, ROPE)


# ---------------------------------------------------------------- body parts


def ivory():
    out = []
    for s in (1, -1):
        rows = spline(TUSK if s > 0 else flip(TUSK), 18)
        p, r = rows[:, :3], np.maximum(rows[:, 3], 0.35)
        out.append(hose(p, r, 40, mat=IVORY))
        t, u, v = frames(p)
        # a gold sleeve where the ivory leaves the lip
        q = spline(rows[34:58:2], 8)
        lip = np.interp(np.linspace(0, 1, len(q)), [0, 0.06, 0.2, 0.27, 0.34, 0.7, 0.77, 0.9, 1], [1.0, 3.0, 3.2, 1.7, 1.5, 1.4, 2.9, 2.7, 0.2])
        out.append(hose(q[:, :3], q[:, 3] + lip, 56, 0, 7, 0, GOLD))
        mid = len(q) // 2
        _, qu, qv = frames(q[:, :3])
        for a in np.linspace(0, 2 * np.pi, 13)[:-1]:
            way = np.cos(a) * qu[mid] + np.sin(a) * qv[mid]
            out.append(put(BEAD, q[mid, :3] + way * (q[mid, 3] + 1.9), 2.3))
        for f in (0.5, 0.62, 0.74):
            i = int(f * len(p))
            a = np.linspace(0, 2 * np.pi, 66)[:, None]
            for off in (-2.1, 0, 2.1):
                ring = p[i] + t[i] * off + (r[i] + 0.7) * (np.cos(a) * u[i] + np.sin(a) * v[i])
                out.append(hose(ring, 1.35 if off else 1.75, 12, mat=GOLD))
    return out


PLATES, FIRST, LONG, WRAP = 7, 47.0, 15.0, 1.62  # trunk armour: how many, where it starts, plate length, half angle
BAND = FIRST + PLATES * LONG + 5


def trunk_armour(h):
    """Overlapping gold plates down the back of the trunk, each with a keel and a pointed lip, then a cuff."""

    def wrap(d, s, x, y, z):
        """Shape only the skin of the trunk; the rest of the volume is far from any plate."""
        near = (d < 9) & (d > -4)
        out = np.full_like(d, 9)
        out[near] = plates_at(d[near], s[near], *(np.broadcast_to(a, d.shape)[near] for a in (x, y, z)))
        return out

    def plates_at(d, s, x, y, z):
        s = settle(s, x, z)
        ang, r = round_trunk(s, x, y, z)
        a = np.abs(ang) / WRAP
        run = s + 5.5 * a
        f = ((run - FIRST) / LONG) % 1
        lift = 1.5 + 2.3 * f + 2.4 * np.maximum(1 - 1.5 * a, 0)
        lift = lift + 0.9 * ridge((1 - f) * LONG - 1.6, 1.0, 0.6) + 0.9 * ridge((1 - a) * WRAP * r - 1.8, 1.2)
        lift = lift - 0.9 * ridge(np.abs(ang) * r - 9 - 5 * f, 0.7, 0.6)  # an engraved line following the keel
        out = (1 - a) * WRAP * r  # a stud and a leaf on each cheek of the plate
        lift = lift + 1.5 * step(2.7, 1.3, np.hypot(out - 6.2, (f - 0.45) * LONG))
        lift = lift + 1.0 * step(1.0, 0.6, np.abs(out - 13.5) / 5 + np.abs(f - 0.45) * LONG / 4.5)
        plates = smax(np.maximum(d - lift, -(d + 1.5)), np.maximum(np.maximum(FIRST - run, run - FIRST - PLATES * LONG), (a - 1) * WRAP * r), 0.8)

        w = s - BAND
        cell = np.abs((ang * 12 / (2 * np.pi)) % 1 - 0.5) * 2  # twelve lozenges round the cuff
        lozenge = 1.4 * step(1.0, 0.7, cell + np.abs(w) / 5.2)
        cuff = 2.6 + np.maximum(1.5 * ridge(np.abs(w) - 6.6, 1.5), lozenge)
        return np.minimum(plates, smax(np.maximum(d - cuff, -(d + 1.5)), np.abs(w) - 8, 0.8))

    c = Clay((96, -40, 356), (208, 40, 500), h)
    c.edit(tube(TRUNK, 28, wrap=wrap), 6, lambda _, b: b)
    out = [(*c.mesh(), GOLD)]
    for i in range(PLATES):
        cx, cz, r, nx, nz = trunk_frame(FIRST + (i + 0.42) * LONG)
        out.append(put(COIN, np.array([cx + nx * (r + 4.6), 0, cz + nz * (r + 4.6)]), 3.6, (nx, 0, nz)))
    return out


def flat(v, f):
    """Give every face its own corners, so it shades as a hard facet."""
    return np.vstack([v[list(q)] for q in f]), [tuple(range(s, s + len(q))) for s, q in zip(np.cumsum([0, *map(len, f)]), f)]


BUD = lathe([(0.95, -0.2), (1.1, 0.15), (0.62, 0.5), (0.98, 1.05), (0.84, 1.65), (0.4, 2.4), (0.05, 3.3)], 20)


def crown(bust):
    """A cut stone on the forehead in a lotus setting, and a crest of buds behind it."""
    way = unit([0.7, 0, 0.71])
    p = bust.cast(at(701, 196) + way * 34, -way, 60)
    m = rotation(unit(bust.normal(p, 9) + 0.6 * way), (1, 0, -0.6))
    p = p + m[2] * 4.2
    cut = np.array([(18, 0), (8.5, 11.5), (-8, 11.5), (-16, 0), (-8, -11.5), (8.5, -11.5)], float)

    def tier(k, up):
        return p + (cut * k) @ m[:2] + m[2] * up

    v, f = grid([tier(1, -2), tier(1, 1.5), tier(0.82, 4.8), tier(0.46, 7.4)])
    out = [(*flat(v, f), GEM)]
    for k, up, r in ((1.06, 1.3, 2.0), (1.27, 0.2, 1.4)):
        loop = tier(k, up)
        out.append(hose(even(np.vstack([loop, loop[:1], loop[:1] + 0.02 * (loop[1] - loop[0])]), 1.0), r, 14, mat=GOLD))
    edge = even(np.vstack([tier(1.34, 0.3), tier(1.34, 0.3)[:1]]), 7.6)[:-1]
    for q in edge:
        side = unit(q - p - m[2] * ((q - p) @ m[2]))
        out.append(put(DROP, q + side * 0.5, 5.4, unit(-side + 0.12 * m[2])))
    for u, size in zip((726, 739, 752, 765, 778), (6.2, 5.6, 5.0, 4.4, 3.8)):
        top = bust.cast(at(u, 100), (0, 0, -1), 160)
        out.append(put(BUD, top + [0, 0, 4.6], size, unit([-0.35, 0, 1.0])))
    return out


def tongue():
    rows = spline(np.array([[*at(712, 262), 8], [*at(696, 264.5), 8.5], [*at(684, 267), 7.5], [*at(676, 271), 5], [*at(672.5, 274), 1]]), 6)
    v, f, _ = hose(rows[:, :3], rows[:, 3], 14)
    return v * [1, 1.35, 1] - [0, 0, 1.5], f, MOUTH


def eyeballs():
    v, f = ball(44, 28)
    return [(v * 7.6 + EYE * [1, s, 1] - [0, 3.4 * s, 0], f, EYEBALL) for s in (1, -1)]


# ---------------------------------------------------------------- draped pieces


def drape(h=1.6):
    """The body under the cloth. Below the widest line it falls straight, like a heavy slab."""
    c = Clay((-268, -120, 40), (100, 120, 460), h)
    torso(c)
    limbs(c)
    return c.smooth(3)


FRONT, BACK = at([836, 803], [246, 405], [0, 82]), at([1003, 983], [330, 481], [0, 82])


def homography(src, dst):
    a = []
    for (x, y), (u, v) in zip(src, dst):
        a += [[x, y, 1, 0, 0, 0, -u * x, -u * y, -u], [0, 0, 0, x, y, 1, -v * x, -v * y, -v]]
    return np.linalg.svd(np.array(a))[2][-1].reshape(3, 3)


WIDTH, DROP_ = 184.0, 158.0
CLOTH_MAP = homography(
    [FRONT[0][[0, 2]], BACK[0][[0, 2]], BACK[1][[0, 2]], FRONT[1][[0, 2]]], [(0, 0), (WIDTH, 0), (WIDTH, DROP_), (0, DROP_)]
)


def cloth_uv(x, z):
    """Cloth coordinates in units: a runs front to back, b from the spine down to the hem."""
    m = CLOTH_MAP
    w = m[2, 0] * x + m[2, 1] * z + m[2, 2]
    return (m[0, 0] * x + m[0, 1] * z + m[0, 2]) / w, (m[1, 0] * x + m[1, 1] * z + m[1, 2]) / w


def ridge(d, w, soft=0.8):
    return step(w + soft, w - soft, np.abs(d))


def line(a, b, pts):
    best = np.full(np.broadcast_shapes(np.shape(a), np.shape(b)), 1e9)
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        ex, ey = x1 - x0, y1 - y0
        t = np.clip(((a - x0) * ex + (b - y0) * ey) / max(ex * ex + ey * ey, 1e-9), 0, 1)
        best = np.minimum(best, (a - x0 - ex * t) ** 2 + (b - y0 - ey * t) ** 2)
    return np.sqrt(best)


def scroll(a, b, x, y, size, turn, hand):
    """A curling vine that ends in a bud."""
    i, j = np.abs(a[:, 0] - x) < 2.2 * size, np.abs(b[0] - y) < 2.2 * size
    out, cut = np.zeros_like(a), np.ix_(i, j)
    a, b = a[cut], b[cut]
    t = np.linspace(0, 1, 26)
    ang = turn + hand * 4.6 * np.pi / 2 * t
    r = size * (1 - 0.82 * t)
    pts = np.column_stack([x + r * np.cos(ang), y + r * np.sin(ang)])
    vine = ridge(line(a, b, pts), 1.5)
    bud = step(3.4, 2.0, np.hypot(a - pts[-1, 0], b - pts[-1, 1]))
    leaf = [pts[4] + (pts[4] - [x, y]) * k for k in (0.0, 0.42)]
    out[cut] = np.maximum.reduce([vine, bud, ridge(line(a, b, leaf), 1.9)])
    return out


def brocade(n=12):
    """The cloth's relief as an image: height, and where it is gold thread."""
    a, b = np.meshgrid(np.arange(-12, WIDTH + 12, 1 / n), np.arange(-60, DROP_ + 12, 1 / n), indexing="ij")
    edge = np.minimum(np.minimum(a, WIDTH - a), DROP_ - b)
    rim = np.maximum(ridge(edge - 2.6, 2.4), 0.8 * ridge(edge - 21, 1.6))
    along = np.where(np.minimum(a, WIDTH - a) < DROP_ - b, b, a)
    beads = step(3.7, 2.6, np.hypot(edge - 9.2, (along % 8.4) - 4.2)) * 0.9
    teeth = ridge(edge - 16 - 1.6 * np.abs(((along / 5.2) % 2) - 1), 1.0) * 0.6

    ca, cb = WIDTH / 2, 82.0
    da, db = a - ca, b - cb
    kite = np.abs(da) / 66 + np.abs(db) / 54
    k = 42.0  # turns kite units into rough distance
    band = np.maximum(ridge((kite - 1) * k, 3.6), 0.0) - 0.45 * ridge((kite - 1) * k, 1.0)
    inner = 0.6 * ridge((kite - 0.8) * k, 1.0)
    r, th = np.hypot(da, db), np.arctan2(db, da)
    ring = np.maximum(ridge(r - 25, 1.8), 0.7 * ridge(r - 20.6, 0.8))
    petal = step(1.2, -0.6, r - (9.5 + 8.2 * np.abs(np.cos(4 * th)) ** 0.7)) * (0.55 + 0.45 * np.abs(np.cos(4 * th)))
    heart = 1.1 * step(6.6, 4.8, r)
    crown = np.zeros_like(a)
    for i in range(16):  # flames round the medallion
        t = i * np.pi / 8
        tip = 31.5 if i % 2 == 0 else 29.5
        crown = np.maximum(crown, 0.8 * step(2.8, 1.5, np.hypot(da - tip * np.cos(t), db - tip * np.sin(t))))
    crown *= kite < 0.76

    # straps from the kite out to the frame, then vines filling the corners
    straps = np.maximum.reduce([
        ridge(line(a, b, [(ca, cb - 54), (ca, -60)]), 2.6),
        ridge(line(a, b, [(ca - 66, cb), (22, cb)]), 2.6), ridge(line(a, b, [(ca + 66, cb), (WIDTH - 22, cb)]), 2.6),
    ])
    vines = np.zeros_like(a)
    for sa in (-1, 1):
        for sb in (-1, 1):
            vines = np.maximum(vines, scroll(a, b, ca + sa * 53, cb + sb * 38, 12.5, np.pi * (sa > 0), sa * sb))
            vines = np.maximum(vines, scroll(a, b, ca + sa * 27, cb + sb * 49 + (sb > 0) * -1, 7.5, np.pi * (sa < 0), -sa * sb))
    vines *= (edge > 23) & (kite > 1.12) & (b > 21)
    top = np.maximum(ridge(b - 18, 2.0), 0.8 * step(3.6, 2.4, np.hypot(b - 8, (a % 9) - 4.5))) * (edge > 23)

    gold = np.maximum.reduce([rim, beads, teeth, band, inner, ring, petal, heart, crown, straps, 0.85 * vines, top])
    weave = 0.05 * np.sin(a * 2.2) * np.sin(b * 2.2)
    return gold + weave, np.clip(gold * 1.6, 0, 1), (12, 60, n)


def lookup(image, spec, a, b):
    ox, oy, n = spec
    i, j = np.clip((a + ox) * n, 0, image.shape[0] - 1.01), np.clip((b + oy) * n, 0, image.shape[1] - 1.01)
    i0, j0 = i.astype(int), j.astype(int)
    f, g = i - i0, j - j0
    return (image[i0, j0] * (1 - f) + image[i0 + 1, j0] * f) * (1 - g) + (image[i0, j0 + 1] * (1 - f) + image[i0 + 1, j0 + 1] * f) * g


def shell(lo, hi, h, body, thick, under, region, relief=None, soft=1.5):
    """A layer lying on `body`, trimmed to `region`, with carved relief on its outer face."""
    c = Clay(lo, hi, h)

    def layer(p):
        d = body(p)
        lift = relief(p) if relief is not None else 0
        return smax(np.maximum(d - thick - lift, -(d + under)), region(p), soft)

    # Feel out where the layer is on a coarse grid, then work finely only there.
    skip = 4
    rough = np.stack(np.meshgrid(*(c.lo[i] + h * np.arange(0, c.n[i] + skip, skip) for i in range(3)), indexing="ij"), -1)
    near = np.zeros(rough.shape[:3], bool)
    for i, p in enumerate(rough):
        d = body(p)
        near[i] = (d < thick + 3 + 2 * skip * h) & (d > -under - 2 * skip * h) & (region(p) < 2 * skip * h)
    for i, x in enumerate(c.lo[0] + h * np.arange(c.n[0])):
        rows = near[(i + skip // 2) // skip]
        j, k = np.nonzero(np.repeat(np.repeat(rows, skip, 0), skip, 1)[skip // 2 :, skip // 2 :][: c.n[1], : c.n[2]])
        if len(j):
            c.d[i, j, k] = layer(np.column_stack([np.full(len(j), x), c.lo[1] + h * j, c.lo[2] + h * k]))
    return c.mesh()


def saddle(body, h):
    image, _, spec = brocade()
    corners = np.array([FRONT[0] + (FRONT[0] - FRONT[1]) * 0.25, BACK[0] + (BACK[0] - BACK[1]) * 0.25, BACK[1], FRONT[1]])[:, [0, 2]]
    ax = unit([np.cos(np.radians(33)), np.sin(np.radians(33))])
    up = np.array([-ax[1], ax[0]])
    mid = at(880, 372)[[0, 2]] @ up

    def fall(p):
        q = p.copy()
        low = np.minimum(p[..., 0] * up[0] + p[..., 2] * up[1] - mid, 0) * 0.6
        q[..., 0] -= low * up[0]
        q[..., 2] -= low * up[1]
        return body.sample(q)

    def region(p):
        wave = 1.2 * np.sin(p[..., 0] / 9)
        return polygon(corners, p[..., 0], p[..., 2] + wave)

    def relief(p):
        a, b = cloth_uv(p[..., 0], p[..., 2])
        return 1.9 * lookup(image, spec, a, b)

    v, f = shell((-205, -112, 110), (10, 112, 392), h, fall, 5.0, 1.5, region, relief)
    return v, f, CLOTH


# The cap's lower edge as drawn in the side view, from the trunk root back to the ear.
CAP_EDGE = [(655, 207), (668, 205), (684, 203), (696, 196), (708, 188.5), (722, 188.5), (736, 194), (750, 199), (764, 197), (776, 191), (790, 190), (812, 205), (812, 145), (735, 145), (700, 162), (672, 187), (655, 201)]


def cap(body, h):
    e = np.array(CAP_EDGE, float)
    poly = np.column_stack([800 - e[:, 0], GROUND - e[:, 1]])

    def region(p):
        # The edge was read at the temple; towards the crown it runs forward over the brow.
        return polygon(poly, p[..., 0], p[..., 2])

    def relief(p):
        x, y, z = p[..., 0], p[..., 1], p[..., 2]
        edge = line(x, z, poly[:12])
        ang = np.arctan2(y, z - 372) * 46
        run = x * 1.0 + 0.0 * z
        u, v = (run + ang) / 13.0, (run - ang) / 13.0
        net = np.minimum(np.abs(u - np.round(u)), np.abs(v - np.round(v))) * 9.2
        knot = np.hypot(u - np.round(u), v - np.round(v)) * 9.2
        inner = step(13, 14.5, edge)
        lattice = np.maximum(ridge(net, 1.1), 1.35 * step(3.1, 1.8, knot)) * inner
        along = np.where(np.abs(y) > 18, x - 0.4 * z, y)
        band = np.maximum(ridge(edge - 2.0, 1.7), ridge(edge - 12.6, 1.5))
        beads = 1.1 * step(3.3, 2.0, np.hypot(edge - 7.3, (along % 7.6) - 3.8))
        spine = 1.2 * ridge(y, 3.0) * step(12, 15, edge)
        return 1.7 * np.maximum.reduce([lattice, band, beads, spine])

    v, f = shell((0, -66, 392), (150, 66, 452), h, body.sample, 2.6, 1.5, region, relief)
    return v, f, GOLD


def collar(bust, body, h):
    """`body` has the shoulders the collar must clear; growth past the bust is capped so it ignores the arms."""

    def under(p):
        return smax(body.sample(p), bust.sample(p) - 4.5, 6)

    mid = at(778, 300)

    def around(p):
        side = p[..., 1]
        ahead = (p - mid) @ -NECK_WAY
        return np.arctan2(side, ahead) * 62

    def region(p):
        w = below_neck(p)
        ear = 26 * step(-2, -38, p[..., 0])  # tucks under the cloth at the nape
        return np.maximum(np.abs(w) - 14, -(p[..., 0] + 34 + 0 * ear))

    def relief(p):
        w, a = below_neck(p), around(p)
        rims = np.maximum.reduce([ridge(w + 12, 1.9), ridge(w - 12, 1.9), 0.8 * ridge(w + 4.2, 1.2)])
        beads = 1.2 * step(3.5, 2.1, np.hypot(w + 8, (a % 7.4) - 3.7))
        cell = (a % 15) - 7.5
        r = np.hypot(cell, w - 4)
        disc = np.maximum(ridge(r - 5.4, 1.1), 1.2 * step(3.0, 1.6, r))
        return 1.7 * np.maximum.reduce([rims, beads, disc])

    v, f = shell((-40, -88, 236), (104, 88, 372), h, under, 3.0, 1.5, region, relief)
    return v, f, GOLD


def ring_at(body, center, normal, n=72, start=60, wobble=0.0):
    """Where a plane through `center` meets the body, found by marching inward."""
    m = rotation(normal, (1, 0, 0))
    a = np.linspace(0, 2 * np.pi, n, endpoint=False)
    out = np.cos(a)[:, None] * m[0] + np.sin(a)[:, None] * m[1]
    p = body.cast(center + out * start, -out, start)
    far = np.linalg.norm(p - center, axis=1)
    usual = np.median(far)  # rays that miss the limb land on a neighbour; pull them back
    far = np.where(far > 1.38 * usual, usual, far)
    for _ in range(3):  # metal bridges small dips
        far = np.maximum(far, (np.roll(far, 1) + np.roll(far, -1)) / 2)
    return center + out * far[:, None], out


def seat(body, p, n):
    """Lift a point out of anything thicker than the bust it was placed on."""
    for _ in range(12):
        p = p + n * np.maximum(-body.sample(p), 0)[..., None]
    return p


def garland(body, points, gap, size, hang=None, every=3, side=1, lift=0.6):
    """Beads along a side-view line, with an ornament hanging from every few of them."""
    q = spline(points, 12)
    p = at(q[:, 0], q[:, 1], 60)
    p[:, 1] = side * 150
    p = even(body.cast(p, [0, -side, 0]), gap)
    n = body.normal(p, 4)
    out = []
    for i, (c, w) in enumerate(zip(p, n)):
        big = hang and i % every == every // 2
        out.append(put(BEAD, c + w * size * lift, size * (1.25 if big else 1)))
        if big:
            out += hang(c + w * (size * lift + 1.4), w)
    return out


def hang_drop(size):
    return lambda p, n: [put(DROP, p - [0, 0, 2.5], size, unit([0, 0, 1.0] - 0.25 * n))]


def hang_bell(size):
    return lambda p, n: [put(BELL, p + n * size * 0.4 - [0, 0, 1.5], size)]


def bangle(body, center, normal, start, bead=2.6, wide=4.6):
    """A heavy anklet: two ropes with a row of studs between."""
    out = []
    normal = unit(normal)
    for off, r in ((-wide, 2.0), (wide, 2.0), (0, 1.5)):
        p, _ = ring_at(body, center + normal * off, normal, 110, start)
        out.append(rope(np.vstack([p, p[:2]]), r) if off else hose(np.vstack([p, p[:2]]), 3.4, 12, mat=GOLD))
    p, way = ring_at(body, center, normal, 240, start)
    p = even(np.vstack([p, p[:1]]), 2.35 * bead)[:-1]
    for q in p:
        out.append(put(BEAD, q + unit(q - center) * 2.9, bead))
    return out


def anklets(body):
    out = []
    for name, up, start in (("near_hand", 32, 31), ("far_hand", 32, 31), ("near_foot", 42, 48), ("far_foot", 42, 48)):
        foot = FEET[name]
        hand = "hand" in name
        c = world(foot, [-1.5 if hand else 0, 0, up])
        out += bangle(body, c, foot["axes"][2] + (0.18 * foot["axes"][0] if hand else 0), start)
    return out


def head_tassels(body):
    out = []
    for s in (1, -1):
        p = body.cast(at(751, 197, 50) * [1, 0, 1] + [0, 150 * s, 0], [0, -s, 0]) + [0, 4.5 * s, 0]
        cord = np.array([p + [0, 0, 3], p + [0, 1.5 * s, -6], p + [0, 2 * s, -13]])
        out += [put(COIN, p, 6, (0, s, 0)), rope(spline(cord, 5), 1.6)]
        out += tassel(p + [0, 2.5 * s, -14], 8.2)
    return out


def saddle_trim(cloth_v):
    """Fringe along the hem and a big tassel at each lower corner, hung from the cloth itself."""
    out = []
    for s in (1, -1):
        v = cloth_v[cloth_v[:, 1] * s > 30]
        a, b = cloth_uv(v[:, 0], v[:, 2])
        low = v[(b > DROP_ - 5) & (a > 0) & (a < WIDTH)]
        la, _ = cloth_uv(low[:, 0], low[:, 2])
        hem = []
        for t in np.arange(3, WIDTH - 1, 5.6):
            near = low[np.abs(la - t) < 2.2]
            if len(near):
                hem.append(near.mean(0))
        hem = np.array(hem)
        for q in hem:
            out.append(put(DROP, q + [0, 0, -1.5], 5.2, mat=TASSEL))
        out.append(rope(spline(hem[::3], 6) + [0, 0.6 * s, 0], 2.0))
        for q in (hem[0], hem[-1]):
            out += tassel(q + [0, 1.5 * s, -2], 9.6)
    return out


def crupper(body):
    """The strap round the rump with leaf drops, seen behind the cloth in both references."""
    out = []
    for s in (1, -1):
        t = np.radians(np.linspace(8, 84, 40))
        way = np.column_stack([-np.sin(t), s * np.cos(t), np.zeros_like(t)])
        mid = at(972, 0) * [1, 0, 0] + np.column_stack([0 * t, 0 * t, GROUND - np.interp(t, t[[0, -1]], [388, 414])])
        for drop, r in ((0, 2.4), (6.5, 1.5)):
            p = body.cast(mid + way * 130 - [0, 0, drop], -way, 130)
            out.append(rope(p + way * 1.0, r))
        p = even(p, 8.4)
        for q, n in zip(p[1:], body.normal(p, 4)[1:]):
            out += [put(COIN, q + n * 1.8, 3.4, n), put(DROP, q + n * 2.4 - [0, 0, 3.5], 8.0, unit([0, 0, 1.0] - 0.2 * n), mat=GOLD)]
    return out


def neckwear(bust, body):
    out = []
    mid = at(778, 300) + NECK_DOWN * 14

    def place(t):
        way = np.cos(t) * -NECK_WAY + np.sin(t) * np.array([0, 1.0, 0])
        p = bust.cast(mid + way * 130, -way, 130) + NECK_DOWN * 2
        q = seat(body, p, way)
        return q, unit(bust.normal(p, 4) + 0.5 * way), np.linalg.norm(q - p) < 2.5  # further means an arm is there

    row = np.linspace(-1.45, 1.45, 21)  # pendants along the collar's lower edge
    for i, t in enumerate(row):
        p, n, clear = place(t)
        down = unit([0, 0, 1.0] - 0.3 * n)
        if abs(i - 10) < 3 or p[0] < 0 or not clear:
            continue
        if i % 2:
            low = seat(body, p - [0, 0, 6.5], n)
            if np.linalg.norm(low - p) < 12:
                out += [put(COIN, p + n * 2.2, 7.4, n), put(DROP, low + n * 3.4, 7.6, down)]
        else:
            out += [put(BEAD, p + n * 1.8, 3.2), put(DROP, p + n * 2.4 - [0, 0, 2.6], 4.6, down)]
    p, n, _ = place(0)
    out += [put(COIN, p + n * 3.5 + NECK_DOWN * 4, 13, n), put(BELL, p + n * 8 + [0, 0, -15], 10.5)]
    for s in (1, -1):
        out += garland(body, [(764, 318), (782, 331), (803, 338), (826, 338)], 5.4, 2.8, hang_drop(8), 3, s)
        q = spline([(764, 311), (782, 323), (803, 330), (826, 330)], 12)
        line_ = at(q[:, 0], q[:, 1], 60)
        line_[:, 1] = 150 * s
        out.append(rope(body.cast(line_, [0, -s, 0]) + [0, 1.2 * s, 0], 2.0))
    return out


def girth(body):
    """A strap under the chest with one bell, from the cloth's front corners."""
    pts = []
    c = at(800, 385)
    for t in np.linspace(-0.62 * np.pi, 0.62 * np.pi, 60):
        way = np.array([0.42 * np.cos(t), np.sin(t), -0.91 * np.cos(t)])
        pts.append(body.cast(c + unit(way) * 130, -unit(way), 130) + unit(way) * 1.2)
    p = np.array(pts)
    q = p[len(p) // 2]
    return [rope(p, 2.6), put(COIN, q - [0, 0, 1.5], 6, (0.42, 0, -0.91)), *tassel(q - [0, 0, 5], 8.5)]


def brush():
    """The hair at the end of the tail: a few thick locks, not strands."""
    root = at(1039, 541, 3)
    rng = np.random.default_rng(3)
    out = []
    for i in range(9):
        a = i * 2.4
        w = 2.6 * np.sqrt(i / 9)
        off = np.array([w * np.cos(a), w * np.sin(a), 0])
        tip = root + [-19 + rng.uniform(-4, 4), off[1] * 2.2, -44 + rng.uniform(-8, 6)]
        mid = root + off * 2.6 + [-5, 0, -19]
        p = spline([root + off * 0.7 + [0, 0, 4], root + off * 1.8 + [-1, 0, -6], mid, tip], 6)
        r = np.interp(np.linspace(0, 1, len(p)), [0, 0.35, 0.7, 1], [2.2, 3.5, 2.6, 0.3])
        out.append(hose(p, r, 14, 0.05, 2, 0.22, HIDE))
    ring = [root + 4.6 * np.array([np.cos(t), np.sin(t), -0.25 * np.cos(t)]) + [0, 0, 3] for t in np.linspace(0, 2 * np.pi, 20)]
    return [*out, rope(np.array(ring), 1.5)]
