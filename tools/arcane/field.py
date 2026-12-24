"""A small signed-distance sculpting kit. Distances are negative inside the clay."""

import numpy as np

FAR = 40.0
REACH = 30.0  # how far from a tube its distance is still exact; covers every blend radius


def unit(v):
    v = np.asarray(v, float)
    return v / np.linalg.norm(v, axis=-1, keepdims=True)


def smin(a, b, k):
    h = np.maximum(k - np.abs(a - b), 0) / k
    return np.minimum(a, b) - h * h * k / 4


def smax(a, b, k):
    return -smin(-a, -b, k)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def spline(points, n):
    """Centripetal-ish Catmull-Rom through rows of any width, n samples per span."""
    p = np.asarray(points, float)
    p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    t = np.linspace(0, 1, n, endpoint=False)[:, None]
    spans = [
        b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)))
        for a, b, c, d in zip(p, p[1:], p[2:], p[3:])
    ]
    return np.vstack([*spans, p[-2:-1]])


def pitch(deg):
    """Rows are the local forward, side and up axes, nose up by deg."""
    a = np.radians(deg)
    c, s = np.cos(a), np.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def ellipsoid(center, radii, axes=None):
    # float32 throughout, or fine volumes would need twice the memory
    c, r = np.asarray(center, np.float32), np.asarray(radii, np.float32)
    m = np.eye(3, dtype=np.float32) if axes is None else np.asarray(axes, np.float32)
    reach = np.sqrt(((m * r[:, None]) ** 2).sum(0))

    def dist(x, y, z):
        q = [m[i, 0] * (x - c[0]) + m[i, 1] * (y - c[1]) + m[i, 2] * (z - c[2]) for i in range(3)]
        k0 = np.sqrt(sum((a / b) ** 2 for a, b in zip(q, r)))
        k1 = np.sqrt(sum((a / b**2) ** 2 for a, b in zip(q, r)))
        return k0 * (k0 - 1) / np.maximum(k1, 1e-6)

    return dist, c - reach, c + reach


def tube(points, n=6, wide=1.0, bump=None, wrap=None):
    """Round cones along a spline of (x, y, z, r). `wide` stretches the section sideways.

    bump(s, x, y, z) adds to the distance; wrap(d, s, x, y, z) replaces it. s is the length along the tube.
    """
    p = spline(points, n)
    mid = p[:, 1].mean() if wide != 1 else 0
    p[:, 1] = mid + (p[:, 1] - mid) / wide
    p = p.astype(np.float32)
    along = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p[:, :3], axis=0), axis=1))].astype(np.float32)
    pad = p[:, 3:4]
    lo, hi = (p[:, :3] - pad).min(0), (p[:, :3] + pad).max(0)

    def dist(x, y, z):
        """Only visits voxels near each cone; everything else stays far away."""
        y = mid + (y - mid) / wide
        best = np.full(np.broadcast_shapes(x.shape, y.shape, z.shape), FAR, np.float32)
        where = np.zeros_like(best)
        lines = [g.ravel() for g in (x, y, z)]
        for a, b, s, e in zip(p, p[1:], along, along[1:]):
            r = max(a[3], b[3]) + REACH
            span = [np.searchsorted(g, (min(a[i], b[i]) - r, max(a[i], b[i]) + r)) for i, g in enumerate(lines)]
            cut = tuple(slice(*i) for i in span)
            if not best[cut].size:
                continue
            X, Y, Z = x[cut[0]], y[:, cut[1]], z[:, :, cut[2]]
            ab = b[:3] - a[:3]
            t = ((X - a[0]) * ab[0] + (Y - a[1]) * ab[1] + (Z - a[2]) * ab[2]) / max(ab @ ab, 1e-9)
            t = np.clip(t, 0, 1).astype(np.float32)
            q = (X - a[0] - t * ab[0]) ** 2 + (Y - a[1] - t * ab[1]) ** 2 + (Z - a[2] - t * ab[2]) ** 2
            d = np.sqrt(q) - (a[3] + t * (b[3] - a[3]))
            near = d < best[cut]
            best[cut] = np.where(near, d, best[cut])
            where[cut] = np.where(near, s + t * (e - s), where[cut])
        if wrap:
            return wrap(best, where, x, y, z)
        return best + bump(where, x, y, z) if bump else best

    stretch = np.array([1, wide, 1])
    c = np.array([0, mid, 0])
    return dist, (lo - c) * stretch + c, (hi - c) * stretch + c


def rod(points, n=6, wide=1.0):
    """The same solid as a tube, for loose points instead of a grid."""
    p = spline(points, n)
    mid = p[:, 1].mean() if wide != 1 else 0
    p[:, 1] = mid + (p[:, 1] - mid) / wide

    def dist(x, y, z):
        q = np.column_stack([x, mid + (y - mid) / wide, z])
        best = np.full(len(q), FAR)
        for a, b in zip(p, p[1:]):
            ab = b[:3] - a[:3]
            t = np.clip((q - a[:3]) @ ab / max(ab @ ab, 1e-9), 0, 1)
            best = np.minimum(best, np.linalg.norm(q - a[:3] - t[:, None] * ab, axis=1) - (a[3] + t * (b[3] - a[3])))
        return best

    return dist


def polygon(points, x, z):
    """Exact signed distance to a closed 2D outline."""
    p = np.asarray(points, float)
    q = np.roll(p, 1, axis=0)
    best = np.full(np.broadcast_shapes(x.shape, z.shape), 1e18)
    inside = np.zeros(best.shape, bool)
    for a, b in zip(p, q):
        e, wx, wz = b - a, x - a[0], z - a[1]
        t = np.clip((wx * e[0] + wz * e[1]) / max(e @ e, 1e-9), 0, 1)
        best = np.minimum(best, (wx - e[0] * t) ** 2 + (wz - e[1] * t) ** 2)
        over, under, side = z >= a[1], z < b[1], e[0] * wz > e[1] * wx
        inside ^= (over & under & side) | (~over & ~under & ~side)
    return np.where(inside, -1, 1) * np.sqrt(best)


class Clay:
    """A distance volume, edited in place because copies of it are expensive."""

    def __init__(self, lo, hi, h):
        self.lo, self.h = np.asarray(lo, float), h
        self.n = np.ceil((np.asarray(hi, float) - self.lo) / h).astype(int) + 1
        self.d = np.full(self.n, FAR, np.float32)

    def window(self, lo, hi, pad):
        a = np.clip(np.floor((lo - pad - self.lo) / self.h).astype(int), 0, self.n)
        b = np.clip(np.ceil((hi + pad - self.lo) / self.h).astype(int) + 1, 0, self.n)
        cut = tuple(slice(i, j) for i, j in zip(a, b))
        axes = [(self.lo[i] + self.h * np.arange(a[i], b[i])).astype(np.float32) for i in range(3)]
        return cut, np.meshgrid(*axes, indexing="ij", sparse=True)

    def edit(self, shape, pad, blend):
        dist, lo, hi = shape
        cut, xyz = self.window(np.asarray(lo), np.asarray(hi), pad)
        if all(s.stop > s.start for s in cut):
            self.d[cut] = blend(self.d[cut], dist(*xyz))

    def add(self, shape, k=8):
        self.edit(shape, k + 6, lambda a, b: smin(a, b, k))

    def cut(self, shape, k=4):
        self.edit(shape, k + 6, lambda a, b: smax(a, -b, k))

    def smooth(self, rounds):
        """Melt small bumps away, for the surface that metal lies on."""
        for _ in range(rounds):
            for axis in range(3):
                d = np.moveaxis(self.d, axis, 0)
                d[1:-1] = 0.5 * d[1:-1] + 0.25 * (d[:-2] + d[2:])
        return self

    def holds(self, p, margin=4):
        """Which points lie inside the volume."""
        return ((p > self.lo + margin) & (p < self.lo + (self.n - 1) * self.h - margin)).all(-1)

    def trim(self, normal, offset, front=1e9):
        """Cut away everything beyond a plane, up to x = front."""
        x, y, z = np.meshgrid(*(self.lo[i] + self.h * np.arange(self.n[i]) for i in range(3)), indexing="ij", sparse=True)
        for i in np.flatnonzero(x.ravel() < front):
            np.maximum(self.d[i], (x[i] * normal[0] + y[0] * normal[1] + z[0] * normal[2] - offset).astype(np.float32), out=self.d[i])

    def sample(self, p):
        q = np.clip((np.asarray(p, float) - self.lo) / self.h, 0, self.n - 1.001)
        i = q.astype(int)
        f = q - i
        out = 0
        for c in np.ndindex(2, 2, 2):
            w = np.prod(np.where(np.array(c) == 1, f, 1 - f), axis=-1)
            out = out + w * self.d[i[..., 0] + c[0], i[..., 1] + c[1], i[..., 2] + c[2]]
        return out

    def normal(self, p, e=None):
        e = e or 1.5 * self.h
        p = np.asarray(p, float)
        g = np.stack([self.sample(p + e * a) - self.sample(p - e * a) for a in np.eye(3)], -1)
        return g / np.maximum(np.linalg.norm(g, axis=-1, keepdims=True), 1e-9)

    def cast(self, p, way, reach=200):
        """March points along `way` until they meet the surface."""
        p, way = np.array(p, float), np.broadcast_to(np.asarray(way, float), np.shape(p))
        gone = np.zeros(p.shape[:-1])
        for _ in range(90):
            d = np.clip(self.sample(p), -8, 8) * 0.8
            d = np.where(gone < reach, d, 0)
            p = p + way * d[..., None]
            gone = gone + np.abs(d)
        return p

    def stroke(self, points, deep, wide, lip=0.35):
        """Press (deep > 0) or raise a tapered line that already lies on the surface."""
        p = np.asarray(points, float)
        m = len(p)
        taper = np.sin(np.pi * np.linspace(0.02, 0.98, m)) ** 0.9
        for a, b, s, t in zip(p, p[1:], taper, taper[1:]):
            r = 3 * wide
            cut, (x, y, z) = self.window(np.minimum(a, b), np.maximum(a, b), r)
            ab = b - a
            u = np.clip(((x - a[0]) * ab[0] + (y - a[1]) * ab[1] + (z - a[2]) * ab[2]) / max(ab @ ab, 1e-9), 0, 1)
            q = np.sqrt((x - a[0] - u * ab[0]) ** 2 + (y - a[1] - u * ab[1]) ** 2 + (z - a[2] - u * ab[2]) ** 2)
            yield cut, q, deep * (s + u * (t - s)), wide, lip

    def carve(self, strokes):
        """Apply many strokes at once, keeping the strongest where they meet."""
        push = np.zeros_like(self.d)
        for line in strokes:
            for cut, q, deep, wide, lip in self.stroke(*line):
                w = q / wide
                v = deep * (np.exp(-2.5 * w * w) - lip * np.exp(-4 * (w - 1.25) ** 2))
                old = push[cut]
                push[cut] = np.where(np.abs(v) > np.abs(old), v, old)
        self.d += push

    def mesh(self):
        import openvdb

        grid = openvdb.FloatGrid(FAR)
        grid.copyFromArray(np.clip(self.d, -FAR, FAR))
        p, tri, quad = grid.convertToPolygons(0.0, 0.0)
        return p * self.h + self.lo, np.vstack([tri, quad[:, [0, 1, 2]], quad[:, [0, 2, 3]]]).astype(np.int32)
