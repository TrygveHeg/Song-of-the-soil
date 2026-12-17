"""Hair, beards, clothes and headwear (Rumours PORTRAIT.md 5.3; phase 1c), as data.

Every piece is a shell over the bust's skin: a *field* over the skin that is
above 0 where the piece lies (its edge is where the field is 0, so the edge is
a smooth line, not the skin's faces), a *lift* off the skin along its normal,
and maybe a *shift* (a hanging tip, a beard's fall). Some have *extras*:
shapes of their own (a hat's brim, a braid, buttons, a ruff). Pure Python:
tools/blender/portrait_wear.py builds the meshes, one .glb a piece, and they
follow the head's shape keys with the nearest point of skin.

All lengths are metres in Blender space (z up, the face towards -y), measured
from the base man's landmarks (makehuman.Landmarks), so a piece fits the
bust it is built for.
"""
from __future__ import annotations

import math
from dataclasses import dataclass, field
from typing import Callable

from tools.portrait.makehuman import Landmarks

Vec = tuple[float, float, float]


def _clamp(v: float, lo: float = 0.0, hi: float = 1.0) -> float:
    return max(lo, min(hi, v))


def _smooth(t: float) -> float:
    t = _clamp(t)
    return t * t * (3.0 - 2.0 * t)


def _ellipse(v: Vec, c: Vec, r: Vec) -> float:
    """Above 0 inside the ellipsoid, about metres from its edge."""
    d = math.sqrt(sum(((a - b) / s) ** 2 for a, b, s in zip(v, c, r)))
    return (1.0 - d) * min(r)


def _lattice(i: int, j: int, k: int) -> float:
    h = (i * 73856093) ^ (j * 19349663) ^ (k * 83492791)
    h = (h ^ (h >> 13)) * 1274126177
    return ((h ^ (h >> 16)) & 0xFFFFFF) / float(0xFFFFFF)


def noise(v: Vec, size: float) -> float:
    """Smooth value noise in -1..1, features about `size` metres across;
    fixed, so every build of a piece is the same."""
    p = [c / size for c in v]
    i = [math.floor(c) for c in p]
    f = [_smooth(c - n) for c, n in zip(p, i)]
    out = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = ((f[0] if dx else 1 - f[0]) * (f[1] if dy else 1 - f[1])
                     * (f[2] if dz else 1 - f[2]))
                out += w * _lattice(i[0] + dx, i[1] + dy, i[2] + dz)
    return out * 2.0 - 1.0


@dataclass
class Piece:
    name: str
    part: str                      # hair, beard, clothes, headwear
    material: str                  # the material its faces carry
    field: Callable[[Vec, Landmarks], float]
    lift: Callable[[Vec, Landmarks], float]
    shift: Callable[[Vec, Landmarks], Vec] | None = None
    #: extras: (kind, params) for the Blender side: "lumps", "hat", "ring"
    extras: list[tuple[str, dict]] = field(default_factory=list)
    #: how much of the lift is kept at the edge (hair thins out to the skin)
    edge_lift: float = 1.0
    #: hair: the way the strands lie, a direction at a point (laid onto the
    #: skin by the Blender side); None for clothes
    flow: Callable[[Vec, Landmarks], Vec] | None = None


# -- hair ------------------------------------------------------------------

def hair_line(y: float, L: Landmarks, drop: float = 0.0) -> float:
    """The height of the hairline over the skin at depth y: higher at the
    front (the forehead), level at the temples."""
    return L.eye_z + 0.032 - drop + 0.25 * max(0.0, L.eye_y + 0.03 - y)


def _temple_front(z: float, L: Landmarks) -> float:
    """How far forward the side hair reaches at height z: to the temple's
    corner up high, to a finger's width before the ear where it ends."""
    t = _smooth((z - (L.eye_z - 0.012)) / 0.05)
    return (L.ear[1] - 0.022) + t * ((L.eye_y + 0.045) - (L.ear[1] - 0.022))


def _ear_clear(v: Vec, L: Landmarks, margin: float = 0.002) -> float:
    """Above 0 outside the ear and a margin round it (on the sides)."""
    x, y, z = v
    d = math.hypot((y - L.ear[1] - 0.003) / 0.014, (z - L.ear[2] - 0.004) / 0.03)
    return 1.0 if abs(x) < 0.05 else (d - 1.0) * 0.02 - margin


def _cap(v: Vec, L: Landmarks, drop=0.0, nape=0.07, ears=True) -> float:
    """Hair on the skull: over the hairline at the front, down the temple
    to the top of the ear, round behind the ear to the nape."""
    x, y, z = v
    # the hairline rises a little into each corner of the forehead
    front = _smooth((L.eye_y + 0.04 - y) / 0.02)
    corner = 0.008 * front * _smooth((abs(x) - 0.015) / 0.025)
    top = z - hair_line(y, L, drop) - corner
    temple = min(z - (L.eye_z - 0.012), y - _temple_front(z, L), abs(x) - 0.035)
    behind = min(y - (L.ear[1] + 0.012), z - (L.eye_z - nape))
    f = max(top, temple, behind)
    if ears:                       # the ears stay bare
        f = min(f, _ear_clear(v, L))
    return f


def _rough(fn, amp: float = 0.004, size: float = 0.011):
    """A field whose edge wanders `amp` either way, in tufts `size` across,
    and half as much again in slow waves: a hairline is never a drawn line."""
    return lambda v, L: fn(v, L) + amp * (noise(v, size) + 0.8 * noise((v[0] + 1.3, v[1], v[2]), 0.03))


def _over_line(v: Vec, L: Landmarks, rise: float = 0.05) -> float:
    """0 at the hairline's height, 1 `rise` above it: where hair gains its
    volume over the skull."""
    return _smooth((v[2] - hair_line(v[1], L)) / rise)


def _clumps(v: Vec, amount: float = 0.3, size: float = 0.016) -> float:
    """1 give or take `amount`: hair lies in locks, not as a smooth cap."""
    return 1.0 + amount * noise((v[0] + 3.1, v[1], v[2]), size)


def _cropped_lift(v: Vec, L: Landmarks) -> float:
    return (0.003 + 0.009 * _over_line(v, L)) * _clumps(v, 0.3)


def _fringe(v: Vec, L: Landmarks, depth: float) -> float:
    """Hair combed down onto the forehead, `depth` below the hairline at the
    middle, less towards the temples, its ends in uneven locks."""
    x, y, z = v
    front = _smooth((L.eye_y + 0.035 - y) / 0.02)
    reach = depth * front * (1 - _smooth((abs(x) - 0.02) / 0.035))
    return z - (hair_line(y, L) - reach) + 0.006 * noise((x, 0.0, 0.0), 0.007) * front


def _half_long(v: Vec, L: Landmarks) -> float:
    x, y, z = v
    sides = min(y - (L.eye_y + 0.075), z - (L.eye_z - 0.05))   # over the ears
    return max(_cap(v, L, drop=0.008, nape=0.15, ears=False), sides, _fringe(v, L, 0.032))


def _half_long_lift(v: Vec, L: Landmarks) -> float:
    hang = _smooth((L.eye_z - v[2]) / 0.12)          # fuller where it hangs
    return (0.005 + 0.013 * _over_line(v, L) + 0.009 * hang) * _clumps(v, 0.25, 0.022)


def _parted_lift(v: Vec, L: Landmarks) -> float:
    x, y, z = v
    top = _smooth((z - (L.eye_z + 0.06)) / 0.03)
    groove = max(0.0, 1.0 - abs(x - 0.022) / 0.005) * top
    swept = 0.006 * _smooth((0.02 - x) / 0.06) * top      # the hair combed over
    return (0.003 + 0.009 * _over_line(v, L) + swept - 0.0045 * groove) * _clumps(v, 0.25)


def _woman(v: Vec, L: Landmarks) -> float:
    """Combed back from a middle parting, over the tops of the ears, to the
    knot or the braids at the back."""
    x, y, z = v
    over_ears = min(z - (L.eye_z - 0.005), y - (L.eye_y + 0.06))
    return max(_cap(v, L, drop=0.002, nape=0.09), over_ears)


def _woman_lift(v: Vec, L: Landmarks) -> float:
    x, y, z = v
    parting = max(0.0, 1.0 - abs(x) / 0.006) * _smooth((L.eye_y + 0.09 - y) / 0.04)
    # fuller over the temples and ears, where it is drawn back loosely
    sides = _smooth((abs(x) - 0.045) / 0.025) * (1 - _smooth((z - (L.eye_z + 0.06)) / 0.03))
    return (0.003 + 0.007 * _over_line(v, L) + 0.008 * sides - 0.004 * parting) * _clumps(v, 0.2)


def _from_whorl(v: Vec, L: Landmarks) -> Vec:
    """Out from the crown's whorl and down: how a man's short hair lies."""
    x, y, z = v
    return (x, y - 0.02, z - L.crown_z - 0.03)


def _from_side_parting(v: Vec, L: Landmarks) -> Vec:
    x, y, z = v
    side = 1.0 if x > 0.022 else -1.0
    return (side, 0.25, -0.35)


def _back_from_middle(v: Vec, L: Landmarks) -> Vec:
    x, y, z = v
    return (0.6 * (1.0 if x >= 0 else -1.0), 1.0, -0.4)


def _down(v: Vec, L: Landmarks) -> Vec:
    return (0.0, -0.15, -1.0)


def recede_pattern(v: Vec, L: Landmarks) -> tuple[float, float]:
    """Per point of hair: (front, crown). A man whose hair recedes by r has
    lost the hair where front < r: from the front backwards, the temples
    first. The crown thins where crown < r. The sides, low before the ear and
    higher behind it, and the back of the head keep their hair (front over 1)."""
    x, y, z = v
    # how far over the skull from the forehead: the angle round its middle,
    # 0 at the front hairline, 1 at the back
    cy, cz = (L.eye_y + L.back_y) / 2, L.eye_z + 0.02
    angle = math.degrees(math.atan2(z - cz, cy - y))
    along = _clamp((angle - 10.0) / 170.0)
    temples = 0.15 * _smooth((abs(x) - 0.02) / 0.03)
    # the sides keep theirs in a horseshoe: up to the eyes' height before the
    # ear, rising to a hand over it behind
    keep_to = L.eye_z + 0.005 + 0.045 * _smooth((y - (L.ear[1] - 0.035)) / 0.05)
    sides = _smooth((abs(x) - 0.05) / 0.02) * (1 - _smooth((z - keep_to) / 0.02))
    back = _smooth(y / 0.02) * (1 - _smooth((z - (L.eye_z + 0.075)) / 0.02))
    keep = max(sides, back)
    front = (along - temples) * (1 - keep) + 1.2 * keep
    crown = math.dist((x, y, z), (0.0, 0.0, L.crown_z)) / 0.07
    return front, crown


# -- beards -----------------------------------------------------------------

def _cheek_line(y: float, L: Landmarks) -> float:
    """The beard's upper edge on the cheek: from under the ear to over the
    mouth's corner."""
    t = _clamp((y - L.ear[1]) / (L.nose[1] + 0.03 - L.ear[1]))
    return (L.eye_z - 0.03) + t * ((L.mouth_z + 0.012) - (L.eye_z - 0.03))


def _lips(v: Vec, L: Landmarks) -> float:
    return _ellipse((v[0], 0.0, v[2]), (0.0, 0.0, L.mouth_z), (0.027, 1.0, 0.0105))


def _jaw_beard(v: Vec, L: Landmarks) -> float:
    x, y, z = v
    return min(_cheek_line(y, L) - z, z - (L.chin_z - 0.04), (L.ear[1] + 0.006) - y, -_lips(v, L))


def _moustache(v: Vec, L: Landmarks) -> float:
    x, y, z = v
    lip = _ellipse((x, 0.0, z), (0.0, 0.0, L.mouth_z + 0.0115), (0.036, 1.0, 0.0105))
    return min(lip, -_lips(v, L), L.nose[1] + 0.035 - y)


def _sideburns(v: Vec, L: Landmarks) -> float:
    """Down from the temple in front of the ear, along the back of the
    cheek to the jaw's corner."""
    x, y, z = v
    width = 0.021 - 0.1 * max(0.0, L.eye_z - 0.04 - z)
    strip = width - abs(y - (L.ear[1] - 0.02 - 0.25 * max(0.0, L.eye_z - 0.03 - z)))
    return min(_jaw_beard(v, L) + 0.03, strip, z - (L.mouth_z - 0.025), abs(x) - 0.045)


def beard_region(v: Vec, L: Landmarks) -> float:
    """Where a full beard grows: the jaw, the chin, the upper lip."""
    return max(_jaw_beard(v, L), _moustache(v, L))


def _full_lift(v: Vec, L: Landmarks) -> float:
    return 0.005 + 0.011 * _smooth((L.mouth_z - 0.01 - v[2]) / 0.05)


def _full_shift(v: Vec, L: Landmarks) -> Vec:
    hang = _smooth((L.mouth_z - 0.02 - v[2]) / 0.05)        # the lower beard falls
    return (0.0, -0.006 * hang, -0.012 * hang)


# -- clothes ----------------------------------------------------------------

def neck_z(v: Vec) -> float:
    """The shirt's neckline round the neck: lower at the front."""
    return 0.655 + 0.02 * _clamp((v[1] + 0.03) / 0.06)


def _front(v: Vec) -> float:
    return _smooth((-0.03 - v[1]) / 0.02)       # 1 on the chest, 0 on the back


def _shirt(v, L):
    return neck_z(v) - v[2]


def _collar(v, L):
    x, y, z = v
    r = math.hypot(x, (y + 0.026) * 0.95)
    return min(z - (neck_z(v) - 0.006), neck_z(v) + 0.03 - z, 0.085 - r)


def _v_neck(v, top, depth, width):
    """A neckline cut to a V at the front: `top` at the sides and back,
    `depth` below it at the middle, `width` across."""
    return top - depth * _front(v) * max(0.0, 1.0 - abs(v[0]) / width)


def _vest(v, L):
    return min(_v_neck(v, 0.662, 0.05, 0.065) - v[2], 0.17 - abs(v[0]))


def _jacket(v, L):
    return min(neck_z(v) - 0.008 - v[2], abs(v[0]) - 0.016 * _front(v) - 0.0005)


def _kofte(v, L):
    return neck_z(v) + 0.006 - v[2]


def _coat(v, L):
    return _v_neck(v, 0.664, 0.075, 0.095) - v[2]


def _lapels(v, L):
    edge = _v_neck(v, 0.664, 0.075, 0.095)
    return min(edge - v[2], v[2] - (edge - 0.03), _front(v) - 0.5, 0.13 - abs(v[0]))


def _bodice(v, L):
    x, y, z = v
    f = _front(v)
    neck = 0.615 * f + 0.64 * (1 - f)                       # square at the front
    strap = min(0.02 - abs(abs(x) - 0.092), 0.666 - z)      # over the shoulders
    return min(max(neck - z, strap), 0.155 - abs(x))


def _gown(v, L):
    return neck_z(v) - 0.004 - v[2]


# -- headwear ---------------------------------------------------------------

def _cap_line(v, L, low=0.045):
    return v[2] - (L.eye_z + low + 0.02 * _clamp((L.eye_y + 0.02 - v[1]) / 0.05))


def _skaut(v, L):
    x, y, z = v
    top = z - hair_line(y, L, -0.012)
    back = min(y - (L.eye_y + 0.06), z - (L.eye_z - 0.09))
    return max(top, back)


def _skaut_shift(v, L):
    low = _smooth((L.eye_z - 0.02 - v[2]) / 0.07) * _smooth((v[1] - L.eye_y - 0.08) / 0.04)
    return (0.0, 0.012 * low, 0.0)


def _const(c):
    return lambda v, L: c


PIECES: dict[str, Piece] = {p.name: p for p in [
    # hair (5.3); thinning and bald come from recede_pattern, in the shader
    Piece("cropped", "hair", "hair", _rough(lambda v, L: max(_cap(v, L), _fringe(v, L, 0.006))),
          _cropped_lift,
          edge_lift=0.25, flow=_from_whorl),
    Piece("half_long", "hair", "hair", _rough(_half_long, 0.005, 0.013), _half_long_lift,
          edge_lift=0.3, flow=_from_whorl),
    Piece("parted", "hair", "hair", _rough(lambda v, L: _cap(v, L), 0.0035), _parted_lift,
          edge_lift=0.25, flow=_from_side_parting),
    Piece("woman", "hair", "hair", _rough(_woman, 0.0025, 0.01), _woman_lift,
          edge_lift=0.3, flow=_back_from_middle),
    Piece("braid", "hair", "hair", lambda v, L: -1.0, _const(0.0), extras=[
        ("lumps", {"path": [(-0.062, 0.03, 0.79), (-0.078, 0.0, 0.715), (-0.098, -0.05, 0.655),
                            (-0.105, -0.085, 0.585), (-0.104, -0.1, 0.52)],
                   "radius": 0.0135, "step": 0.011, "taper": 0.55})], flow=_down),
    Piece("knot", "hair", "hair", lambda v, L: -1.0, _const(0.0), extras=[
        ("lumps", {"path": [(0.0, 0.066, 0.85), (0.0, 0.07, 0.835)], "radius": 0.03, "step": 0.012,
                   "taper": 1.0})], flow=_back_from_middle),
    # beards
    Piece("moustache", "beard", "hair", _rough(_moustache, 0.0015, 0.006), _const(0.0045),
          shift=lambda v, L: (0.0, -0.001, -0.003 - 0.006 * _smooth((abs(v[0]) - 0.012) / 0.022)),
          edge_lift=0.5, flow=lambda v, L: (1.0 if v[0] > 0 else -1.0, -0.1, -0.6)),
    Piece("sideburns", "beard", "hair", _rough(_sideburns, 0.003, 0.009),
          lambda v, L: 0.0045 * _clumps(v, 0.3, 0.01), edge_lift=0.35, flow=_down),
    Piece("full", "beard", "hair", _rough(beard_region, 0.003, 0.009),
          lambda v, L: _full_lift(v, L) * _clumps(v, 0.3, 0.012), shift=_full_shift, edge_lift=0.4,
          flow=_down),
    # clothes
    Piece("shirt", "clothes", "shirt", _shirt, _const(0.003)),
    Piece("collar", "clothes", "shirt", _collar, _const(0.0065)),
    Piece("vest", "clothes", "vest", _vest, _const(0.0065)),
    Piece("jacket", "clothes", "jacket", _jacket, _const(0.009)),
    Piece("kofte", "clothes", "kofte", _kofte, _const(0.007)),
    Piece("coat", "clothes", "coat", _coat, _const(0.012)),
    Piece("lapels", "clothes", "coat", _lapels, _const(0.0155)),
    Piece("bodice", "clothes", "bodice", _bodice, _const(0.006)),
    Piece("gown", "clothes", "gown", _gown, _const(0.008)),
    Piece("ruff", "clothes", "ruff", lambda v, L: -1.0, _const(0.0), extras=[
        ("ring", {"centre": (0.0, -0.028, 0.654), "radii": (0.082, 0.077), "tube": 0.021,
                  "pleats": 26})]),
    # headwear
    # the knitted cap: a shell, and its tip a tapering roll falling to the back
    Piece("topplue", "headwear", "topplue", _cap_line, _const(0.014), edge_lift=0.45, extras=[
        ("lumps", {"path": [(0.0, 0.01, 0.935), (-0.03, 0.04, 0.938), (-0.068, 0.058, 0.905),
                            (-0.088, 0.06, 0.855)],
                   "radius": 0.03, "step": 0.007, "taper": 0.35, "twist": 0.0})]),
    Piece("skaut", "headwear", "skaut", _skaut,
          lambda v, L: 0.015 + 0.006 * _smooth((L.eye_z - v[2]) / 0.08), shift=_skaut_shift,
          edge_lift=0.4),
    Piece("hat", "headwear", "hat", lambda v, L: -1.0, _const(0.0), extras=[
        ("hat", {"at": 0.045, "brim": (0.032, 0.032), "crown": 0.085, "taper": 0.94, "gap": 0.014})]),
    Piece("sou_wester", "headwear", "sou_wester", lambda v, L: _cap_line(v, L, 0.05), _const(0.018),
          extras=[("hat", {"at": 0.05, "brim": (0.03, 0.075), "crown": 0.0, "taper": 1.0,
                           "gap": 0.018, "droop": 0.035})]),
]}


def stubble(v: Vec, L: Landmarks) -> float:
    """0..1: where a man's skin darkens with stubble, softened at the edge."""
    return _smooth(beard_region(v, L) / 0.008 + 0.5)
