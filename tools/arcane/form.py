"""The rearing elephant's anatomy.

Everything is placed with `at(u, v, y)`: u and v are pixels in the side reference
(Gemini_..._afcz...png) and y is the distance from the midline, positive towards
its viewer. One unit is one reference pixel; the statue is about 505 tall.
"""

import numpy as np
from field import Clay, ellipsoid, pitch, polygon, smax, smin, spline, step, tube, unit

TURN = np.radians(10)  # how far the side reference is turned from true profile
GROUND = 604


def at(u, v, y=0.0):
    u, v, y = np.broadcast_arrays(np.asarray(u, float), v, y)
    x = (800 - u + y * np.sin(TURN)) / np.cos(TURN)
    return np.stack([x, y, GROUND - v], -1)


def path(rows):
    """Rows of (u, v, y, r) to rows of (x, y, z, r)."""
    a = np.asarray(rows, float)
    return np.column_stack([at(a[:, 0], a[:, 1], a[:, 2]), a[:, 3]])


def flip(p):
    return np.asarray(p, float) * ([1, -1, 1, 1] if np.shape(p)[-1] == 4 else [1, -1, 1])


# ---------------------------------------------------------------- landmarks

TRUNK = path([
    (706, 214, 0, 31), (690, 219, 0, 28), (670, 224, 0, 24.5), (647, 226, 0, 22.5), (630, 215, 0, 20.5),
    (621, 194, 0, 18.5), (626, 173, 0, 17.2), (641, 160, 0, 15.2), (662, 152, 0, 13.6), (681, 143, 0, 12),
    (689.5, 129, 0, 10.4), (686, 115, 0, 9.4), (677, 109, 0, 9.2), (667, 107.5, 0, 10.4),
])

TUSK = path([
    (688, 240, 27, 6), (676, 244, 32.5, 10), (664, 246, 36, 11.8), (636, 248, 42, 12), (605, 243, 47, 11.2), (577, 228, 49.5, 9.6),
    (555, 207, 48, 7), (541.5, 188, 45, 3.9), (535.5, 172, 42, 0.6),
])

EAR = [
    (764, 214), (768, 197), (780, 190), (800, 192), (818, 200), (830, 216), (839, 235), (845, 246), (838, 251),
    (829, 253), (823, 259), (816, 266), (803, 269), (793, 275), (782, 281), (769, 291), (759, 297), (752, 291),
    (751, 276), (753, 258), (757, 240), (761, 226),
]

NEAR_ARM = path([(772, 372, 50, 40), (745, 387, 50, 34), (714, 386, 49, 26.5), (684, 384, 48, 22.5), (661, 386, 48, 21)])
NEAR_HAND = path([(661, 384, 48, 20.5), (654, 396, 48, 20.5), (649, 408, 48, 21), (646, 417, 48, 20)])
FAR_ARM = path([(772, 366, -50, 40), (738, 376, -50, 33), (698, 373, -49, 25.5), (662, 370, -48, 21.5), (638, 371, -48, 20)])
FAR_HAND = path([(638, 369, -48, 19.5), (628, 380, -48, 19.5), (620, 388, -48, 20), (616, 393, -48, 19)])

NEAR_LEG = path([(968, 440, 40, 53), (956, 478, 43, 47), (945, 508, 44, 38), (953, 535, 44, 30.5), (960, 556, 44, 28), (961, 574, 44, 28)])
FAR_LEG = path([(918, 440, -38, 50), (893, 478, -43, 43), (878, 508, -44, 34.5), (879, 535, -44, 29.5), (878, 556, -44, 28), (876, 574, -44, 28)])


def sole(center, slope, r):
    """A foot frame: origin at the middle of the sole, forward along the toes."""
    return {"at": np.asarray(center, float), "axes": pitch(slope), "r": r}


FEET = {
    "near_hand": sole(at(642, 441, 48), 17, 29.5),
    "far_hand": sole(at(609, 412, -48), 17, 28.5),
    "near_foot": sole(at(961, GROUND, 44), 0, 35),
    "far_foot": sole(at(874, GROUND, -44), 0, 35),
}


def local(foot, x, y, z):
    c, m = foot["at"], foot["axes"]
    return [m[i, 0] * (x - c[0]) + m[i, 1] * (y - c[1]) + m[i, 2] * (z - c[2]) for i in range(3)]


def world(foot, p):
    return foot["at"] + np.asarray(p, float) @ foot["axes"]


def pad(foot, height):
    """A blunt foot: wide at a bevelled sole, narrowing into the ankle."""
    r = foot["r"]

    def dist(x, y, z):
        a, b, c = local(foot, x, y, z)
        t = np.clip(c / height, 0, 1.3)
        w = r * (1 - 0.13 * t - 0.12 * t * t)
        a = a - 2.5 * (1 - t)
        side = np.sqrt((a / 1.04) ** 2 + b**2) - w
        bevel = np.sqrt((a / 1.04) ** 2 + b**2) + 0.75 * np.maximum(6 - c, 0) - w
        return smax(smax(np.maximum(side, bevel), -c, 2.5), c - height, 8)

    reach = r + height
    return dist, foot["at"] - reach, foot["at"] + reach


def toe_spots(foot, count):
    """Angle, scale and frame of each toe, biggest in the middle."""
    spread = np.radians(58 if count == 5 else 48)
    for s in np.linspace(1, -1, count):
        a = s * spread
        m = np.array([[np.cos(a), np.sin(a), 0], [-np.sin(a), np.cos(a), 0], [0, 0, 1]])
        yield np.array([np.cos(a) * 1.04, np.sin(a), 0]), 1 - 0.22 * s * s, m @ foot["axes"]


def toes_of(foot, count):
    for out, big, m in toe_spots(foot, count):
        yield ellipsoid(world(foot, out * (foot["r"] - 7.5) + [2, 0, 9 * big]), (10 * big, 10.5 * big, 13 * big), m)


def nails(foot, count):
    """Broad plates set low on the front of each toe."""
    for out, big, m in toe_spots(foot, count):
        yield ellipsoid(world(foot, out * (foot["r"] - 0.6) + [2, 0, 4.5 * big]), (3.4 * big, 8.2 * big, 9.0 * big), m)


# ---------------------------------------------------------------- exaggeration


def pose(p):
    """Push the finished model past nature: a bigger head, tight ankles, broad feet.

    Applied to every piece alike, so the jewellery stays seated.
    """
    p = np.array(p, float)
    for leg, name in ((NEAR_LEG, "near_foot"), (FAR_LEG, "far_foot")):
        axis = np.array([leg[4][0], leg[4][1], 0])
        q = (p - axis) * [1, 1, 0]
        near = step(64, 46, np.linalg.norm(q, axis=1))
        grow = 0.05 * step(26, 8, p[:, 2]) - 0.13 * np.exp(-(((p[:, 2] - 52) / 19) ** 2))
        p += q * (near * grow)[:, None]
    for name in ("near_hand", "far_hand"):
        foot = FEET[name]
        q = np.column_stack(local(foot, *p.T))
        near = step(50, 36, np.linalg.norm(q[:, :2], axis=1)) * np.exp(-(((q[:, 2] - 33) / 12) ** 2))
        p -= 0.1 * (q * [1, 1, 0] * near[:, None]) @ foot["axes"]
    nape = at(785, 284)
    w = step(8, 80, (p - nape) @ np.array([0.55, 0, 0.835]))
    return p + 0.14 * w[:, None] * (p - nape)


# ---------------------------------------------------------------- masses


def torso(c):
    lean = pitch(32)
    c.add(ellipsoid(at(858, 368), (118, 82, 101), lean), 20)
    c.add(ellipsoid(at(935, 408), (88, 80, 95), pitch(40)), 30)
    c.add(ellipsoid(at(798, 345), (76, 74, 90), lean), 24)
    c.add(ellipsoid(at(888, 432), (64, 64, 54), pitch(25)), 26)
    c.add(ellipsoid(at(850, 295), (54, 38, 38), pitch(24)), 30)  # withers
    c.add(ellipsoid(at(752, 372), (36, 40, 54), pitch(-12)), 28)  # keel of the chest
    c.add(tube(path([(774, 246, 0, 46), (778, 285, 0, 56), (787, 325, 0, 70)]), wide=0.9), 24)


def shoulders(c):
    for s in (1, -1):
        c.add(ellipsoid(at(782, 352, 0) + [0, 50 * s, 0], (42, 31, 62), pitch(-18)), 26)


def limbs(c):
    shoulders(c)
    for arm, hand, name in ((NEAR_ARM, NEAR_HAND, "near_hand"), (FAR_ARM, FAR_HAND, "far_hand")):
        c.add(tube(arm), 20)
        knee = arm[-1][:3] + [3, 0, 4]
        c.add(ellipsoid(knee, (19, 20, 18), pitch(30)), 10)
        c.add(tube(hand), 7)
        c.add(pad(FEET[name], 27), 6)
    for leg, name in ((NEAR_LEG, "near_foot"), (FAR_LEG, "far_foot")):
        c.add(tube(leg, wide=0.92), 24)
        knee = leg[2][:3] + [20, 0, 2]
        c.add(ellipsoid(knee, (19, 25, 26), pitch(-14)), 14)
        c.add(pad(FEET[name], 32), 9)


def tusk_mouth(s):
    end = at(667, 246, 35) * [1, s, 1]
    way = unit((TUSK[3][:3] - TUSK[2][:3]) * [1, s, 1])
    return end, way


def rings(s, x, y, z):
    """Bold, uneven folds around the trunk, tighter towards the tip."""
    s = settle(s, x, z)
    s = s + 1.1 * np.sin(y / 9 + s / 17) - 0.008 * y * y
    turn = s / 7.4 + 0.0085 * (s / 7.4) ** 2 + 0.22 * np.sin(s / 11) + 0.12 * np.sin(s / 4.1)
    deep = 1.75 * step(26, 60, s) * (1 - 0.45 * step(150, 290, s))
    groove = 1 - np.sqrt(np.sin(np.pi * turn) ** 2 + 0.012)  # rounded at the bottom, so it carves cleanly
    return deep * (np.clip(groove, 0, 1) ** 2.2 - 0.25)


def skull(c):
    c.add(ellipsoid(at(752, 219), (47, 51, 47)), 14)
    for s in (1, -1):
        c.add(ellipsoid(at(749, 191) + [0, 21 * s, 0], (37, 24, 24), pitch(-6)), 9)  # twin domes
        c.add(ellipsoid(at(726, 216) + [0, 35 * s, 0], (28, 15, 20), pitch(-10)), 12)  # temple
        c.add(ellipsoid(at(735, 247) + [0, 27 * s, 0], (36, 24, 37), pitch(-14)), 14)  # jowl
        c.add(ellipsoid(at(711, 199) + [0, 40 * s, 0], (17, 8, 6), pitch(-12)), 8)  # brow
        sheath = path([(712, 228, 24, 18), (694, 236, 29, 16.5), (678, 243, 32.5, 15), (667, 246, 35, 13.6)])
        c.add(tube(sheath if s > 0 else flip(sheath)), 9)
        end, way = tusk_mouth(s)
        c.cut(ellipsoid(end + way * 13, (12, 15, 15), pitch(np.degrees(np.arctan2(way[2], way[0])))), 2.5)
    c.add(ellipsoid(at(712, 200), (35, 38, 25), pitch(-14)), 14)  # forehead
    c.add(tube(TRUNK, 14, bump=rings), 10)
    jaw = path([(740, 262, 0, 27), (716, 267, 0, 20), (697, 270, 0, 14), (682, 274, 0, 9.5), (672, 282, 0, 5.6), (667.5, 291, 0, 2)])
    c.add(tube(jaw, wide=1.55), 10)


GAP_LINE, GAP_WIDE = path([(656, 262, 0, 7), (672, 262, 0, 6), (690, 259, 0, 4), (703, 254, 0, 1.6)]), 3.4
GAP = tube(GAP_LINE, wide=GAP_WIDE)


def nostril():
    tip, way = TRUNK[-1][:3], unit(TRUNK[-1][:3] - TRUNK[-2][:3])
    return ellipsoid(tip + way * 11, (17, 7.8, 7.4), pitch(np.degrees(np.arctan2(way[2], way[0]))))


def mouth(c):
    c.cut(GAP, 4)
    tip, way = TRUNK[-1][:3], unit(TRUNK[-1][:3] - TRUNK[-2][:3])
    c.add(ellipsoid(tip + way * 9 + [0, 0, 7.5], (9, 5.5, 3.6), pitch(8)), 5)
    c.cut(nostril(), 2.5)


def ear_sheet(x, z):
    """Sideways distance of the ear's middle surface from the midline."""
    u, v = 800 - x.astype(float), GROUND - z.astype(float)  # float32 powers can come out NaN here
    back = np.clip((u - 764) / 80, -0.2, 1.1)
    down = np.clip((v - 192) / 105, 0, 1)
    y = 53 + 38 * np.maximum(back, 0) ** 0.8 + 13 * down
    y = y - 9 * np.exp(-(((u - 796) / 21) ** 2) - ((v - 232) / 27) ** 2)  # the dish
    y = y + 3.6 * np.sin(u / 7.2 + v / 21) * step(236, 285, v)  # soft pleats at the hem
    return y + 7 * np.exp(-(((v - 196 - 0.55 * np.maximum(u - 800, 0)) / 7) ** 2))  # folded top rim


def ears(c, k=3):
    # The outline was read off the turned reference, so undo the turn at the ear's own depth.
    outline = spline([*EAR, EAR[0]], 5)
    outline = np.column_stack([outline[:, 0] - 0.17 * (55 + 38 * np.clip((outline[:, 0] - 764) / 80, 0, 1)), outline[:, 1]])
    p = np.column_stack([800 - outline[:, 0], GROUND - outline[:, 1]])

    def dist(s):
        def f(x, y, z):
            edge = polygon(p, x, z)
            thick = 3 + 1.8 * np.exp(-(((edge + 3) / 3.2) ** 2)) + 7 * step(28, 46, x) * step(320, 372, z)
            slab = (np.abs(s * y - ear_sheet(x, z)) - thick) * 0.86
            return smax(slab, edge, 4)

        return f

    lo, hi = p.min(0), p.max(0)
    c.add((dist(1), np.array([lo[0], 36, lo[1]]), np.array([hi[0], 118, hi[1]])), k)
    c.add((dist(-1), np.array([lo[0], -118, lo[1]]), np.array([hi[0], -36, hi[1]])), k)


def tail(c):
    p = path([(1006, 392, 0, 13), (1017, 410, 0, 9), (1024, 432, 0, 7), (1026, 465, 1, 5.4), (1029, 500, 2, 4.4), (1035, 530, 3, 3.8), (1040, 545, 3, 4)])
    c.add(tube(p), 9)


# ---------------------------------------------------------------- carving

EYE = at(711, 211, 40)


def eyes(c):
    """A heavy lid over an almond opening; the eyeball itself is a separate piece."""
    for s in (1, -1):
        e = EYE * [1, s, 1]
        c.cut(ellipsoid(e + [3, 11 * s, -1], (17, 8, 12), pitch(-10)), 9)
        c.add(ellipsoid(e, (11.6, 5.6, 9.2), pitch(-10)), 5)
        m = pitch(-10)

        def lens(x, y, z, e=e):
            a = m[0, 0] * (x - e[0]) + m[0, 2] * (z - e[2])
            b = m[2, 0] * (x - e[0]) + m[2, 2] * (z - e[2])
            up = np.sqrt(a**2 + (b + 7.4) ** 2) - 11.6
            down = np.sqrt(a**2 + (b - 9.4) ** 2) - 12.6
            return smax(np.maximum(up, down), -(s * (y - e[1]) + 2), 1)

        c.cut((lens, e - 12, e + 12), 1.2)


def toes(c):
    for name, foot in FEET.items():
        count = 5 if "hand" in name else 4
        for toe in toes_of(foot, count):
            c.add(toe, 4.5)
        for nail in nails(foot, count):
            c.add(nail, 0.8)
        reach = 1.5 * foot["r"]
        c.cut((lambda x, y, z, f=foot: local(f, x, y, z)[2], foot["at"] - reach, foot["at"] + [reach, reach, 12]), 1.5)


# Side-view lines read from the references: (u, v) points, depth, width.
FOLDS = [
    # cheek and jaw, sweeping round the corner of the mouth
    ([(699, 226), (707, 236), (710, 250), (706, 263)], 1.7, 2.4),
    ([(711, 232), (719, 243), (721, 257), (714, 272)], 1.5, 2.6),
    ([(724, 222), (733, 238), (734, 258), (724, 279)], 1.5, 3.2),
    ([(745, 238), (747, 252), (742, 268)], 1.0, 2.8),
    ([(705, 277), (718, 283), (732, 282), (746, 273)], 1.5, 2.6),
    # under and before the eye
    ([(699, 219), (707, 223), (717, 222), (725, 216)], 1.5, 2.2),
    ([(694, 205), (698, 198), (706, 194), (716, 194)], 1.2, 2.2),
    ([(726, 204), (733, 209), (740, 211)], 1.1, 2.0),
    ([(690, 212), (692, 222), (688, 231)], 1.3, 2.6),
    # neck and shoulder
    ([(806, 300), (800, 330), (806, 360), (800, 392)], 2.6, 6.5),
    ([(800, 392), (786, 408), (768, 416), (750, 418)], 2.4, 4.5),
    ([(757, 349), (764, 362), (764, 378), (758, 394)], 1.7, 3.4),
    ([(740, 355), (746, 370), (746, 388), (741, 404)], 1.4, 3.0),
    ([(727, 362), (731, 376), (730, 392), (725, 408)], 1.2, 2.6),
    ([(775, 366), (786, 372), (793, 384)], 1.2, 2.6),
    # near forearm
    ([(700, 366), (698, 380), (702, 398)], 1.1, 2.4),
    ([(676, 372), (682, 384), (680, 400)], 1.7, 2.6),
    ([(666, 370), (673, 384), (671, 402)], 1.6, 2.4),
    ([(648, 384), (660, 391), (672, 404)], 1.4, 2.2),
    # flank, groin and hind leg
    ([(862, 452), (880, 466), (893, 484), (897, 505)], 2.8, 6.0),
    ([(905, 478), (908, 500), (918, 520), (930, 533)], 1.7, 3.4),
    ([(985, 478), (977, 498), (974, 516)], 1.6, 3.6),
    ([(922, 505), (936, 512), (952, 511)], 1.6, 3.0),
    ([(925, 516), (939, 523), (956, 521)], 1.8, 3.0),
    ([(931, 528), (945, 533), (960, 530)], 1.4, 2.6),
    ([(983, 524), (973, 532), (962, 534)], 1.5, 2.6),
    ([(934, 566), (950, 571), (968, 570), (984, 564)], 1.3, 2.4),
    ([(935, 575), (952, 580), (970, 579), (986, 573)], 1.1, 2.2),
]


def shift(points, near, far):
    """Carry a line drawn on a near limb over to its far twin."""
    return [(u + far[0] - near[0], v + far[1] - near[1]) for u, v in points]


def draw(c, points, side, start=150):
    p = spline(points, 20)
    q = at(p[:, 0], p[:, 1], 46)
    q[:, 1] = side * start
    q = c.cast(q, [0, -side, 0])
    for _ in range(12):  # follow the form, not every bump on it
        q[1:-1, 1] = (q[:-2, 1] + 2 * q[1:-1, 1] + q[2:, 1]) / 4
    return q


def folds(c, where):
    lines = []
    for pts, deep, wide in FOLDS:
        if not where(at(*np.mean(pts, axis=0))):
            continue
        u, v = np.mean(pts, axis=0)
        lip = 0.08 if wide > 4 else 0.3
        lines.append((draw(c, pts, 1), deep, wide, lip))
        if u < 720 and v > 340:
            pts = shift(pts, (661, 386), (646, 373))
        elif v > 495:
            pts = shift(pts, (953, 535), (887, 535))
        lines.append((draw(c, pts, -1), deep, wide, lip))
    c.carve(lines)


def spread(p, gap):
    """Keep points that are at least `gap` apart."""
    kept = np.empty((0, 3))
    for q in p:
        if not len(kept) or ((kept - q) ** 2).sum(1).min() > gap * gap:
            kept = np.vstack([kept, q])
    return kept


def bulge(c, p, n, e):
    """How far the surface drops away from its tangent plane at distance e: (mean, lowest) around each point."""
    side = unit(np.cross(n, [0.31, 0.12, 0.94]))
    up = np.cross(n, side)
    ring = [c.sample(p + e * (np.cos(a) * side + np.sin(a) * up)) for a in np.linspace(0, 2 * np.pi, 8, endpoint=False)]
    return np.mean(ring, 0), np.min(ring, 0)


def scrape(c, seed=7):
    """Cut the big masses into planes, broad ones first, like a knife over clay.

    Each cut is only as deep as the surface is curved, so neighbouring planes meet
    in a clean edge and flat or hollow places are left alone.
    """
    rng = np.random.default_rng(seed)
    for gap, share, force in ((31, 1.0, 1.8), (14, 0.45, 1.4)):
        m = 3600
        p = np.column_stack([rng.uniform(-225, 150, m), rng.choice([-150, 150], m), rng.uniform(20, 440, m)])
        aim = np.column_stack([rng.normal(0, 0.45, m), -np.sign(p[:, 1]), rng.normal(0, 0.55, m)])
        p = c.cast(p, unit(aim), 260)
        flat = p * [1, 0, 1]
        eye = np.linalg.norm(flat - EYE * [1, 0, 1], axis=1) < 8 + 1.4 * gap
        eye |= np.linalg.norm(flat - at(692, 258), axis=1) < 8 + 1.2 * gap  # the walls round the mouth are thin too
        thin = (p[:, 0] > 84) & (p[:, 2] > 300) & (p[:, 2] < 385) | (p[:, 0] > 108) & (p[:, 2] > 300)
        tail = (p[:, 0] < -198) & (np.abs(p[:, 1]) < 16)
        feet = (p[:, 2] < 48) | ((p[:, 0] > 125) & (p[:, 2] < 250))
        p = spread(p[c.holds(p) & (np.abs(c.sample(p)) < 0.3) & ~(eye | thin | tail | (feet & (gap > 20)))], gap)
        p = p[rng.random(len(p)) < share]
        n = c.normal(p, 0.3 * gap)
        deep, low = bulge(c, p, n, gap / 2)
        deep = np.clip(force * deep, 0, 5.5) * rng.uniform(0.8, 1.25, len(p))
        r = 1.05 * gap
        for q, way, cut in zip(p[low > -1.2], n[low > -1.2], deep[low > -1.2]):
            if cut < 0.15:
                continue
            most = max(2.2, 2.4 * cut)

            def plane(x, y, z):
                away = np.sqrt((x - q[0]) ** 2 + (y - q[1]) ** 2 + (z - q[2]) ** 2)
                return step(1.3 * r, r, away), -((x - q[0]) * way[0] + (y - q[1]) * way[1] + (z - q[2]) * way[2] + cut)

            c.edit((plane, q - 1.3 * r, q + 1.3 * r), 0, lambda d, b: d + b[0] * most * np.tanh(np.maximum(-b[1] - d, 0) / most))


# Veins and pleats standing up on the ears, drawn the same way.
VEINS = [
    ([(782, 214), (797, 219), (812, 230), (825, 245)], -1.1, 2.6),
    ([(778, 226), (790, 240), (800, 254), (806, 264)], -1.0, 2.4),
    ([(772, 240), (777, 256), (781, 272)], -0.9, 2.2),
    ([(797, 219), (808, 218), (821, 224)], -0.8, 1.9),
    ([(790, 240), (802, 243), (814, 253)], -0.8, 1.9),
]


# ---------------------------------------------------------------- the trunk's own coordinates


def trunk_frame(s):
    """Middle, radius and back-facing normal of the trunk at length s."""
    p = spline(TRUNK, 28)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p[:, :3], axis=0), axis=1))]
    t = unit(np.gradient(p[:, [0, 2]], axis=0))
    cx, cz, r, tx, tz = (np.interp(s, run, c) for c in (p[:, 0], p[:, 2], p[:, 3], t[:, 0], t[:, 1]))
    return cx, cz, r, -tz, tx


def settle(s, x, z):
    """Slide s to the true foot of each point; the tube only finds the nearest short cone, which leaves saw teeth."""
    s = s.astype(float)
    for _ in range(3):
        cx, cz, _, nx, nz = trunk_frame(s)
        s = s + 0.7 * np.clip((x - cx) * nz - (z - cz) * nx, -2, 2)
    return s


def round_trunk(s, x, y, z):
    """Angle about the trunk, zero along its back, and the radius there."""
    cx, cz, r, nx, nz = trunk_frame(s)
    return np.arctan2(y, (x - cx) * nx + (z - cz) * nz), r


# Ceremonial paint on the hide, as side-view lines: (points, half width).
PAINT = [
    ([(790, 264), (778, 250), (775, 231), (785, 215), (802, 211), (814, 223), (810, 238), (798, 239), (794, 230)], 1.5),
    ([(791, 254), (784, 244), (782, 233), (788, 223)], 0.9),
    ([(724, 213), (732, 219), (741, 219), (748, 212)], 1.5),
    ([(724, 219), (733, 226), (744, 225)], 1.0),
]


def paint(p, n):
    """How much ceremonial paint each hide vertex carries, 0 to 1."""
    u = 800 + 0.17 * np.abs(p[:, 1]) - p[:, 0]
    v = GROUND - p[:, 2]
    out = np.zeros(len(p))
    side = (np.abs(p[:, 1]) > 24) & (p[:, 2] > 290) & (p[:, 0] > -60) & (p[:, 0] < 100) & (n[:, 1] * np.sign(p[:, 1]) > 0.15)
    side &= (u < 768) | (np.abs(np.abs(p[:, 1]) - ear_sheet(p[:, 0], p[:, 2])) < 8)  # the ears, not the neck behind them
    i = np.flatnonzero(side)
    a, b = u[i], v[i]
    best = np.full(len(i), 9.0)

    def reach(points, w):
        q = spline(points, 60)
        d = np.sqrt(((a[:, None] - q[:, 0]) ** 2 + (b[:, None] - q[:, 1]) ** 2).min(1))
        return d - w

    for points, w in PAINT:
        best = np.minimum(best, reach(points, w))
    # a border and a row of dots just inside the ear's rim, dots round the eye
    rim = spline([*EAR, EAR[0]], 5)
    edge = polygon(rim, a, b)
    hem = (b > 206) & (a > 768)
    best = np.where(hem, np.minimum(best, np.abs(edge + 7.5) - 1.1), best)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(rim, axis=0), axis=1))]
    ticks = np.arange(0, run[-1], 8.5)
    near = np.column_stack([np.interp(ticks, run, rim[:, k]) for k in (0, 1)])
    mid = near.mean(0)
    dots = near + unit(mid - near) * 13.5
    dots = dots[(dots[:, 1] > 210) & (dots[:, 0] > 778)]
    t = np.radians(np.arange(-150, 60, 21))
    dots = np.vstack([dots, np.column_stack([711 + 19 * np.cos(t), 211 + 16.5 * np.sin(t)])])
    best = np.minimum(best, np.sqrt(((a[:, None] - dots[:, 0]) ** 2 + (b[:, None] - dots[:, 1]) ** 2).min(1)) - 1.7)
    out[i] = np.clip(0.5 - best / 0.9, 0, 1)
    return out


def bust(h):
    """Head and trunk of the body without limbs or ears, for jewellery to lie on."""
    c = Clay((-268, -120, 120), (212, 120, 516), h)
    torso(c)
    shoulders(c)
    skull(c)
    return c


def build(h):
    """The whole body, roughly, for jewellery to rest on."""
    c = Clay((-268, -120, -6), (236, 120, 516), h)
    torso(c)
    limbs(c)
    skull(c)
    mouth(c)
    tail(c)
    return c


# The sculpt is split where the collar hides the seam, so the head can have finer clay.
NECK_LOW, NECK_WAY = at(718, 327), unit(np.array([-49, 0, 33.0]))  # the collar's line, front to nape
NECK_DOWN = unit(np.array([-33 * 0.99, 0, -49.0]))


def below_neck(p):
    return (np.asarray(p, float) - NECK_LOW) @ NECK_DOWN


def head(h):
    c = Clay((-64, -120, 236), (236, 120, 516), h)
    torso(c)
    shoulders(c)
    skull(c)
    mouth(c)
    eyes(c)
    scrape(c)
    folds(c, lambda p: below_neck(p) < 0)
    c.trim(NECK_DOWN, NECK_LOW @ NECK_DOWN + 4)
    ears(c)
    c.carve([(draw(c, pts, s), deep, wide, 0.0) for pts, deep, wide in VEINS for s in (1, -1)])
    return c


def body(h):
    c = Clay((-268, -120, -6), (236, 120, 400), h)
    torso(c)
    limbs(c)
    tail(c)
    scrape(c)
    toes(c)
    folds(c, lambda p: below_neck(p) >= 0)
    c.trim(-NECK_DOWN, -(NECK_LOW @ NECK_DOWN) + 4, 104)  # the raised forelegs lie beyond, and stay
    return c
