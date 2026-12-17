"""Where hair recedes and beards grow on the head (from Rumours PORTRAIT.md 5.3), as data for
tools/blender/build_portrait.py.

A *field* over the skin is above 0 where the beard lies, about metres from its edge. All lengths are metres in Blender
space (z up, the face towards -y), measured from the base man's landmarks (makehuman.Landmarks).
"""
from __future__ import annotations

import math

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


def _ear_clear(v: Vec, L: Landmarks, margin: float = 0.002) -> float:
    """Above 0 outside the ear and a margin round it (on the sides)."""
    x, y, z = v
    d = math.hypot((y - L.ear[1] - 0.003) / 0.014, (z - L.ear[2] - 0.004) / 0.03)
    return 1.0 if abs(x) < 0.05 else (d - 1.0) * 0.02 - margin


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
    temples = 0.1 * _smooth((abs(x) - 0.02) / 0.03)
    # the sides keep theirs in a horseshoe: up to the eyes' height before the
    # ear, rising to a hand over it behind
    keep_to = L.eye_z + 0.005 + 0.045 * _smooth((y - (L.ear[1] - 0.035)) / 0.05)
    sides = _smooth((abs(x) - 0.05) / 0.02) * (1 - _smooth((z - keep_to) / 0.02))
    back = _smooth(y / 0.02) * (1 - _smooth((z - (L.eye_z + 0.075)) / 0.02))
    keep = max(sides, back)
    front = (0.12 + 0.88 * along - temples) * (1 - keep) + 1.2 * keep
    crown = math.dist((x, y, z), (0.0, 0.0, L.crown_z)) / 0.07
    return front, crown


def _cheek_line(y: float, L: Landmarks) -> float:
    """The beard's upper edge on the cheek: from under the ear to over the
    mouth's corner."""
    t = _clamp((y - L.ear[1]) / (L.nose[1] + 0.03 - L.ear[1]))
    return (L.eye_z - 0.03) + t * ((L.mouth_z + 0.012) - (L.eye_z - 0.03))


def _lips(v: Vec, L: Landmarks) -> float:
    """Above 0 on the lips, as they are painted in the skin textures (measured there): 19 mm high in the middle, the corners
    26.5 mm out and a little under the middle. Below 0 it is about the distance to them."""
    x, z = abs(v[0]), v[2] - L.mouth_z
    if x > 0.0265:
        return -math.hypot(x - 0.0265, z + 0.0067)
    t = x / 0.0265
    return min(0.0035 - 0.01 * t * t - z, z + 0.016 - 0.009 * t ** 3)


def _neck_edge(v: Vec, L: Landmarks) -> float:
    """Above 0 over the beard's lower edge: just under the chin, rising along the jaw to the ear. Half as steep as a true
    distance, so the beard thins out downwards instead of ending in a line."""
    x, y, z = v
    t = _smooth((y - (L.nose[1] + 0.03)) / (L.ear[1] - L.nose[1] - 0.03))
    low = (L.chin_z - 0.012) + t * ((L.mouth_z - 0.028) - (L.chin_z - 0.012))
    return 0.5 * (z - low)


def _jaw_beard(v: Vec, L: Landmarks) -> float:
    x, y, z = v
    return min(_cheek_line(y, L) - z, _neck_edge(v, L), (L.ear[1] + 0.006) - y, -_lips(v, L) - 0.002)


def _moustache(v: Vec, L: Landmarks) -> float:
    x, y, z = v
    sag = 0.009 * min(1.0, abs(x) / 0.036) ** 2          # it follows the upper lip down towards the corners
    lip = _ellipse((x, 0.0, z + sag), (0.0, 0.0, L.mouth_z + 0.0115), (0.036, 1.0, 0.0105))
    return min(lip, -_lips(v, L) - 0.002, L.nose[1] + 0.035 - y)


def _sideburns(v: Vec, L: Landmarks) -> float:
    """Down from the temple in front of the ear, along the back of the
    cheek, thinning out at the height of the mouth."""
    x, y, z = v
    width = 0.021 - 0.1 * max(0.0, L.eye_z - 0.04 - z)
    strip = width - abs(y - (L.ear[1] - 0.02 - 0.25 * max(0.0, L.eye_z - 0.03 - z)))
    return min(_jaw_beard(v, L) + 0.03, 0.7 * strip, 0.35 * (z - (L.mouth_z - 0.008)), abs(x) - 0.045)


def beard_region(v: Vec, L: Landmarks) -> float:
    """Where a full beard grows: the jaw, the chin, the upper lip."""
    return max(_jaw_beard(v, L), _moustache(v, L))


def stubble(v: Vec, L: Landmarks) -> float:
    """0..1: where a man's skin darkens with stubble, softened at the edge."""
    return _smooth(beard_region(v, L) / 0.008 + 0.5)
