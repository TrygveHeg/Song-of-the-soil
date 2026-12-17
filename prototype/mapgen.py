#!/usr/bin/env python3
"""
Song Of The Soil - kontinentgenerator, prototype v0.1

Bygger kartet lag for lag ved å simulere årsakene i landskapet:
  1. Høyde       - kontinentform + fjellkjede + fraktal støy
  2. Klima       - vestavind, nedbør, regnskygge, temperatur, kystklima
  3. Erosjon     - isbreer (U-daler, fjorder) + elveerosjon (stream power)
  4. Vann        - fylling av forsenkninger (innsjøer), D8-avrenning, elver
  5. Jordsmonn   - elveavsetninger, marin leire, morene, myr, bart fjell
  6. Vegetasjon  - tregrense styrt av sommertemperatur
  7. Geologi     - bergartsprovinser -> malm og stein
  8. Ressurser   - fiske, vilt, vannkraft, torv
  9. Regioner    - utledes av klimaet, ikke tegnet inn
 10. Startsteder - spillbarhetskontroll

Alt er deterministisk fra seed. Bruk:
    python3 mapgen.py --seed 42 --out ut/
Prototypen bruker numpy sin RNG; C++-versjonen skal ha sin egen (f.eks. PCG32).
"""
import argparse
import heapq
import json
import os
import time

import numpy as np
from scipy import ndimage

# Enhet: høyde 1.0 = 2000 moh. Én rute = ca. 1 km.
H_SCALE_M = 2000.0
SQ2 = np.sqrt(2.0)
OFFS = [(-1, -1, SQ2), (-1, 0, 1.0), (-1, 1, SQ2), (0, -1, 1.0),
        (0, 1, 1.0), (1, -1, SQ2), (1, 0, 1.0), (1, 1, SQ2)]


# --------------------------------------------------------------------------
# Støy
# --------------------------------------------------------------------------
class Noise:
    """Vektorisert Perlin-støy med egen permutasjonstabell (seedbar)."""

    def __init__(self, rng):
        p = rng.permutation(256)
        self.P = np.concatenate([p, p]).astype(np.int64)
        ang = rng.uniform(0, 2 * np.pi, 256)
        self.G = np.stack([np.cos(ang), np.sin(ang)], axis=1)

    def noise(self, x, y):
        x0 = np.floor(x)
        y0 = np.floor(y)
        xf = x - x0
        yf = y - y0
        xi = x0.astype(np.int64) & 255
        yi = y0.astype(np.int64) & 255
        P, G = self.P, self.G

        def grad(ix, iy, dx, dy):
            h = P[P[ix] + iy] & 255
            return G[h, 0] * dx + G[h, 1] * dy

        u = xf * xf * xf * (xf * (xf * 6 - 15) + 10)
        v = yf * yf * yf * (yf * (yf * 6 - 15) + 10)
        n00 = grad(xi, yi, xf, yf)
        n10 = grad(xi + 1, yi, xf - 1, yf)
        n01 = grad(xi, yi + 1, xf, yf - 1)
        n11 = grad(xi + 1, yi + 1, xf - 1, yf - 1)
        a = n00 + u * (n10 - n00)
        b = n01 + u * (n11 - n01)
        return (a + v * (b - a)) * 1.4  # ca. [-1, 1]

    def fbm(self, x, y, octaves=5, lac=2.0, gain=0.5):
        s, amp, f, norm = 0.0, 1.0, 1.0, 0.0
        for o in range(octaves):
            s = s + amp * self.noise(x * f + o * 17.31, y * f + o * 9.73)
            norm += amp
            amp *= gain
            f *= lac
        return s / norm

    def ridged(self, x, y, octaves=5, lac=2.0, gain=0.5):
        s, amp, f, norm = 0.0, 1.0, 1.0, 0.0
        for o in range(octaves):
            n = 1.0 - np.abs(self.noise(x * f + o * 31.7, y * f + o * 4.1))
            s = s + amp * n * n
            norm += amp
            amp *= gain
            f *= lac
        return s / norm


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# --------------------------------------------------------------------------
# Hydrologi
# --------------------------------------------------------------------------
def ocean_mask(h):
    """Hav = sammenhengende områder under 0 som når kartkanten."""
    below = h < 0
    lab, n = ndimage.label(below)
    edge = np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))
    edge = edge[edge > 0]
    return np.isin(lab, edge)


def priority_flood(h, ocean, eps=1e-6):
    """Fyller forsenkninger (Barnes et al.) slik at alt drenerer til havet."""
    H, W = h.shape
    F = h.copy()
    done = np.zeros_like(ocean)
    heap = []
    # Start: alle havruter + kartkanten
    seeds = ocean.copy()
    seeds[0, :] = seeds[-1, :] = seeds[:, 0] = seeds[:, -1] = True
    for r, c in zip(*np.nonzero(seeds)):
        heapq.heappush(heap, (F[r, c], r * W + c))
        done[r, c] = True
    Ff = F.ravel()
    df = done.ravel()
    while heap:
        z, i = heapq.heappop(heap)
        r, c = divmod(i, W)
        for dr, dc, _ in OFFS:
            rr, cc = r + dr, c + dc
            if 0 <= rr < H and 0 <= cc < W:
                j = rr * W + cc
                if not df[j]:
                    df[j] = True
                    if Ff[j] <= z:
                        Ff[j] = z + eps
                    heapq.heappush(heap, (Ff[j], j))
    return F


def d8(F, ocean):
    """Bratteste nedoverretning. Returnerer mottaker (flat indeks, -1 = utløp) og helning."""
    H, W = F.shape
    pad = np.pad(F, 1, constant_values=np.inf)
    best = np.zeros((H, W))
    rec = np.full((H, W), -1, dtype=np.int64)
    rows, cols = np.indices((H, W))
    for dr, dc, dist in OFFS:
        nb = pad[1 + dr:1 + dr + H, 1 + dc:1 + dc + W]
        drop = (F - nb) / dist
        m = drop > best
        best[m] = drop[m]
        rec[m] = ((rows + dr) * W + (cols + dc))[m]
    rec[ocean] = -1
    return rec.ravel(), best


def accumulate(F, rec, weight):
    """Strømningsakkumulasjon i synkende høyderekkefølge."""
    order = np.argsort(-F.ravel(), kind="stable")
    A = weight.ravel().astype(np.float64).copy()
    for i in order:
        r = rec[i]
        if r >= 0:
            A[r] += A[i]
    return A.reshape(F.shape)


# --------------------------------------------------------------------------
# Klima
# --------------------------------------------------------------------------
def drains_west(rec, spine_x, W):
    """True der vannet til slutt renner ut på vestsiden av hovedvannskillet."""
    n = rec.size
    out = np.where(rec >= 0, rec, np.arange(n))
    for _ in range(20):  # pekerhopping til utløpet
        out = out[out]
    ox = out % W
    west = (ox / W) < spine_x.ravel()[out]
    return west.reshape(spine_x.shape)


def climate(h, ocean, yn):
    """Vestavind krysser kartet kolonne for kolonne.
    Returnerer nedbør (0..1), kystklima-indeks (1 = maritimt), vinter- og sommertemp (°C)."""
    H, W = h.shape
    land_h = np.where(ocean, 0.0, np.maximum(h, 0))
    hs = ndimage.gaussian_filter(land_h, 2.0)
    moist = np.ones(H)
    mari = np.ones(H)
    precip = np.zeros_like(h)
    maritime = np.zeros_like(h)
    prev = hs[:, 0]
    for x in range(W):
        cur = hs[:, x]
        sea = ocean[:, x]
        rise = np.maximum(cur - prev, 0)
        # Orografisk nedbør: luft som presses opp, regner ut fuktigheten
        rain = moist * (0.010 + 2.5 * rise + 0.035 * cur)
        rain = np.where(sea, moist * 0.01, rain)
        rain = np.minimum(rain, moist * 0.18)
        precip[:, x] = rain
        moist = moist - rain
        moist = np.where(sea, np.minimum(1.0, moist + 0.06), moist + 0.004 * (1 - moist))
        # Havets temperaturutjevning svekkes innover land og over fjell
        mari = np.where(sea, np.minimum(1.0, mari + 0.08),
                        mari * np.exp(-1 / 90.0) * np.exp(-5.0 * rise))
        maritime[:, x] = mari
        prev = cur
    precip = ndimage.gaussian_filter(precip, 1.5)
    precip = precip / np.percentile(precip[~ocean], 99)
    precip = np.clip(precip, 0, 1.2)
    precip = np.where(ocean, precip, 0.15 + 0.85 * precip ** 0.6)  # mindre ekstrem kontrast
    maritime = ndimage.gaussian_filter(maritime, 2.0)

    elev_km = np.maximum(h, 0) * H_SCALE_M / 1000.0
    north = 1 - yn  # 1 = lengst nord
    cont = 1 - maritime
    # v0.85 vinter: havet (Golfstrømmen) varmer kysten etter avstanden til havet; 1 °C kaldere per 100 m
    sea_w = 0.9 * np.exp(-ndimage.distance_transform_edt(~ocean) / 40.0)
    cont_w = 1 - np.maximum(maritime, sea_w)
    t_winter = 4.0 - 8.0 * north - 10.0 * elev_km - 9.0 * cont_w
    t_summer = 17.0 - 4.0 * north - 7.0 * north ** 2 - 6.5 * elev_km + 1.5 * cont
    return precip, maritime, t_winter, t_summer


def make_fish(rng, ocean, land, depth, yn, fjord_carve, river, A, chain=None):
    """Fiskeressurser: kystfiske, fjordfiske, tilfeldige fiskebanker med kvalitet,
    gyteplasser for skrei i nord og laks i elvemunninger. Verdier 0..1."""
    H, W = ocean.shape
    north = (1 - yn) ** 2
    dist_land = ndimage.distance_transform_edt(ocean)
    rr, cc = np.ogrid[:H, :W]
    feats = []

    # Kystfiske: grunt vann nær land, bedre mot nord
    coast = np.where(ocean, smoothstep(0.3, 0.0, depth) * np.exp(-dist_land / 10) * (0.25 + 0.35 * north), 0)
    # Fjordfiske: sild og torsk inne i fjordene, beskjedent
    fjord = np.where(ocean & (fjord_carve > 0.05), 0.3, 0.0)
    fjord = ndimage.gaussian_filter(fjord, 1.0) * ocean

    def place(n, cand_mask, weight, rmin, rmax, qlo, qhi, kind, min_sep, season):
        layer = np.zeros((H, W))
        ys, xs = np.nonzero(cand_mask)
        if len(ys) == 0:
            return layer
        w = weight[ys, xs]
        w = w / w.sum()
        placed = 0
        for _ in range(n * 30):
            if placed >= n:
                break
            i = rng.choice(len(ys), p=w)
            y, x = int(ys[i]), int(xs[i])
            if any((f["x"] - x) ** 2 + (f["y"] - y) ** 2 < min_sep ** 2 for f in feats):
                continue
            r = rng.uniform(rmin, rmax)
            q = float(np.clip(rng.uniform(qlo, qhi) * (0.75 + 0.25 * north[y, x] / max(north.max(), 1e-6) + 0.1), 0, 1))
            blob = q * np.exp(-(((rr - y) ** 2 + (cc - x) ** 2) / r ** 2))
            layer = np.maximum(layer, blob)
            feats.append({"type": kind, "x": x, "y": y, "radius": round(r, 1),
                          "kvalitet": round(q, 2), "sesong": season})
            placed += 1
        return layer * ocean

    # Fiskebanker: grunne områder et stykke ut fra land, flere og bedre i nord
    bank_cand = ocean & (depth > 0.03) & (depth < 0.35) & (dist_land > 6) & (dist_land < 45)
    n_banks = int(rng.integers(9, 15))
    banks = place(n_banks, bank_cand, 0.3 + 1.5 * north, 4, 11, 0.35, 1.0,
                  "fiskebank", 22, "hele året")
    # Skrei: gyteplasser tett under land i nord, svært rike, kun vinter
    skrei_cand = ocean & (yn < 0.17) & (dist_land >= 2) & (dist_land < 12) & (depth < 0.2)
    skrei_w = 0.2 + north
    if chain is not None:
        # Skreien søker til øykjeden og det skjermede fjordhavet innenfor (som Lofoten)
        near_chain = ndimage.distance_transform_edt(chain < 0) < 14
        skrei_cand = skrei_cand | (ocean & near_chain & (dist_land >= 2) & (depth < 0.25))
        skrei_w = skrei_w + 3.0 * near_chain
    n_skrei = int(rng.integers(3, 6))
    skrei = place(n_skrei, skrei_cand, skrei_w, 3, 7, 0.75, 1.0,
                  "gyteplass (skrei)", 25, "vinter (feb–apr)")
    # Laks: elver som renner ut i havet, nær munningen
    mouth = ndimage.binary_dilation(ocean, iterations=18) & river & ~ocean
    salmon = np.where(mouth, np.clip(np.log1p(A) / 8, 0, 1) * 0.5, 0)

    layers = {"kystfiske": coast, "fjordfiske": fjord, "fiskebanker": banks,
              "skrei": skrei, "laks": salmon}
    total = np.maximum.reduce([coast, fjord, banks, skrei])
    return total, feats, layers


def season_stats(t_winter, t_summer):
    """Årssyklus som cosinus: dager over 5 °C (vekstsesong) og måneder under 0 °C."""
    mean = (t_winter + t_summer) / 2
    amp = np.maximum((t_summer - t_winter) / 2, 0.1)

    def frac_above(th):
        return np.arccos(np.clip((th - mean) / amp, -1, 1)) / np.pi

    grow_days = 365 * frac_above(5.0)
    frost_months = 12 * (1 - frac_above(0.0))
    return grow_days, frost_months


REGION_NAMES = ["hav", "Fjordlandet", "Flatbygdene", "Nordkysten", "nabolandet"]

# Grunnformer. Vestkyst: (y, x)-punkter, nordkyst: (x, y)-punkter, i normaliserte koordinater
# (x 0..1 vest->øst, y 0..1 nord->sør). "add" = halvøyer (land), "cut" = bukter (hav), som kapsler
# ((x0, y0), (x1, y1), radius). Punktene får litt tilfeldig slingring fra seed.
SHAPES = {
    "rett kyst": dict(
        west=[(0, .13), (.3, .16), (.6, .12), (1, .14)],
        north=[(0, .07), (.5, .09), (1, .06)]),
    "diagonal": dict(
        west=[(0, .42), (.35, .29), (.7, .13), (1, .03)],
        north=[(0, .24), (.4, .14), (.75, .05), (1, .02)]),
    "stor bukt": dict(
        west=[(0, .12), (.5, .14), (1, .12)],
        north=[(0, .08), (1, .07)],
        cut=[((.0, .48), (.38, .60), .065)]),
    "sørvesthalvøy": dict(
        west=[(0, .14), (.5, .20), (.75, .27), (1, .28)],
        north=[(0, .10), (.6, .07), (1, .05)],
        add=[((.34, .62), (.02, .74), .075)]),
    "nordkapp": dict(
        west=[(0, .26), (.45, .14), (1, .15)],
        north=[(0, .28), (.28, .26), (.40, .06), (.48, .02), (.58, .05), (.70, .24), (1, .22)]),
    "smal midje": dict(
        west=[(0, .10), (.28, .15), (.50, .36), (.72, .15), (1, .10)],
        north=[(0, .07), (1, .08)]),
}

# Spesialformasjoner og sannsynlighet for at de dukker opp på et tilfeldig kart
FEATURES = {"skjærgård": 0.5, "store innsjøer": 0.6, "høyfjellsvidde": 0.5}


def _curve(pts, t, rng, jitter):
    from scipy.interpolate import PchipInterpolator
    a = np.array([p[0] for p in pts], dtype=float)
    b = np.array([p[1] for p in pts], dtype=float) + rng.normal(0, jitter, len(pts))
    f = PchipInterpolator(a, b, extrapolate=True)
    return f(np.clip(t, 0, 1)), f


def _capsule(xn, yn, p0, p1, asp):
    """Avstand fra hvert punkt til linjestykket p0-p1 (aspektkorrigert)."""
    px, py = xn, yn * asp
    ax, ay = p0[0], p0[1] * asp
    bx, by = p1[0], p1[1] * asp
    vx, vy = bx - ax, by - ay
    t = np.clip(((px - ax) * vx + (py - ay) * vy) / max(vx * vx + vy * vy, 1e-9), 0, 1)
    return np.hypot(px - (ax + t * vx), py - (ay + t * vy))


def lofoten_chain(rng, nz, xn, yn, asp, anchor, end):
    """Øygruppe av Lofoten-typen, laget ved erosjon:
    1. En lang, uregelmessig landmasse (en gammel fjellrygg) stikker ut fra fastlandet.
    2. Isbreer har skåret sund på tvers av ryggen med ulik avstand og bredde, slik at
       den deles i én eller flere store øyer og noen mindre. Noen sund går bare halvveis
       (fjorder og bukter), så øyene får ulik form.
    3. Holmer og skjær ligger igjen langs kantene."""
    ax, ay = anchor
    ex, ey = end
    dx, dy = ex - ax, (ey - ay) * asp
    seg = np.hypot(dx, dy)
    ux, uy = dx / seg, dy / seg
    px = xn + 0.012 * nz.fbm(xn * 14 + 910, yn * 14 * asp, 4)
    py = yn * asp + 0.012 * nz.fbm(xn * 14 + 930, yn * 14 * asp + 5, 4)
    rx, ry = px - ax, py - ay * asp
    along = rx * ux + ry * uy          # 0 ved fastlandet, seg ytterst
    across = -rx * uy + ry * ux
    t = along / seg
    # Ryggen: bredest innerst, smalner utover, med bølgende bredde
    width = 0.078 * (1.15 - 0.55 * np.clip(t, 0, 1)) * (1 + 0.35 * nz.fbm(t * 4 + 7.7, np.zeros_like(t) + 1.3, 3))
    bend = 0.020 * nz.fbm(t * 2.5 + 3.1, np.zeros_like(t) + 9.1, 2)  # ryggen slynger seg litt
    endcap = smoothstep(1.08, 0.92, t) * smoothstep(-0.12, 0.02, t)
    field = (1 - np.abs(across - bend) / np.maximum(width, 1e-3)) * endcap - (1 - endcap)
    field = field + 0.25 * nz.fbm(xn * 32 + 900, yn * 32 * asp, 4)

    # Isbre-sund på tvers av ryggen
    n_cut = int(rng.integers(3, 7))
    cuts = []
    while len(cuts) < n_cut:
        tc = float(rng.uniform(0.10, 0.95))
        if all(abs(tc - c) > 0.08 for c in cuts):
            cuts.append(tc)
    cut_info = []
    for tc in sorted(cuts):
        ang = rng.uniform(-0.55, 0.55)                    # skrått, ikke rett på tvers
        wc = rng.uniform(0.006, 0.020)                    # smalt sund til bred fjord
        through = rng.random() < 0.7                      # gjennomgående sund eller bare fjord
        side = rng.choice([-1.0, 1.0])
        # Avstand langs ryggen fra sundets midtlinje, rotert
        da = (along - tc * seg) * np.cos(ang) + (across - bend) * np.sin(ang)
        wob = 1 + 0.4 * nz.fbm(xn * 20 + 1000 + tc * 50, yn * 20 * asp, 3)
        cutf = np.exp(-(da / (wc * wob)) ** 2)
        if not through:
            reach = rng.uniform(0.2, 0.8)                 # hvor langt inn fjorden går
            cutf = cutf * smoothstep(-reach, -reach + 0.3, side * (across - bend) / np.maximum(width, 1e-3))
        field = field - 2.0 * cutf
        cut_info.append({"t": round(tc, 2), "sund": bool(through), "bredde": round(float(wc), 3)})

    # Holmer og skjær langs kantene
    edge = (field < 0) & (field > -0.45)
    islet = nz.fbm(xn * 60 + 1100, yn * 60 * asp, 3)
    field = np.where(edge & (islet > 0.30 + 0.5 * (-field)), 0.05, field)
    return field, cut_info


# --------------------------------------------------------------------------
# Generator
# --------------------------------------------------------------------------
def generate(seed, W=320, H=448, erosion_iters=20, log=print, shape=None, lofoten=None, features=None):
    t0 = time.time()
    rng = np.random.default_rng(seed)
    shape_names = list(SHAPES)
    if shape is None:
        shape = shape_names[int(rng.integers(len(shape_names)))]
    if lofoten is None:
        lofoten = bool(rng.random() < 0.6)
    if features is None:
        features = [f for f, p in FEATURES.items() if rng.random() < p]
    features = list(features)
    tmpl = SHAPES[shape]
    nz = Noise(rng)
    ys, xs = np.mgrid[0:H, 0:W].astype(np.float64)
    xn = xs / W
    yn = ys / H  # 0 = nord, 1 = sør
    asp = H / W
    L = {}

    # ---- 1. Høyde ---------------------------------------------------------
    log("1/10 høyde")
    wx = xn + 0.07 * nz.fbm(xn * 3 + 5, yn * 3 * asp, 5)
    wy = yn + 0.06 * nz.fbm(xn * 3 + 50, yn * 3 * asp + 7, 5)
    # Hav bare i vest og nord. Landet fortsetter østover og sørover forbi riksgrensen.
    # Grunnformen gir kystlinjene, støy og slingring gjør hver seed unik.
    log(f"   grunnform: {shape}, øykjede: {'ja' if lofoten else 'nei'}, spesialformer: {', '.join(features) or 'ingen'}")
    coast_x, fx = _curve(tmpl["west"], wy, rng, 0.015)
    coast_y, fy = _curve(tmpl["north"], wx, rng, 0.012)
    lof_y = float(rng.uniform(0.20, 0.30))
    if lofoten:
        # Et stort skjermet fjordhav (Vestfjorden) som øykjeden ligger utenfor
        bump = lambda y: 0.17 * np.exp(-((y - lof_y) / 0.075) ** 2)
        coast_x = coast_x + bump(wy)
    coast_x = coast_x + 0.035 * nz.fbm(wy * 5 + 21, np.zeros_like(wy) + 0.3, 4)
    coast_y = coast_y + 0.030 * nz.fbm(wx * 5 + 41, np.zeros_like(wx) + 0.7, 4)
    cont = np.minimum((wx - coast_x) / 0.22, (wy - coast_y) / 0.18)
    for p0, p1, r in tmpl.get("add", []):
        cont = np.maximum(cont, (r - _capsule(wx, wy, p0, p1, asp)) / 0.12)
    for p0, p1, r in tmpl.get("cut", []):
        cont = np.minimum(cont, (_capsule(wx, wy, p0, p1, asp) - r) / 0.10)
    cont = np.minimum(cont, 1.0)
    cont = cont + 0.13 * nz.fbm(xn * 9 + 11, yn * 9 * asp + 3, 6, gain=0.55)
    chain = None
    if lofoten:
        y0 = lof_y - 0.08
        x0 = float(fx(y0)) + float(bump(y0)) + 0.02
        y0 = max(y0, float(fy(x0)) + 0.05)
        x0 = float(fx(y0)) + float(bump(y0)) + 0.02
        anchor = (x0, y0)
        # Kjeden peker sørvestover ut i havet, men ikke lenger enn ca. 0.30
        ex = max(0.05, x0 - float(rng.uniform(0.22, 0.30)))
        end = (ex, lof_y + float(rng.uniform(0.0, 0.05)))
        chain, island_cuts = lofoten_chain(rng, nz, xn, yn, asp, anchor, end)
        L["island_cuts"] = island_cuts
        cont = np.maximum(cont, chain * 0.9)
    # Fjellkjede som følger vestkysten, slynget
    base_coast = fx(np.clip(wy, 0, 1))
    spine_x = (np.maximum(base_coast, 0.08) + 0.19
               + 0.05 * nz.fbm(np.zeros_like(yn) + 3.3, yn * 2.5, 3))
    spine = np.exp(-((wx - spine_x) / np.where(wx < spine_x, 0.08, 0.22)) ** 2)
    ridge = nz.ridged(xn * 6, yn * 6 * asp, 6)
    # Alpine tinder bare i nord (Nordland-typen). Ellers et avsleppet fjellplatå.
    alp = smoothstep(0.44, 0.24, wy)
    edge_n = nz.fbm(xn * 5 + 1270, yn * 5 * asp, 4)  # uregelmessig platåkant
    # Vest: bratt stigning fra fjordene opp til platået
    west_d = (spine_x - wx) / 0.12 + 0.30 * edge_n
    west_belt = 1 - smoothstep(0.45, 1.15, west_d)
    # Øst: slak, gradvis senkning ned mot Flatbygdene over lang avstand
    east_d = np.clip((wx - spine_x - 0.03) / 0.30 + 0.12 * edge_n, 0, 1)
    east_belt = (1 - east_d) ** 1.7  # slak skråning som flater ut mot lavlandet
    belt = np.where(wx < spine_x, west_belt, np.clip(east_belt, 0, 1))
    domes = (0.5 + 0.5 * nz.fbm(xn * 7 + 1200, yn * 7 * asp, 4, gain=0.45)) ** 2   # avslepne topper
    roll = nz.fbm(xn * 3.5 + 1250, yn * 3.5 * asp, 3)                               # store bølger i platået
    plateau = belt * (0.24 + 0.10 * domes + 0.05 * roll)
    alpine = 0.55 * spine * (0.35 + 0.65 * ridge)
    mountains = alp * alpine + (1 - alp) * plateau
    detail = nz.fbm(xn * 10 + 100, yn * 10 * asp, 5)
    # Vest for kjeden faller landet bratt mot havet, øst for kjeden flater det ut
    east = smoothstep(0.0, 0.25, wx - spine_x)
    h = (0.18 * cont
         + mountains * smoothstep(-0.05, 0.25, cont)
         + 0.10 * detail * (1 - 0.55 * east)
         + 0.03
         - 0.05 * smoothstep(0.55, 1.0, xn))  # svakt fall østover: elvene renner ut over grensen
    if chain is not None:
        # Lofotveggen: bratte tinder rett opp av havet
        h = h + 0.50 * smoothstep(0.0, 0.7, chain) * (0.30 + 0.70 * ridge)
    h = np.where(cont < 0, h + cont * 0.6, h)
    h = h - 0.06
    # Normaliser slik at høyeste topp ~ 1.0 (2000 moh)
    h = np.where(h > 0, h / np.percentile(h[h > 0], 99.9), h * 2.0)
    h = np.where(h > 0, np.maximum(h, 0) ** 1.35, h)  # mer lavland, færre platåer
    h = np.clip(h, -0.6, 1.05)
    skj_mask = np.zeros_like(h, dtype=bool)
    if "skjærgård" in features:
        # Tusenvis av holmer og skjær på en strandflate langs en del av vestkysten
        s0 = float(rng.uniform(0.30, 0.62))
        span = smoothstep(s0 - 0.04, s0, yn) * (1 - smoothstep(s0 + 0.28, s0 + 0.32, yn))
        off = np.clip(-cont / 0.35, 0, 1)  # 0 ved kysten, 1 et stykke ut
        islet = nz.fbm(xn * 55 + 1500, yn * 55 * asp, 4) + 0.15 * nz.fbm(xn * 120 + 1550, yn * 120 * asp, 2)
        thr = -0.06 + 0.60 * off ** 0.8
        band = (cont < 0) & (off < 1) & (span > 0.3)
        skj_mask = band & (islet > thr)
        h = np.where(skj_mask, 0.012 + 0.035 * smoothstep(thr, thr + 0.35, islet), h)
        # Strandflate: grunt vann som gradvis blir dypere utover
        shelf = -0.03 - 0.25 * off
        w = span * (1 - smoothstep(0.7, 1.0, off))
        h = np.where((cont < 0) & ~skj_mask, np.maximum(h, h * (1 - w) + shelf * w), h)
    L["height_initial"] = h.copy()
    # Riksgrense i øst og sør: utenfor er nabolandet (ikke spillbart)
    border_x = 0.87 + 0.035 * nz.fbm(yn * 4 + 61, np.zeros_like(yn) + 0.2, 4)
    border_y = 0.92 + 0.03 * nz.fbm(xn * 4 + 71, np.zeros_like(xn) + 0.4, 4)
    playable = (xn < border_x) & (yn < border_y)

    # ---- 2. Klima (første runde, styrer erosjonen) -------------------------
    log("2/10 klima")
    ocean = ocean_mask(h)
    precip, maritime, tw, ts = climate(h, ocean, yn)

    # ---- 3. Erosjon: istid + elver -----------------------------------------
    log("3/10 erosjon (isbreer og elver)")
    for it in range(erosion_iters):
        ocean = ocean_mask(h)
        F = priority_flood(h, ocean)
        rec, slope = d8(F, ocean)
        land = ~ocean
        # Breis: snø samles der det er høyt og vått under istiden (ca. 8 °C kaldere)
        ice_src = np.where(land, precip * smoothstep(-4, 2, -(ts - 8.0) + 6), 0)
        A_ice = accumulate(F, rec, ice_src)
        glacial = 0.022 * np.sqrt(A_ice) * np.minimum(slope, 0.08)
        glacial = ndimage.gaussian_filter(glacial, 1.6) * 1.6  # U-form: bred bunn
        # Elver: stream power E = K * A^0.5 * S
        A_w = accumulate(F, rec, np.where(land, precip, 0))
        fluvial = 0.004 * np.sqrt(A_w) * np.minimum(slope, 0.1)
        E = np.where(land, glacial + fluvial, 0)
        # Isbreer kan grave under havnivå (fjorder), elver kan ikke
        floor = np.where(glacial > fluvial, -0.35, 0.002)
        h = np.where(land, np.maximum(h - E, np.minimum(h, floor)), h)
        # Litt skredglatting av for bratte sider
        if it % 3 == 2:
            sm = ndimage.uniform_filter(h, 3)
            steep = np.abs(h - sm) > 0.05
            h = np.where(steep & land, 0.7 * h + 0.3 * sm, h)
    # ---- 3b. Fjorder: isbreer som rant vestover graver dalene under havnivå --
    log("3b fjorder")
    ocean = ocean_mask(h)
    land = ~ocean
    F = priority_flood(h, ocean)
    rec, slope = d8(F, ocean)
    west = drains_west(rec, spine_x, W)
    ice_src = np.where(land, precip * smoothstep(0.15, 0.5, h), 0)
    A_ice = accumulate(F, rec, ice_src)
    dist_coast = ndimage.distance_transform_edt(land)
    wl = west & land
    thr = np.percentile(A_ice[wl], 92)
    path = wl & (A_ice > thr)
    strength = np.where(path, 0.35 + 0.65 * smoothstep(thr, thr * 10, A_ice), 0)
    carve = 0.55 * strength * (1 - smoothstep(30, 80, dist_coast))
    carve = ndimage.grey_dilation(carve, size=(3, 3))
    carve = ndimage.gaussian_filter(carve, 0.7)  # U-form
    h = h - carve
    # Fjordsidene: bratte lier rett ned i sjøen
    L["fjord_carve"] = carve
    # ---- 3c. Spesialformasjoner i innlandet ---------------------------------
    sx = spine_x
    # Fjellplatået: isen har skurt ut små forsenkninger -> mange småvann
    plat_mask = (1 - alp) * smoothstep(0.4, 0.8, belt) * (h > 0.3)
    pits = smoothstep(0.20, 0.50, nz.fbm(xn * 28 + 1800, yn * 28 * asp, 3))
    h = h - 0.02 * pits * plat_mask
    if "høyfjellsvidde" in features:
        # Stor, flat høyslette øst for hovedkjeden med mange små vann
        vx = float(np.median(sx)) + float(rng.uniform(0.05, 0.10))
        vy = float(rng.uniform(0.45, 0.70))
        r = np.sqrt(((xn - vx) / 0.11) ** 2 + ((yn - vy) / 0.12) ** 2) \
            + 0.25 * nz.fbm(xn * 6 + 1600, yn * 6 * asp, 3)
        m = 1 - smoothstep(0.30, 1.30, r)
        plat = 0.56 + 0.04 * nz.fbm(xn * 3 + 1650, yn * 3 * asp, 2)
        bumps = 0.012 * nz.fbm(xn * 60 + 1700, yn * 60 * asp, 3)
        land_now = ~ocean_mask(h)
        h = np.where(land_now, h * (1 - m) + (plat + bumps) * m, h)
        L["vidde"] = m > 0.5
    if "store innsjøer" in features:
        # 1–3 lange, smale innsjøer i Flatbygdene (som Mjøsa)
        for _ in range(int(rng.integers(1, 4))):
            lo = float(np.median(sx)) + 0.14
            cx_ = float(rng.uniform(lo, max(lo + 0.02, 0.70)))
            cy_ = float(rng.uniform(0.32, 0.80))
            Ll = float(rng.uniform(0.08, 0.15))
            ww = float(rng.uniform(0.020, 0.032))
            ang = float(rng.uniform(-0.5, 0.5))
            dx, dy = xn - cx_, (yn - cy_) * asp
            along = dx * np.sin(ang) + dy * np.cos(ang)
            across = dx * np.cos(ang) - dy * np.sin(ang)
            bowl = np.exp(-(along / Ll) ** 2 - (across / ww) ** 2)
            h = h - 0.12 * bowl
    L["height"] = h

    # ---- 4. Vann -----------------------------------------------------------
    log("4/10 vann")
    ocean = ocean_mask(h)
    land = ~ocean
    precip, maritime, tw, ts = climate(h, ocean, yn)
    F = priority_flood(h, ocean)
    lake_depth = np.where(land, F - h, 0)
    lakes = land & (lake_depth > 0.004)
    lakes = ndimage.binary_opening(lakes, iterations=1)
    lab, n = ndimage.label(lakes)
    if n:
        sizes = ndimage.sum(lakes, lab, range(1, n + 1))
        lakes = np.isin(lab, np.nonzero(sizes >= 6)[0] + 1)
    rec, slope_f = d8(F, ocean)
    A = accumulate(F, rec, np.where(land, precip, 0))
    river = land & ~lakes & (A > 40)
    gy, gx = np.gradient(np.where(ocean, 0, h))
    slope = np.hypot(gx, gy) * H_SCALE_M / 1000.0  # m per m (ca.)
    depth = np.where(ocean, -h, 0)

    # ---- 5. Klima og sesong ------------------------------------------------
    log("5/10 klima og sesong")
    grow_days, frost_months = season_stats(tw, ts)
    snow = np.where(land, (0.35 + 0.65 * precip) * (frost_months / 12.0) ** 1.3, 0)
    snow = snow / max(np.percentile(snow[land], 99), 1e-6)
    elev_m = np.maximum(h, 0) * H_SCALE_M

    # ---- 6. Jordsmonn ------------------------------------------------------
    log("6/10 jordsmonn")
    flat = 1 - smoothstep(0.02, 0.18, slope)
    river_str = np.clip(np.log1p(A) / np.log1p(A.max()), 0, 1)
    alluvium = ndimage.gaussian_filter((river | lakes) * river_str * flat, 2.5)
    alluvium = np.clip(alluvium / max(alluvium.max(), 1e-6) * 1.6, 0, 1)
    # Marin grense: hav dekket lavlandet etter istiden -> leire
    marine_limit = 0.10 + 0.04 * nz.fbm(xn * 4, yn * 4 * asp + 30, 3)
    clay = land & (h < marine_limit) & (flat > 0.5)
    clay = ndimage.gaussian_filter(clay.astype(float), 1.5)
    soil_depth = flat * (1 - smoothstep(0.35, 0.8, h)) * (0.5 + 0.5 * nz.fbm(xn * 18, yn * 18 * asp + 70, 3) + 0.25)
    wet = precip * (1 - river_str) * flat
    bog = land & ~lakes & (flat > 0.85) & (wet > 0.35) & (h > 0.03) & (h < 0.45) \
        & (nz.fbm(xn * 14 + 200, yn * 14 * asp, 3) > 0.0)
    bog = ndimage.binary_opening(bog)
    fertility = np.clip(0.45 * soil_depth + 0.45 * alluvium + 0.35 * clay, 0, 1)
    fertility = np.where(bog, 0.15, fertility)
    fertility = np.where(land & ~lakes, fertility, 0)
    bare_rock = land & ((slope > 0.35) | (soil_depth < 0.08))

    # ---- 7. Vegetasjon -----------------------------------------------------
    log("7/10 vegetasjon")
    # Biomer: 0 hav, 1 innsjø, 2 isbre, 3 snaufjell, 4 fjellbjørk, 5 barskog,
    #         6 blandingsskog/løv, 7 myr, 8 eng/kulturmark, 9 bart berg, 10 strand
    biome = np.zeros(h.shape, dtype=np.int8)
    biome[land] = 8
    biome[land & (ts >= 11.5)] = 6
    biome[land & (ts < 13.0) & (ts >= 10.0)] = 5
    biome[land & (ts < 10.0)] = 4
    biome[land & (ts < 8.0)] = 3
    biome[land & (ts < 5.5) & (precip > 0.5)] = 2
    forest_noise = nz.fbm(xn * 20 + 300, yn * 20 * asp, 4)
    meadow = land & (fertility > 0.55) & (forest_noise < -0.05) & (ts > 10)
    biome[meadow] = 8
    biome[bare_rock & (biome >= 4) & (slope > 0.5)] = 9
    biome[bog] = 7
    beach = land & ndimage.binary_dilation(ocean, iterations=1) & (h < 0.02)
    biome[beach] = 10
    biome[lakes] = 1
    biome[ocean] = 0
    forest = np.isin(biome, [4, 5, 6])
    forest_density = np.where(forest, np.clip(0.55 + 0.45 * forest_noise + 0.3 * soil_depth, 0, 1), 0)
    forest_density = np.where(biome == 4, forest_density * 0.5, forest_density)

    # ---- 8. Geologi --------------------------------------------------------
    log("8/10 geologi")
    rock_names = ["gneis", "granitt", "skifer", "grønnstein", "kalkstein", "sandstein"]
    rock_p = np.array([0.34, 0.20, 0.20, 0.12, 0.07, 0.07])
    nprov = 46
    px = rng.uniform(0, W, nprov)
    py = rng.uniform(0, H, nprov)
    ptype = rng.choice(len(rock_names), nprov, p=rock_p)
    gx_w = xs + 18 * nz.fbm(xn * 5 + 400, yn * 5 * asp, 3)
    gy_w = ys + 18 * nz.fbm(xn * 5 + 500, yn * 5 * asp, 3)
    dist = (gx_w[..., None] - px) ** 2 + (gy_w[..., None] - py) ** 2
    geology = ptype[np.argmin(dist, axis=2)]

    def blobs(freq, off, thresh):
        n = nz.fbm(xn * freq + off, yn * freq * asp + off * 0.5, 4)
        return smoothstep(thresh, thresh + 0.15, n)

    onland = land & ~lakes
    ore = {}
    ore["jern (myrmalm)"] = np.where(bog, blobs(16, 600, 0.05), 0)
    ore["kobber"] = np.where(onland & (geology == 3), blobs(12, 700, 0.15), 0)
    ore["kleberstein"] = np.where(onland & np.isin(geology, [2, 3]), blobs(14, 800, 0.25), 0)
    ore["skifer (takstein)"] = np.where(onland & (geology == 2) & (slope > 0.1), blobs(10, 900, 0.05), 0)
    ore["kalk"] = np.where(onland & (geology == 4), blobs(8, 950, -0.1), 0)
    stone = np.where(onland, np.clip((1 - soil_depth) * np.isin(geology, [0, 1]) * 0.8 + 0.2 * (slope > 0.15), 0, 1), 0)
    # Kalk gir litt bedre jord
    fertility = np.clip(fertility + 0.15 * (geology == 4) * onland * (fertility > 0.1), 0, 1)

    # ---- 9. Fiske, vilt, vannkraft ----------------------------------------
    log("9/10 fiske, vilt, vannkraft")
    fish, fish_features, fish_layers = make_fish(rng, ocean & playable, land, depth, yn, L["fjord_carve"], river & playable, A, chain)
    reindeer = np.where(np.isin(biome, [3, 4]), smoothstep(0.1, 0.4, 1 - slope) * blobs(5, 1100, -0.3), 0)
    elk = np.where(np.isin(biome, [5, 6, 7]), (0.5 + 0.5 * blobs(6, 1200, -0.2)) *
                   (ndimage.gaussian_filter((bog | lakes | river).astype(float), 3) > 0.05), 0)
    # Vannkraft: vannføring * fall over noen ruter nedstrøms
    drop = np.zeros(h.size)
    Fr = F.ravel()
    cur = np.arange(h.size)
    for _ in range(8):
        nxt = np.where(rec[cur] >= 0, rec[cur], cur)
        cur = nxt
    drop = np.maximum(Fr - Fr[cur], 0).reshape(h.shape) * H_SCALE_M
    stream = land & ~lakes & (A > 12)  # også bekker som stuper ned fjordsidene
    hydro = np.where(stream, np.sqrt(A) * drop, 0)
    hydro = np.clip(hydro / max(np.percentile(hydro[stream], 98), 1e-6), 0, 1) if stream.any() else hydro
    peat = np.where(bog, 1.0, 0)

    # ---- 10. Regioner og startsteder ---------------------------------------
    log("10/10 regioner og startsteder")
    # Regionene følger vannskillet: hvor renner vannet ut?
    region = np.zeros(h.shape, dtype=np.int8)  # 0 hav, 1 Fjordlandet, 2 Flatbygdene, 3 Nordkysten
    west = drains_west(rec, spine_x, W)
    region[land] = np.where(west[land], 1, 2)
    region[land & (yn < 0.24 + 0.05 * nz.fbm(xn * 4 + 1300, yn * 0 + 0.5, 3))] = 3
    region = np.where(land, ndimage.median_filter(region, 9), 0).astype(np.int8)
    # Flatbygdene skal ikke ha kyst: kystnære ruter går til nabo-regionen
    coastal = ndimage.binary_dilation(ocean, iterations=6)
    fix = (region == 2) & coastal
    region[fix] = np.where(yn[fix] < 0.35, 3, 1)
    if chain is not None:
        region[land & (chain > -0.15)] = 3 if lof_y < 0.36 else 1
    region[land & ~playable] = 4

    farmable = np.where(onland & (slope < 0.25), fertility * smoothstep(60, 140, grow_days), 0)
    k = 7
    near = lambda a: ndimage.uniform_filter(a.astype(float), 2 * k + 1)
    water_near = near(lakes | river | (ocean & ~ndimage.binary_erosion(ocean, iterations=2)))
    score = (1.4 * near(farmable) + 0.6 * near(forest_density) +
             0.5 * np.minimum(water_near * 4, 1) + 0.3 * near(stone))
    ok = (onland & playable & (slope < 0.2) & (near(farmable) > 0.08) & (near(forest_density) > 0.1)
          & (water_near > 0.02) & (near(stone) > 0.03))
    score = np.where(ok, score, -1)
    # Spillbarhet: minst to startsteder i hver region, så de beste ellers
    starts = []
    s = score.copy()
    rr, cc = np.ogrid[:H, :W]
    plan = [1, 2, 3, 1, 2, 3, 0, 0]
    for want in plan:
        cand = s if want == 0 else np.where(region == want, s, -1)
        i = np.argmax(cand)
        if cand.flat[i] <= 0:
            continue
        r, c = divmod(i, W)
        starts.append({"x": int(c), "y": int(r), "score": round(float(s.flat[i]), 3),
                       "region": REGION_NAMES[region[r, c]]})
        s[(rr - r) ** 2 + (cc - c) ** 2 < 40 ** 2] = -1

    L.update(dict(ocean=ocean, land=land, lakes=lakes, river=river, flow=A, depth=depth,
                  slope=slope, elev_m=elev_m, precip=precip, maritime=maritime,
                  t_winter=tw, t_summer=ts, grow_days=grow_days, frost_months=frost_months,
                  snow=snow, fertility=fertility, farmable=farmable, bog=bog, biome=biome,
                  forest_density=forest_density, geology=geology, rock_names=rock_names,
                  ore=ore, stone=stone, fish=fish, fish_features=fish_features,
                  fish_layers=fish_layers, playable=playable, reindeer=reindeer, elk=elk, hydro=hydro,
                  peat=peat, region=region, starts=starts, seed=seed, shape=shape,
                  lofoten=lofoten, features=features))

    pland = land & playable
    land_n = pland.sum()
    flat_coast = int(((region == 2) & ndimage.binary_dilation(ocean)).sum())
    stats = {
        "seed": seed, "grunnform": shape, "lofoten": lofoten, "spesialformer": features, "størrelse": [W, H], "sekunder": round(time.time() - t0, 1),
        "landandel_innenfor_grensen": round(float(land_n / playable.sum()), 3),
        "flatbygdene_kystruter": flat_coast,
        "fiskebanker": [f for f in fish_features if f["type"] == "fiskebank"],
        "gyteplasser_skrei": [f for f in fish_features if f["type"] == "gyteplass (skrei)"],
        "høyeste_topp_moh": int(elev_m.max()),
        "innsjøer_ruter": int(lakes.sum()), "elveruter": int(river.sum()),
        "regioner_andel_av_land": {nm: round(float((region == i).sum() / land_n), 3)
                                   for i, nm in [(1, "Fjordlandet"), (2, "Flatbygdene"), (3, "Nordkysten")]},
        "startsteder": starts,
    }
    L["stats"] = stats
    log(f"ferdig på {stats['sekunder']} s")
    return L


# --------------------------------------------------------------------------
# Visning
# --------------------------------------------------------------------------
BIOME_COL = {
    0: (38, 70, 108), 1: (70, 120, 160), 2: (235, 240, 245), 3: (150, 146, 120),
    4: (120, 140, 80), 5: (46, 82, 50), 6: (72, 112, 58), 7: (130, 120, 80),
    8: (150, 160, 95), 9: (120, 116, 112), 10: (200, 190, 150),
}
BIOME_NAMES = {0: "hav", 1: "innsjø", 2: "isbre", 3: "snaufjell", 4: "fjellbjørk",
               5: "barskog", 6: "løv-/blandingsskog", 7: "myr", 8: "eng/kulturmark",
               9: "bart berg", 10: "strand"}


def hillshade(h, az=315, alt=40, z=60):
    gy, gx = np.gradient(h * z)
    slope = np.pi / 2 - np.arctan(np.hypot(gx, gy))
    aspect = np.arctan2(-gx, gy)
    azr, altr = np.radians(az), np.radians(alt)
    hs = np.sin(altr) * np.sin(slope) + np.cos(altr) * np.cos(slope) * np.cos(azr - aspect)
    return np.clip(hs, 0, 1)


def render_terrain(L):
    h, ocean = L["height"], L["ocean"]
    rgb = np.zeros(h.shape + (3,))
    for b, col in BIOME_COL.items():
        rgb[L["biome"] == b] = np.array(col) / 255.0
    # Havdybde
    d = np.clip(L["depth"] / 0.5, 0, 1)[..., None]
    sea = np.array([60, 105, 150]) / 255 * (1 - d) + np.array([20, 40, 75]) / 255 * d
    rgb = np.where(ocean[..., None], sea, rgb)
    hs = hillshade(np.where(ocean, 0, h))[..., None]
    rgb = np.where(ocean[..., None], rgb, rgb * (0.45 + 0.75 * hs))
    # Elver med bredde etter vannføring
    A = L["flow"]
    riv = L["river"]
    wide = ndimage.binary_dilation(riv & (A > 2500))
    water = np.array([70, 125, 170]) / 255
    rgb[riv | (wide & ~ocean)] = water
    return np.clip(rgb, 0, 1)


def make_figures(L, outdir):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.colors import ListedColormap
    from matplotlib.patches import Patch

    os.makedirs(outdir, exist_ok=True)
    seed = L["seed"]
    terrain = render_terrain(L)
    ocean = L["ocean"]
    land = L["land"]
    base = hillshade(np.where(ocean, 0, L["height"]))
    gray = np.where(ocean, 0.25, 0.55 + 0.35 * base)
    gray = np.where(L["playable"], gray, gray * 0.45)

    def overlay(ax, data, cmap, title, vmin=None, vmax=None, mask=None, unit=""):
        ax.imshow(gray, cmap="gray", vmin=0, vmax=1)
        m = land if mask is None else mask
        im = ax.imshow(np.ma.masked_where(~m, data), cmap=cmap, vmin=vmin, vmax=vmax, alpha=0.85)
        ax.set_title(title, fontsize=11)
        ax.axis("off")
        cb = plt.colorbar(im, ax=ax, fraction=0.04, pad=0.01)
        cb.ax.tick_params(labelsize=7)
        if unit:
            cb.set_label(unit, fontsize=8)

    # ---- Hovedkart --------------------------------------------------------
    fig, ax = plt.subplots(figsize=(8, 10.5), dpi=110)
    ax.imshow(terrain)
    reg_names = {1: "Fjordlandet", 2: "Flatbygdene", 3: "Nordkysten"}
    region = L["region"]
    ax.contour(np.where(region == 4, 2, region), levels=[1.5, 2.5], colors="white", linewidths=0.8, alpha=0.6)
    out = ~L["playable"]
    ax.imshow(np.ma.masked_where(~out, np.ones_like(region)), cmap=ListedColormap(["black"]), alpha=0.45)
    ax.contour(L["playable"].astype(float), levels=[0.5], colors="#c0392b", linewidths=1.6, linestyles="--")
    ys_, xs_ = np.nonzero(out & land)
    if len(xs_):
        ax.text(L["height"].shape[1] - 8, L["height"].shape[0] - 10, "Nabolandet", color="white",
                fontsize=10, ha="right", style="italic")
    for i, nm in reg_names.items():
        ys_, xs_ = np.nonzero(region == i)
        if len(xs_) > 200:
            ax.text(np.median(xs_), np.median(ys_), nm, color="white", fontsize=12,
                    ha="center", weight="bold", alpha=0.85,
                    bbox=dict(facecolor="black", alpha=0.25, edgecolor="none", pad=2))
    for n, s in enumerate(L["starts"], 1):
        ax.plot(s["x"], s["y"], marker="*", color="gold", markersize=13, markeredgecolor="black")
        ax.text(s["x"] + 5, s["y"] - 5, str(n), color="gold", fontsize=9, weight="bold")
    extra = (["øykjede"] if L["lofoten"] else []) + L["features"]
    ax.set_title(f"Song Of The Soil – seed {seed}: {L['shape']}\n{', '.join(extra) or 'ingen spesialformer'}", fontsize=12)
    ax.axis("off")
    handles = [Patch(color=np.array(BIOME_COL[b]) / 255, label=BIOME_NAMES[b]) for b in BIOME_COL]
    handles.append(Patch(color="gold", label="foreslått startsted"))
    handles.append(Patch(facecolor="none", edgecolor="#c0392b", linestyle="--", label="riksgrense"))
    ax.legend(handles=handles, loc="lower left", fontsize=7, framealpha=0.85)
    fig.tight_layout()
    p_main = os.path.join(outdir, f"kart_seed{seed}.png")
    fig.savefig(p_main)
    plt.close(fig)

    # ---- Overlegg ---------------------------------------------------------
    fig, axs = plt.subplots(3, 4, figsize=(20, 19), dpi=80)
    axs = axs.ravel()
    overlay(axs[0], L["elev_m"], "terrain", "Høyde", 0, 2000, unit="moh")
    overlay(axs[1], L["slope"], "magma_r", "Helning", 0, 0.8)
    overlay(axs[2], L["precip"], "Blues", "Nedbør (vestavind)", 0, 1)
    overlay(axs[3], L["t_winter"], "coolwarm", "Vintertemperatur", -20, 5, unit="°C")
    overlay(axs[4], L["grow_days"], "YlGn", "Vekstsesong (dager > 5 °C)", 0, 200, unit="dager")
    overlay(axs[5], L["snow"], "Purples", "Snømengde", 0, 1)
    overlay(axs[6], L["fertility"], "YlOrBr", "Fruktbarhet (jordsmonn)", 0, 1)
    overlay(axs[7], L["farmable"], "Greens", "Dyrkbarhet (jord × sesong × helning)", 0, 1)
    overlay(axs[8], L["forest_density"], "Greens", "Skogtetthet (tømmer)", 0, 1)
    # Mineraler: sterkeste per rute
    ore = L["ore"]
    names = list(ore.keys())
    stack = np.stack([ore[n] for n in names])
    best = np.argmax(stack, axis=0)
    strength = stack.max(axis=0)
    cols = ["#b5532a", "#2fa38f", "#c9c3a6", "#5a6a8a", "#f2f2f2"]
    ax = axs[9]
    ax.imshow(gray, cmap="gray", vmin=0, vmax=1)
    ax.imshow(np.ma.masked_where(strength < 0.25, best), cmap=ListedColormap(cols),
              vmin=-0.5, vmax=len(names) - 0.5, interpolation="nearest")
    ax.set_title("Mineraler og stein", fontsize=11)
    ax.axis("off")
    ax.legend(handles=[Patch(color=c, label=n) for c, n in zip(cols, names)],
              loc="lower left", fontsize=8, framealpha=0.85)
    # Vilt
    ax = axs[10]
    ax.imshow(gray, cmap="gray", vmin=0, vmax=1)
    ax.imshow(np.ma.masked_where(L["reindeer"] < 0.2, L["reindeer"]), cmap="Oranges", vmin=0, vmax=1.2, alpha=0.8)
    ax.imshow(np.ma.masked_where(L["elk"] < 0.2, L["elk"]), cmap="RdPu", vmin=0, vmax=1.3, alpha=0.6)
    ax.set_title("Vilt: rein (oransje), elg (rosa)", fontsize=11)
    ax.axis("off")
    # Vannkraft
    ax = axs[11]
    ax.imshow(gray, cmap="gray", vmin=0, vmax=1)
    rv = L["river"] | L["lakes"]
    ax.imshow(np.ma.masked_where(~rv, np.ones_like(L["height"])), cmap=ListedColormap(["#5b8db8"]), alpha=0.7)
    hy = L["hydro"]
    ys_, xs_ = np.nonzero(hy > 0.35)
    ax.scatter(xs_, ys_, s=4 + 30 * hy[ys_, xs_], c="yellow", edgecolors="black", linewidths=0.3)
    ax.set_title("Vannkraft (fosser og stryk)", fontsize=11)
    ax.axis("off")
    fig.suptitle(f"Ressurs- og klimaoverlegg – seed {seed}", fontsize=16)
    fig.tight_layout()
    p_ov = os.path.join(outdir, f"overlegg_seed{seed}.png")
    fig.savefig(p_ov)
    plt.close(fig)

    # ---- Fiskekart --------------------------------------------------------
    FL = L["fish_layers"]
    fig, ax = plt.subplots(figsize=(8, 10.5), dpi=110)
    ax.imshow(gray, cmap="gray", vmin=0, vmax=1)
    sea = np.maximum.reduce([FL["kystfiske"], FL["fjordfiske"], FL["fiskebanker"], FL["skrei"]])
    im = ax.imshow(np.ma.masked_where(~ocean | (sea < 0.03), sea), cmap="YlGnBu", vmin=0, vmax=1, alpha=0.9)
    sal = FL["laks"]
    ax.imshow(np.ma.masked_where(sal < 0.05, sal), cmap=ListedColormap(["#ff6fa8"]), alpha=0.95)
    for f in L["fish_features"]:
        if f["type"] == "fiskebank":
            ax.add_patch(plt.Circle((f["x"], f["y"]), f["radius"], fill=False, ec="white", lw=1, ls=":"))
            ax.text(f["x"], f["y"], f"{int(f['kvalitet'] * 100)}", color="black", fontsize=7,
                    ha="center", va="center", weight="bold")
        else:
            ax.plot(f["x"], f["y"], marker="D", color="#e74c3c", markersize=8, markeredgecolor="white")
            ax.text(f["x"] + 5, f["y"] + 2, f"skrei {int(f['kvalitet'] * 100)}", color="white",
                    fontsize=7, weight="bold")
    ax.contour(L["playable"].astype(float), levels=[0.5], colors="#c0392b", linewidths=1.4, linestyles="--")
    ax.set_title(f"Fiskeressurser – seed {seed}", fontsize=13)
    ax.axis("off")
    cb = plt.colorbar(im, ax=ax, fraction=0.035, pad=0.01)
    cb.set_label("fiskeverdi", fontsize=8)
    ax.legend(handles=[
        Patch(facecolor="none", edgecolor="gray", linestyle=":", label="fiskebank (tall = kvalitet %)"),
        Patch(color="#e74c3c", label="gyteplass for skrei (vinter)"),
        Patch(color="#ff6fa8", label="lakseelv (munning)"),
        Patch(color="#7fcdbb", label="kyst- og fjordfiske"),
    ], loc="lower left", fontsize=8, framealpha=0.85)
    fig.tight_layout()
    p_fish = os.path.join(outdir, f"fiskekart_seed{seed}.png")
    fig.savefig(p_fish)
    plt.close(fig)
    return p_main, p_ov, p_fish


def make_variety(seeds, outdir, all_shapes=False):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    if all_shapes:
        # Én av hver grunnform, annenhver med øykjede
        jobs = [(seeds[i % len(seeds)] + i, nm, None) for i, nm in enumerate(SHAPES)]
    else:
        jobs = [(s, None, None) for s in seeds]
    cols = min(len(jobs), 3)
    rows = (len(jobs) + cols - 1) // cols
    fig, axs = plt.subplots(rows, cols, figsize=(4.6 * cols, 6.6 * rows), dpi=85)
    axs = np.atleast_1d(axs).ravel()
    for ax, (s, nm, lof) in zip(axs, jobs):
        L = generate(s, log=lambda *a: None, shape=nm, lofoten=lof)
        ax.imshow(render_terrain(L))
        ax.contour(L["playable"].astype(float), levels=[0.5], colors="#c0392b", linewidths=1, linestyles="--")
        extra = (["øykjede"] if L["lofoten"] else []) + L["features"]
        ax.set_title(f"{L['shape']} (seed {s})\n{', '.join(extra) or 'ingen spesialformer'}", fontsize=10)
        ax.axis("off")
    for ax in axs[len(jobs):]:
        ax.axis("off")
    fig.suptitle("Grunnformer" if all_shapes else "Variasjon mellom seeds", fontsize=15)
    fig.tight_layout()
    p = os.path.join(outdir, "variasjon.png")
    fig.savefig(p)
    plt.close(fig)
    return p


def main():
    ap = argparse.ArgumentParser(description="Song Of The Soil – kontinentgenerator (prototype)")
    ap.add_argument("--seed", type=int, default=42)
    ap.add_argument("--out", default="ut")
    ap.add_argument("--variety", type=int, nargs="*", help="ekstra seeds til sammenligningsbilde")
    ap.add_argument("--shape", choices=list(SHAPES), help="tving en grunnform (ellers valgt av seed)")
    ap.add_argument("--lofoten", choices=["auto", "ja", "nei"], default="auto", help="øykjede av Lofoten-typen")
    ap.add_argument("--shapes-sheet", action="store_true", help="lag oversiktsbilde av alle grunnformer")
    ap.add_argument("--features", default="auto",
                    help="spesialformer: auto, ingen, alle, eller kommaliste (" + ", ".join(FEATURES) + ")")
    a = ap.parse_args()
    lof = {"auto": None, "ja": True, "nei": False}[a.lofoten]
    feats = {"auto": None, "ingen": [], "alle": list(FEATURES)}.get(
        a.features, [f.strip() for f in a.features.split(",") if f.strip()])
    L = generate(a.seed, shape=a.shape, lofoten=lof, features=feats)
    paths = make_figures(L, a.out)
    with open(os.path.join(a.out, f"stats_seed{a.seed}.json"), "w", encoding="utf-8") as f:
        json.dump(L["stats"], f, ensure_ascii=False, indent=2)
    print(json.dumps(L["stats"], ensure_ascii=False, indent=2))
    if a.variety:
        paths += (make_variety(a.variety, a.out),)
    if a.shapes_sheet:
        paths += (make_variety([a.seed], a.out, all_shapes=True),)
    print("\n".join(paths))


if __name__ == "__main__":
    main()
