"""M58: egne frisyrer og hatt til portrettet – flettene som tre strenger langs en bane, oppå hårkappa fra ponytail01
(uten halen), og en rund filthatt. Meter i Blenders ramme (z opp, ansiktet mot -y). Brukes av tools/blender/build_portrait.py."""
from __future__ import annotations

import math

import numpy as np

# Et felt med bare strå i hårteksturen (hair_ponytail01.png), stråene på langs av v
STRANDS_U, STRANDS_V = (0.474, 0.512), (0.15, 0.42)
SIDES = 10


def spline(points, step=0.0025):
    """Catmull-Rom gjennom punktene, i jevne steg"""
    p = [np.array(q, float) for q in points]
    p = [2 * p[0] - p[1]] + p + [2 * p[-1] - p[-2]]
    raw = []
    for k in range(1, len(p) - 2):
        a, b, c, d = p[k - 1:k + 3]
        for t in np.linspace(0, 1, 24, endpoint=False):
            raw.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    raw.append(p[-2])
    return resample(np.array(raw), step)


def resample(raw, step=0.0025):
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(raw, axis=0), axis=1))])
    at = np.linspace(0, s[-1], max(8, int(s[-1] / step)))
    return np.stack([np.interp(at, s, raw[:, k]) for k in range(3)], 1)


def _wave(t, lo, hi):
    """Fram og tilbake mellom lo og hi, så teksturen ikke får skjøter"""
    t = t % 2.0
    return lo + (hi - lo) * (t if t <= 1 else 2 - t)


def braid(path, out, width=0.011, pitch=0.052, taper=0.0):
    """Tre strenger langs path; out = retningen bort fra hodet i hvert punkt. Gir (punkter, flater, uv per hjørne, skygge per
    punkt, banepunktet hvert punkt hører til). taper: andelen av lengden der fletta smalner mot slutten."""
    n = len(path)
    tang = np.gradient(path, axis=0)
    tang /= np.linalg.norm(tang, axis=1)[:, None]
    nor = out - (out * tang).sum(1)[:, None] * tang
    nor /= np.linalg.norm(nor, axis=1)[:, None]
    side = np.cross(tang, nor)
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
    size = np.ones(n)
    if taper > 0:
        size = np.clip((s[-1] - s) / (taper * s[-1]), 0.25, 1.0) ** 0.6
    verts, faces, uvs, shade, owner = [], [], [], [], []
    for k in range(3):
        th = 2 * math.pi * (s / pitch + k / 3)
        mid = path + side * (width * size * np.cos(th))[:, None] + nor * (0.55 * width * size * np.sin(2 * th))[:, None]
        t = np.gradient(mid, axis=0)
        t /= np.linalg.norm(t, axis=1)[:, None]
        a = nor - (nor * t).sum(1)[:, None] * t
        a /= np.linalg.norm(a, axis=1)[:, None]
        b = np.cross(t, a)
        first = len(verts)
        for i in range(n):
            for j in range(SIDES):
                w = 2 * math.pi * j / SIDES
                off = a[i] * math.cos(w) * 0.62 + b[i] * math.sin(w) * 0.78
                verts.append(mid[i] + off * width * size[i])
                # Mørkest der strengen dukker under de andre og på innsiden
                depth = 0.5 - 0.5 * math.sin(2 * th[i]) * 0.9
                shade.append(min(1.0, max(0.0, 0.75 * depth ** 1.5 + 0.35 * max(0.0, -math.cos(w)) + 0.15 * abs(math.sin(w)))))
                owner.append(i)
        for i in range(n - 1):
            for j in range(SIDES):
                q = (j + 1) % SIDES
                faces.append((first + i * SIDES + j, first + i * SIDES + q, first + (i + 1) * SIDES + q, first + (i + 1) * SIDES + j))
                uv = []
                for ii, jj in ((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)):
                    uv.append((_wave(2 * jj / SIDES + 0.37 * k, *STRANDS_U), _wave(s[ii] / 0.11 + 0.6 * k, *STRANDS_V)))
                uvs.append(uv)
    return verts, faces, uvs, shade, owner


def skull_fit(before, after):
    """Skalering og flytting per akse som tar skallen fra before til after (punkter over ørene)"""
    out = []
    for k in range(3):
        a = np.stack([before[:, k], np.ones(len(before))], 1)
        out.append(np.linalg.lstsq(a, after[:, k], rcond=None)[0])
    return np.array(out)               # [akse] -> (skala, flytt)


def hat(centre, half, z0):
    """Rund filthatt med bred, litt ujevn brem. centre = (x, y) og half = (x, y): skallens ellipse i høyden z0."""
    # (avstand ut fra skallen, høyde, ujevnhet)
    profile = [(0.010, -0.004, 0.2), (0.024, -0.005, 0.5), (0.040, -0.007, 1.0), (0.042, -0.005, 1.0), (0.040, -0.003, 1.0), (0.024, 0.000, 0.5),
               (0.012, 0.004, 0.2), (0.0095, 0.006, 0.1), (0.0115, 0.009, 0.1), (0.0115, 0.014, 0.1), (0.0085, 0.017, 0.1), (0.006, 0.027, 0.15), (0.001, 0.038, 0.25),
               (-0.008, 0.048, 0.35), (-0.020, 0.055, 0.45), (-0.036, 0.060, 0.5), (-0.054, 0.062, 0.5)]
    around = 56
    verts, faces = [], []
    for out, z, rough in profile:
        for j in range(around):
            a = 2 * math.pi * j / around
            c, d = math.cos(a), math.sin(a)
            wob = 0.0035 * math.sin(2 * a + 0.9) + 0.003 * math.sin(3 * a + 2.0) + 0.0015 * math.sin(7 * a)
            verts.append((centre[0] + (half[0] + out) * c, centre[1] + (half[1] + out) * d, z0 + z + rough * wob))
    for i in range(len(profile) - 1):
        for j in range(around):
            q = (j + 1) % around
            faces.append((i * around + j, i * around + q, (i + 1) * around + q, (i + 1) * around + j))
    last = (len(profile) - 1) * around
    top = np.mean(np.array(verts[last:]), 0)
    verts.append(tuple(top + np.array([0, 0, 0.0005])))
    faces += [(last + j, last + (j + 1) % around, len(verts) - 1) for j in range(around)]
    return verts, faces
