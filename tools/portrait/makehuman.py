"""The portrait's head from MakeHuman's CC0 files (Rumours PORTRAIT.md 5.1-5.2;
phase 0). Pure Python, tested without Blender; tools/blender/portrait_head.py
turns the result into a mesh and exports it.

MakeHuman's base mesh (hm08) is in decimetres with y up; a target is a list
of `vertex dx dy dz` offsets that move the base towards a shape at weight 1.
The head here is a bust: the body cut below the shoulders, the helper
geometry (tights, joints, eyes) left out. Its base is a grown man; every
shape key is an offset from him.
"""
from __future__ import annotations

import math
import os
from dataclasses import dataclass

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE = os.path.join(ROOT, "art", "portrait", "makehuman")

#: The grown man every key is measured from.
BASE_TARGET = "caucasian-male-young"

#: The shape keys of Rumours PORTRAIT.md 5.2: key -> the targets it is the weighted
#: sum of. "expression-" targets are MakeHuman's expression units. The
#: weights are set by eye on the channel strips (tools/portrait_channels.py).
KEYS: dict[str, tuple[tuple[str, float], ...]] = {
    "face_wide": (("head-scale-horiz-incr", 1.0),),
    "face_narrow": (("head-scale-horiz-decr", 1.0),),
    "face_long": (("head-scale-vert-incr", 1.0),),
    "face_short": (("head-scale-vert-decr", 1.0),),
    "jaw_wide": (("chin-bones-incr", 1.0), ("chin-width-incr", 0.5)),
    "jaw_narrow": (("chin-bones-decr", 1.0), ("chin-width-decr", 0.5)),
    "chin_strong": (("chin-prominent-incr", 1.0), ("chin-height-incr", 0.4)),
    "chin_weak": (("chin-prominent-decr", 1.0), ("chin-height-decr", 0.4)),
    "cheek_high": (("l-cheek-bones-incr", 1.0), ("r-cheek-bones-incr", 1.0)),
    "cheek_flat": (("l-cheek-bones-decr", 1.0), ("r-cheek-bones-decr", 1.0)),
    "nose_long": (("nose-scale-vert-incr", 1.0),),
    "nose_short": (("nose-scale-vert-decr", 1.0),),
    "nose_wide": (("nose-scale-horiz-incr", 1.0), ("nose-flaring-incr", 0.5)),
    "nose_thin": (("nose-scale-horiz-decr", 1.0), ("nose-flaring-decr", 0.5)),
    "nose_hooked": (("nose-hump-incr", 1.0), ("nose-point-down", 0.5)),
    "nose_snub": (("nose-hump-decr", 0.6), ("nose-point-up", 1.0)),
    "mouth_wide": (("mouth-scale-horiz-incr", 1.0),),
    "mouth_small": (("mouth-scale-horiz-decr", 1.0),),
    "lips_full": (("mouth-upperlip-volume-incr", 1.0), ("mouth-lowerlip-volume-incr", 1.0)),
    "lips_thin": (("mouth-upperlip-volume-decr", 1.0), ("mouth-lowerlip-volume-decr", 1.0)),
    "eyes_apart": (("l-eye-trans-out", 1.0), ("r-eye-trans-out", 1.0)),
    "eyes_close": (("l-eye-trans-in", 1.0), ("r-eye-trans-in", 1.0)),
    "eyes_large": (("l-eye-scale-incr", 1.0), ("r-eye-scale-incr", 1.0)),
    "eyes_small": (("l-eye-scale-decr", 1.0), ("r-eye-scale-decr", 1.0)),
    "brow_heavy": (("eyebrows-trans-forward", 1.0), ("eyebrows-trans-down", 0.5)),
    "brow_light": (("eyebrows-trans-backward", 1.0), ("eyebrows-trans-up", 0.5)),
    "ears_large": (("l-ear-scale-incr", 1.0), ("r-ear-scale-incr", 1.0)),
    "ears_small": (("l-ear-scale-decr", 1.0), ("r-ear-scale-decr", 1.0)),
    "face_heavy": (("head-fat-incr", 1.0), ("neck-double-incr", 0.6)),
    "face_lean": (("head-fat-decr", 1.0),),
    "gaunt": (("l-cheek-volume-decr", 1.0), ("r-cheek-volume-decr", 1.0),
              ("l-cheek-inner-decr", 0.6), ("r-cheek-inner-decr", 0.6), ("chin-width-decr", 0.4)),
    "shoulders_broad": (("torso-scale-horiz-incr", 1.0), ("torso-vshape-incr", 0.5)),
    "shoulders_narrow": (("torso-scale-horiz-decr", 1.0), ("torso-vshape-decr", 0.5)),
    # the whole body: measured against the base man, held at the eyes
    "male_baby": (("caucasian-male-baby", 1.0),),
    "male_child": (("caucasian-male-child", 1.0),),
    "male_old": (("caucasian-male-old", 1.0),),
    "female_young": (("caucasian-female-young", 1.0),),
    "female_baby": (("caucasian-female-baby", 1.0),),
    "female_child": (("caucasian-female-child", 1.0),),
    "female_old": (("caucasian-female-old", 1.0),),
    # moods (one at a time), a broken nose, and phase 3's blink and speech
    "smile": (("expression-mouth-corner-puller", 1.0), ("expression-eye-left-slit", 0.25),
              ("expression-eye-right-slit", 0.25)),
    "frown": (("expression-eyebrows-left-down", 1.0), ("expression-eyebrows-right-down", 1.0),
              ("expression-mouth-depression", 0.6)),
    "weary": (("expression-eye-left-closure", 0.35), ("expression-eye-right-closure", 0.35),
              ("expression-eyebrows-left-inner-up", 0.5), ("expression-eyebrows-right-inner-up", 0.5),
              ("expression-mouth-depression", 0.3)),
    "fear": (("expression-eyebrows-left-inner-up", 1.0), ("expression-eyebrows-right-inner-up", 1.0),
             ("expression-eye-left-opened-up", 0.7), ("expression-eye-right-opened-up", 0.7),
             ("expression-mouth-retraction", 0.5)),
    "anger": (("expression-eyebrows-left-down", 1.0), ("expression-eyebrows-right-down", 1.0),
              ("expression-nose-compression", 0.6), ("expression-mouth-compression", 0.6)),
    "grief": (("expression-eyebrows-left-inner-up", 1.0), ("expression-eyebrows-right-inner-up", 1.0),
              ("expression-eye-left-closure", 0.22), ("expression-eye-right-closure", 0.22),
              ("expression-mouth-depression", 0.8)),
    "broken_nose": (("nose-trans-in", 0.7), ("nose-hump-incr", 0.6)),
    "blink": (("expression-eye-left-closure", 1.0), ("expression-eye-right-closure", 1.0)),
    "mouth_open": (("expression-mouth-open", 1.0),),
}
#: keys measured against the base man and held at the eye line
WHOLE_BODY = ("male_baby", "male_child", "male_old", "female_young", "female_baby", "female_child", "female_old")

#: How much stronger a key is than MakeHuman's targets at weight 1. The card
#: is about 2 mm a pixel, so a key is drawn at the limit of 5.2 (weight 1 is
#: a channel at 1.4 or -0.4): a feature's key moves it some 8-10 mm, the
#: face's broad shapes 15-17 mm (measured: tools/portrait_channels.py).
GAIN: dict[str, float] = {
    "face_wide": 1.3, "face_narrow": 1.3, "jaw_wide": 1.2, "jaw_narrow": 2.0,
    "chin_weak": 1.5, "cheek_high": 1.4, "cheek_flat": 3.0,
    "nose_long": 1.8, "nose_short": 1.3, "nose_wide": 2.0, "nose_thin": 1.8, "nose_snub": 2.0,
    "mouth_wide": 1.8, "mouth_small": 1.6, "lips_full": 2.0, "lips_thin": 3.0,
    "eyes_apart": 1.5, "eyes_close": 2.0, "eyes_large": 3.0, "eyes_small": 2.0,
    "brow_heavy": 0.8, "brow_light": 2.0, "face_lean": 1.6, "gaunt": 2.0,
    "smile": 1.5, "frown": 1.5, "weary": 2.0, "grief": 1.7, "fear": 2.6, "anger": 1.6, "broken_nose": 2.5,
}


def targets_needed() -> set[str]:
    return {t for parts in KEYS.values() for t, _ in parts} | {BASE_TARGET}

EYE_RADIUS_DM = 0.12
#: keys that size the eye: the eyeball grows with the lids round it
EYE_SIZE_KEYS = ("eyes_large", "eyes_small")
BUST_DEPTH_DM = 5.0            # how far below the crown the bust is cut
SHIRT_BELOW_DM = 2.65          # under this far below the crown: the shirt
TO_METRES = 0.1


@dataclass
class Base:
    verts: list[tuple[float, float, float]]
    faces: list[tuple[int, ...]]          # body faces, original vertex indices
    groups: dict[str, set[int]]           # group -> vertex indices


def read_obj(path: str | None = None) -> Base:
    path = path or os.path.join(SOURCE, "base.obj")
    verts: list[tuple[float, float, float]] = []
    faces: list[tuple[int, ...]] = []
    groups: dict[str, set[int]] = {}
    group = ""
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            if line.startswith("v "):
                x, y, z = (float(v) for v in line.split()[1:4])
                verts.append((x, y, z))
            elif line.startswith("g "):
                group = line.split()[1]
            elif line.startswith("f "):
                idx = tuple(int(p.split("/")[0]) - 1 for p in line.split()[1:])
                groups.setdefault(group, set()).update(idx)
                if group == "body":
                    faces.append(idx)
    return Base(verts, faces, groups)


def read_target(name: str) -> dict[int, tuple[float, float, float]]:
    out: dict[int, tuple[float, float, float]] = {}
    with open(os.path.join(SOURCE, "targets", f"{name}.target"), encoding="utf-8") as fh:
        for line in fh:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            i, dx, dy, dz = line.split()
            out[int(i)] = (float(dx), float(dy), float(dz))
    return out


def offsets(key: str) -> dict[int, tuple[float, float, float]]:
    """The key's offsets from the base man, decimetres: the weighted sum of
    its targets, less the base man's own for a whole-body key."""
    out: dict[int, tuple[float, float, float]] = {}
    gain = GAIN.get(key, 1.0)
    parts = [(t, w * gain) for t, w in KEYS[key]]
    if key in WHOLE_BODY:
        parts.append((BASE_TARGET, -1.0))
    for target, w in parts:
        for i, (dx, dy, dz) in read_target(target).items():
            x, y, z = out.get(i, (0.0, 0.0, 0.0))
            out[i] = (x + w * dx, y + w * dy, z + w * dz)
    return out


def apply(verts, delta, weight=1.0):
    out = list(verts)
    for i, (dx, dy, dz) in delta.items():
        x, y, z = out[i]
        out[i] = (x + weight * dx, y + weight * dy, z + weight * dz)
    return out


def to_blender(v):
    """MakeHuman (y up, decimetres) to Blender (z up, metres), facing -y."""
    x, y, z = v
    return (x * TO_METRES, -z * TO_METRES, y * TO_METRES)


@dataclass
class Bust:
    verts: list[tuple[float, float, float]]     # Blender space, the base man
    faces: list[tuple[int, ...]]                # into `verts`
    shirt: list[bool]                           # per face: shirt, else skin
    keys: dict[str, list[tuple[float, float, float]]]   # key -> absolute positions
    eyes: list[tuple[float, float, float]]      # left, right centres (Blender space)
    eye_radius: float
    #: key -> per eye (centre, scale): the eyeball moves and grows with its socket
    eye_keys: dict[str, list[tuple[tuple[float, float, float], float]]]
    #: mask name -> per point 0..1 (MASKS): ruddy, brow, lips, freckle
    masks: dict[str, list[float]]
    #: where the face's parts are on the base man (Blender space, metres)
    marks: "Landmarks"
    #: the whole base mesh, MakeHuman's own space: the base man, and per key (M58: clothes and hair are fitted to it)
    body: list = None
    bodies: dict = None
    used: list = None               # the base mesh's index of each point of `verts`


@dataclass
class Landmarks:
    eye_x: float          # half the eyes' spacing
    eye_y: float
    eye_z: float
    nose: tuple[float, float, float]     # the tip
    mouth_z: float
    chin_z: float         # the chin's underside, at the middle
    crown_z: float        # the top of the head
    back_y: float         # the back of the head
    ear: tuple[float, float, float]      # the outermost point of the left ear


def landmarks(verts, eyes, mouth_z) -> Landmarks:
    (lx, ly, lz), _ = eyes
    mid = [v for v in verts if abs(v[0]) < 0.1 * lx and lz - 2.6 * lx < v[2] < lz - 0.6 * lx]
    nose = min(mid, key=lambda v: v[1])
    chin = [v for v in verts if abs(v[0]) < 0.004 and v[1] < nose[1] + 0.045
            and mouth_z - 0.08 < v[2] < mouth_z]
    head = [v for v in verts if v[2] > lz - 0.05]
    ear = max((v for v in verts if lz - 0.06 < v[2] < lz + 0.03), key=lambda v: v[0])
    return Landmarks(eye_x=lx, eye_y=ly, eye_z=lz, nose=nose, mouth_z=mouth_z,
                     chin_z=min(v[2] for v in chin), crown_z=max(v[2] for v in verts),
                     back_y=max(v[1] for v in head), ear=ear)


def bust(base: Base | None = None) -> Bust:
    base = base or read_obj()
    man = apply(base.verts, read_target(BASE_TARGET))
    body = sorted({i for f in base.faces for i in f})
    crown = max(man[i][1] for i in body)
    cut = crown - BUST_DEPTH_DM
    faces = [f for f in base.faces if all(man[i][1] > cut for i in f)]
    used = sorted({i for f in faces for i in f})
    new = {old: n for n, old in enumerate(used)}
    shirt_y = crown - SHIRT_BELOW_DM
    def eye_line(vs):
        pts = [vs[i] for g in ("joint-l-eye", "joint-r-eye") for i in base.groups.get(g, ())]
        return tuple(sum(p[k] for p in pts) / len(pts) for k in range(3))

    def centre(vs, idx):
        return tuple(sum(vs[i][k] for i in idx) / len(idx) for k in range(3))

    def spread(vs, idx, c):
        return sum(math.dist(vs[i], c) for i in idx) / len(idx)

    joints = [sorted(base.groups.get(g, ())) for g in ("joint-l-eye", "joint-r-eye")]
    # the eyeballs themselves: they shrink far less than the joints in a child
    balls = [sorted(base.groups.get(g, ())) for g in ("helper-l-eye", "helper-r-eye")]
    # the lids round each eye: skin within 1.8 eye radii of its centre
    rims = []
    for idx in joints:
        c = centre(man, idx)
        rims.append([i for i in used if math.dist(man[i], c) < 1.8 * EYE_RADIUS_DM])

    def eye_centres(vs, by_lids=False):
        out = []
        for idx, rim, ball in zip(joints, rims, balls):
            c = centre(vs, idx)
            if by_lids:     # a key that sizes the eye moves the lids, not the joint
                scale = spread(vs, rim, centre(vs, rim)) / spread(man, rim, centre(man, rim))
            else:
                scale = spread(vs, ball, centre(vs, ball)) / spread(man, ball, centre(man, ball))
            out.append((to_blender(c), max(0.6, min(1.6, scale))))
        return out

    eye_at = eye_line(man)
    keys, eye_keys, bodies = {}, {}, {}
    for key in KEYS:
        moved = apply(man, offsets(key))
        # a whole-body key (a woman, a child, an old man) moves the head with
        # the body from the feet up: held at the eyes, the face stays framed
        if key in WHOLE_BODY:
            shift = tuple(a - b for a, b in zip(eye_at, eye_line(moved)))
            moved = [(v[0] + shift[0], v[1] + shift[1], v[2] + shift[2]) for v in moved]
        bodies[key] = moved
        keys[key] = [to_blender(moved[i]) for i in used]
        eye_keys[key] = eye_centres(moved, by_lids=key in EYE_SIZE_KEYS)
    eyes = [c for c, _ in eye_centres(man)]
    verts = [to_blender(man[i]) for i in used]
    shirt = [sum(man[i][1] for i in f) / len(f) < shirt_y for f in faces]
    faces = [tuple(new[i] for i in f) for f in faces]
    teeth = [to_blender(man[i]) for g in ("helper-upper-teeth", "helper-lower-teeth")
             for i in base.groups.get(g, ())]
    mouth_z = sum(p[2] for p in teeth) / len(teeth)
    covered = {i for f, s in zip(faces, shirt) if s for i in f}
    return Bust(
        verts=verts, faces=faces, shirt=shirt,
        keys=keys, eyes=eyes, eye_radius=EYE_RADIUS_DM * TO_METRES, eye_keys=eye_keys,
        masks=masks(verts, eyes, mouth_z, covered), marks=landmarks(verts, eyes, mouth_z),
        body=man, bodies=bodies, used=used)


#: The skin's masks (Rumours PORTRAIT.md 5.4), in eye half-spacings from the
#: landmarks: (across, up from the landmark, width, height). A mask is 1 at
#: its centre and falls smoothly to 0 at the ellipse's edge.
MASKS = {
    # cheeks and the tip of the nose: where a ruddy face reddens
    "ruddy": (("cheek", 1.45, -1.05, 0.85, 0.75), ("nose", 0.0, 0.0, 0.42, 0.42)),
    # the brows' hair, an arch over each eye
    "brow": (("eye", 1.05, 0.62, 0.8, 0.3),),
    "lips": (("mouth", 0.0, 0.0, 0.82, 0.40),),
    # nose and upper cheeks: where freckles gather
    "freckle": (("cheek", 1.3, -0.55, 1.15, 0.85), ("nose", 0.0, 0.9, 0.55, 0.75)),
}


def _bump(d: float) -> float:
    """1 at d = 0, falling smoothly to 0 at d = 1."""
    t = max(0.0, min(1.0, 1.0 - d))
    return t * t * (3.0 - 2.0 * t)


def masks(verts, eyes, mouth_z, covered=frozenset()) -> dict[str, list[float]]:
    """Per point of the bust, 0..1, for the skin's shader: where it reddens,
    where the brows' hair and the lips are, where freckles gather. Measured
    on the base man; the masks ride with the points through every key."""
    (lx, ly, lz), _ = eyes
    e = lx                                         # half the eyes' spacing
    mid = [v for v in verts if abs(v[0]) < 0.1 * e and lz - 2.6 * e < v[2] < lz - 0.6 * e]
    nose = min(mid, key=lambda v: v[1])            # the frontmost point under the eyes
    at = {"eye": lz, "cheek": lz, "nose": nose[2], "mouth": mouth_z}
    front = ly + 0.5 * e                           # only the face, not the back of the head
    out: dict[str, list[float]] = {}
    for name, parts in MASKS.items():
        vals = []
        for i, (x, y, z) in enumerate(verts):
            m = 0.0
            if i not in covered and y < front:
                for where, across, up, w, h in parts:
                    dx = (abs(x) - across * e) / (w * e)
                    dz = (z - at[where] - up * e) / (h * e)
                    m = max(m, _bump(math.hypot(dx, dz)))
            vals.append(m)
        out[name] = vals
    return out
