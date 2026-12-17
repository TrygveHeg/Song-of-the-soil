"""M58: MakeHuman-deler (hår, bryn, vipper, klær; CC0, art/portrait/assets/) bundet til grunnmodellen hm08.

En .mhclo-fil gir for hvert punkt i delen tre punkter på grunnmodellen med vekter, og et avsett som skaleres med
tre mål på kroppen. Regnes delen ut på grunnmodellen formet av en nøkkel, følger den nøkkelen."""
from __future__ import annotations

import os
from dataclasses import dataclass

from tools.portrait.makehuman import ROOT

ASSETS = os.path.join(ROOT, "art", "portrait", "assets")


@dataclass
class Cloth:
    name: str
    faces: list[list[tuple[int, int]]]     # (punkt, uv) per hjørne
    uvs: list[tuple[float, float]]
    under: list[tuple]                     # (punkter, vekter, avsett)
    scales: dict[str, tuple[int, int, float]]
    hidden: set[int]                       # punkter på kroppen delen dekker


def read(name: str) -> Cloth:
    folder = os.path.join(ASSETS, name)
    uvs, faces, n = [], [], 0
    with open(os.path.join(folder, "piece.obj"), encoding="utf-8", errors="replace") as fh:
        for line in fh:
            p = line.split()
            if not p:
                continue
            if p[0] == "v":
                n += 1
            elif p[0] == "vt":
                uvs.append((float(p[1]), float(p[2])))
            elif p[0] == "f":
                ids = [q.split("/") for q in p[1:]]
                faces.append([(int(q[0]) - 1, int(q[1]) - 1) for q in ids])
    under, scales, hidden, part = [], {}, set(), ""
    with open(os.path.join(folder, "piece.mhclo"), encoding="utf-8", errors="replace") as fh:
        for line in fh:
            p = line.split()
            if not p or p[0].startswith("#"):
                continue
            if p[0] in ("x_scale", "y_scale", "z_scale"):
                scales[p[0][0]] = (int(p[1]), int(p[2]), float(p[3]))
            elif p[0] in ("verts", "delete_verts"):
                part = p[0]
            elif p[0].lstrip("-").replace(".", "").isdigit():
                if part == "verts" and len(under) < n:
                    if len(p) == 1:
                        under.append(((int(p[0]),), (1.0,), (0.0, 0.0, 0.0)))
                    else:
                        under.append((tuple(int(q) for q in p[:3]), tuple(float(q) for q in p[3:6]),
                                      tuple(float(q) for q in p[6:9])))
                elif part == "delete_verts":
                    k = 0
                    while k < len(p):
                        if k + 2 < len(p) and p[k + 1] == "-":
                            hidden.update(range(int(p[k]), int(p[k + 2]) + 1))
                            k += 3
                        else:
                            hidden.add(int(p[k]))
                            k += 1
            else:
                part = "" if part == "delete_verts" else part
    if len(under) != n:
        raise ValueError(f"{name}: {len(under)} bindinger for {n} punkter")
    return Cloth(name, faces, uvs, under, scales, hidden)


def fit(c: Cloth, body) -> list[tuple[float, float, float]]:
    """Delens punkter på kroppen `body` (alle grunnmodellens punkter, desimeter, y opp)."""
    s = []
    for k, axis in enumerate("xyz"):
        a, b, d = c.scales[axis]
        s.append(abs(body[a][k] - body[b][k]) / d)
    return [tuple(sum(body[i][k] * w for i, w in zip(ids, ws)) + off[k] * s[k] for k in range(3))
            for ids, ws, off in c.under]
