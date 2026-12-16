"""Tittelbildet til hovedmenyen: en vestlandsdal om høsten i morgensol, med fjord, gard, hesjer og bjørk.

Kjør (Blender 5.2):
  "E:/Program Files/Blender Foundation/Blender 5.2/blender.exe" --background --python tools/blender/build_title.py -- [--preview] [--out mappe]
  eller: python3 tools/blender/build_title.py --preview   (med pakken bpy installert)

Skriver til game/assets/title/:
  bakgrunn.png  landskapet (himmel, fjell, fjord, gard), malt med samme filter som portrettene skal få
  forgrunn.png  bjørker og gras nærmest kameraet, gjennomsiktig (eget lag for parallakse)
  himmel.png    maske for himmelen (hvit der det er himmel), så skyene i menyen havner bak fjellene
  title.json    skjermposisjoner (0–1) til pipa på våningshuset (røyk), tåkebandet over fjorden og bildeformatet

Alt er prosedyrisk og deterministisk (fast seed). Ingen eksterne modeller eller teksturer.
1 Blender-enhet = 1 meter. Kameraet ser innover dalen (+y). Sola står lavt i sørøst (venstre bak).
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
PREVIEW = "--preview" in argv
OUT = argv[argv.index("--out") + 1] if "--out" in argv else os.path.join(ROOT, "game", "assets", "title")
TMP = os.path.join(os.environ.get("TEMP", "/tmp"), "sots_title")
os.makedirs(OUT, exist_ok=True)
os.makedirs(TMP, exist_ok=True)

# 1920×1080 med 1/6 ekstra på hver led, så lagene kan flyttes litt (parallakse) uten kant
W, H = (560, 315) if PREVIEW else (2240, 1260)
SAMPLES = 12 if PREVIEW else 40
RNG = np.random.default_rng(1840)

FOG = (0.62, 0.68, 0.78)        # blålig dis: fjerne fjell blir blågrå mot den varme himmelen
FOG_DIST = 9000.0               # meter: halvparten av fargen er dis
FARM = (-395.0, 300.0)          # midten av tunet
SUN_DIR = Vector((0.55, 0.62, -0.20)).normalized()   # lyset går mot +x og +y (fra venstre bak), lavt


def lin(c):
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


# ---------------------------------------------------------------- støy (numpy, deterministisk)

_PERM = RNG.permutation(256)
_PERM = np.concatenate([_PERM, _PERM])
_GRAD = RNG.uniform(-1, 1, 256)


def _vnoise(x, y):
    """Verdistøy -1..1 med glatt interpolasjon."""
    xi, yi = np.floor(x).astype(int), np.floor(y).astype(int)
    xf, yf = x - xi, y - yi
    u, v = xf * xf * (3 - 2 * xf), yf * yf * (3 - 2 * yf)
    xi, yi = xi & 255, yi & 255

    def g(ix, iy):
        return _GRAD[_PERM[(_PERM[ix & 255] + iy) & 255]]

    a, b = g(xi, yi), g(xi + 1, yi)
    c, d = g(xi, yi + 1), g(xi + 1, yi + 1)
    return (a + (b - a) * u) + ((c + (d - c) * u) - (a + (b - a) * u)) * v


def fbm(x, y, octaves=5, ridged=False):
    s, amp, f, norm = 0.0, 1.0, 1.0, 0.0
    for o in range(octaves):
        n = _vnoise(x * f + o * 17.3, y * f - o * 9.1)
        if ridged:
            n = 1.0 - 2.0 * np.abs(n)
        s = s + n * amp
        norm += amp
        amp *= 0.5
        f *= 2.03
    return s / norm


# ---------------------------------------------------------------- landskapet

def valley_center(y):
    """Fjorden og dalbunnen svinger litt; innerst bøyer dalen til høyre."""
    return 140.0 * np.sin(y / 2600.0) + 0.00002 * np.maximum(y - 4000, 0) ** 2


def height(x, y):
    """Høyde i meter. U-dal med fjord, bratte lier, avrundet fjellplatå (vestlandsprofil) og en dalbotn innerst."""
    d = np.abs(x - valley_center(y))
    water_half = 260.0 + 120.0 * np.clip(y / 6000.0, 0, 1)
    t = np.clip((d - water_half) / 1500.0, 0, None)
    plateau = 1150.0 + 280.0 * fbm(x / 2600.0, y / 2600.0, 3)
    h = plateau * (1.0 - np.exp(-2.6 * t * t)) - 45.0 * np.exp(-((d / water_half) ** 2)) * 1.0
    # strandflate og grønne lier nederst: slakere de første 300 m
    h = h + 55.0 * np.clip((d - water_half) / 300.0, 0, 1) * np.exp(-t * 2.2)
    # detaljer: rygger og skar i liene, mest der det er bratt
    steep = np.clip(t * 1.4, 0, 1) * np.clip(1.4 - t, 0, 1) + 0.25 * np.clip(t - 0.6, 0, 1)
    h = h + 220.0 * steep * fbm(x / 520.0, y / 900.0, 5, ridged=True)
    h = h + 18.0 * fbm(x / 90.0, y / 90.0, 4)
    # en slak hylle med dyrket mark på venstre side, der garden ligger
    shelf = np.exp(-(((x - FARM[0]) / 300.0) ** 2 + ((y - FARM[1]) / 360.0) ** 2) ** 1.5)
    h = h * (1 - shelf) + (38.0 + 0.10 * (FARM[0] - x) + 6.0 * fbm(x / 60.0, y / 60.0, 2)) * shelf
    # dalbotnen innerst
    h = h + 1250.0 * np.clip((y - 9500.0) / 2500.0, 0, 1) ** 1.5
    return h


def terrain_grid():
    """Rutenett tettest nær kameraet (y-avstanden vokser kvadratisk)."""
    nx, ny = (260, 260) if PREVIEW else (720, 640)
    tx = np.linspace(-1, 1, nx)
    xs = np.sign(tx) * np.abs(tx) ** 1.35 * 5200.0
    ty = np.linspace(0, 1, ny)
    ys = -260.0 + ty ** 2.1 * 13500.0
    X, Y = np.meshgrid(xs, ys)
    return X, Y, height(X, Y)


def ground_colours(X, Y, Z):
    """Farge per punkt: dyrket mark og eng nede, skog i liene, berg i bratt, lyng over tregrensen, snø på toppene."""
    gy, gx = np.gradient(Z, Y[:, 0], X[0, :])
    slope = np.sqrt(gx * gx + gy * gy)
    n1 = fbm(X / 300.0, Y / 300.0, 4)
    n2 = fbm(X / 80.0 + 50, Y / 80.0, 3)
    c = np.zeros(Z.shape + (3,))
    meadow = np.array(lin((0.48, 0.55, 0.24)))
    autumn = np.array(lin((0.62, 0.52, 0.20)))
    forest = np.array(lin((0.16, 0.24, 0.12)))
    birch = np.array(lin((0.70, 0.52, 0.16)))
    heath = np.array(lin((0.50, 0.38, 0.25)))
    rock = np.array(lin((0.40, 0.39, 0.38)))
    snow = np.array(lin((0.93, 0.93, 0.95)))
    sand = np.array(lin((0.55, 0.50, 0.40)))
    w_meadow = np.clip(1.0 - Z / 120.0, 0, 1) * np.clip(1.2 - slope * 2.2, 0, 1)
    c[:] = forest
    mix = lambda base, col, w: base * (1 - w[..., None]) + col * w[..., None]
    c = mix(c, birch, np.clip((Z - 330 + 80 * n1) / 120.0, 0, 1) * 0.9)          # bjørkebelte høyere oppe
    c = mix(c, heath, np.clip((Z - 520 + 90 * n1) / 140.0, 0, 1))               # lyng over tregrensen
    c = mix(c, autumn, np.clip(0.5 + n1, 0, 1) * 0.35 * np.clip(1 - Z / 300, 0, 1))
    c = mix(c, meadow, w_meadow)
    c = mix(c, rock, np.clip((slope - 0.85 + 0.3 * n2) / 0.4, 0, 1))
    snowline = 1080.0 + 160.0 * n1
    c = mix(c, snow, np.clip((Z - snowline) / 90.0, 0, 1) * np.clip(1.9 - slope, 0, 1))
    c = mix(c, sand, np.clip(1.0 - np.abs(Z - 1.5) / 4.0, 0, 1))
    c *= (0.9 + 0.2 * n2[..., None])
    return np.clip(c, 0, 1)


def make_mesh(name, verts, faces, colours=None):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts.tolist() if isinstance(verts, np.ndarray) else verts, [],
                   faces.tolist() if isinstance(faces, np.ndarray) else faces)
    me.update()
    for p in me.polygons:
        p.use_smooth = True
    if colours is not None:
        attr = me.color_attributes.new("farge", "FLOAT_COLOR", "POINT")
        rgba = np.ones((len(colours), 4), dtype=np.float32)
        rgba[:, :3] = colours
        attr.data.foreach_set("color", rgba.ravel())
        me.color_attributes.active_color = attr
    ob = bpy.data.objects.new(name, me)
    return ob


def grid_faces(ny, nx):
    i = np.arange(ny - 1)[:, None] * nx + np.arange(nx - 1)[None, :]
    return np.stack([i, i + 1, i + nx + 1, i + nx], axis=-1).reshape(-1, 4)


# ---------------------------------------------------------------- materialer

def fogged(mat, base_socket_from):
    """Blander materialets overflate mot dis etter avstand fra kameraet (luftperspektiv)."""
    nt = mat.node_tree
    out = nt.nodes["Material Output"]
    cam = nt.nodes.new("ShaderNodeCameraData")
    k = nt.nodes.new("ShaderNodeMath")
    k.operation = "DIVIDE"
    k.inputs[1].default_value = -FOG_DIST / math.log(2.0)
    nt.links.new(cam.outputs["View Distance"], k.inputs[0])
    e = nt.nodes.new("ShaderNodeMath")
    e.operation = "EXPONENT"
    nt.links.new(k.outputs[0], e.inputs[0])
    inv = nt.nodes.new("ShaderNodeMath")
    inv.operation = "SUBTRACT"
    inv.inputs[0].default_value = 1.0
    nt.links.new(e.outputs[0], inv.inputs[1])
    clamp = nt.nodes.new("ShaderNodeMath")
    clamp.operation = "MINIMUM"
    clamp.inputs[1].default_value = 0.66
    nt.links.new(inv.outputs[0], clamp.inputs[0])
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*lin(FOG), 1)
    em.inputs["Strength"].default_value = 1.0
    mix = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(clamp.outputs[0], mix.inputs[0])
    nt.links.new(base_socket_from, mix.inputs[1])
    nt.links.new(em.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs["Surface"])


def material(name, colour=None, rough=0.85, vertex=False, fog=True, spec=0.2):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Roughness"].default_value = rough
    b.inputs["Specular IOR Level"].default_value = spec
    if vertex:
        a = nt.nodes.new("ShaderNodeVertexColor")
        a.layer_name = "farge"
        nt.links.new(a.outputs["Color"], b.inputs["Base Color"])
    elif colour is not None:
        b.inputs["Base Color"].default_value = (*lin(colour), 1)
    if fog:
        fogged(m, b.outputs[0])
    return m


def water_material():
    m = bpy.data.materials.new("fjord")
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*lin((0.06, 0.10, 0.12)), 1)
    b.inputs["Roughness"].default_value = 0.06
    b.inputs["Specular IOR Level"].default_value = 0.5
    b.inputs["IOR"].default_value = 1.33
    # små krusninger
    tex = nt.nodes.new("ShaderNodeTexNoise")
    tex.inputs["Scale"].default_value = 0.9
    tex.inputs["Detail"].default_value = 6.0
    coord = nt.nodes.new("ShaderNodeTexCoord")
    mapn = nt.nodes.new("ShaderNodeMapping")
    mapn.inputs["Scale"].default_value = (0.08, 0.02, 0.08)
    nt.links.new(coord.outputs["Object"], mapn.inputs["Vector"])
    nt.links.new(mapn.outputs["Vector"], tex.inputs["Vector"])
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.08
    nt.links.new(tex.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    fogged(m, b.outputs[0])
    return m


# ---------------------------------------------------------------- små modeller samlet i én mesh

class Batch:
    """Samler mange små modeller i én mesh per materiale (raskt å bygge og rendre)."""

    def __init__(self):
        self.parts = {}

    def add(self, matname, verts, faces):
        vs, fs, n = self.parts.setdefault(matname, ([], [], [0]))
        vs.append(np.asarray(verts, dtype=float))
        fs.extend([[i + n[0] for i in f] for f in faces])
        n[0] += len(verts)

    def build(self, mats, collection, prefix):
        for name, (vs, fs, _) in self.parts.items():
            ob = make_mesh(f"{prefix}_{name}", np.concatenate(vs), fs)
            ob.data.materials.append(mats[name])
            collection.objects.link(ob)


def box(cx, cy, z0, sx, sy, sz, rot=0.0):
    c, s = math.cos(rot), math.sin(rot)
    vs = []
    for dz in (0, sz):
        for dx, dy in ((-sx, -sy), (sx, -sy), (sx, sy), (-sx, sy)):
            dx, dy = dx / 2, dy / 2
            vs.append((cx + dx * c - dy * s, cy + dx * s + dy * c, z0 + dz))
    fs = [[0, 3, 2, 1], [4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]]
    return vs, fs


def gable_roof(cx, cy, z0, sx, sy, rise, over, rot=0.0):
    """Saltak med mønet langs x (lokalt), utstikk `over`."""
    c, s = math.cos(rot), math.sin(rot)
    hx, hy = sx / 2 + over, sy / 2 + over
    pts = [(-hx, -hy, 0), (hx, -hy, 0), (hx, 0, rise), (-hx, 0, rise), (hx, hy, 0), (-hx, hy, 0)]
    vs = [(cx + x * c - y * s, cy + x * s + y * c, z0 + z) for x, y, z in pts]
    fs = [[0, 1, 2, 3], [3, 2, 4, 5], [0, 3, 5], [1, 4, 2]]
    return vs, fs


def cone(cx, cy, z0, r, hgt, n=7, rot=0.0):
    vs = [(cx + r * math.cos(rot + 2 * math.pi * i / n), cy + r * math.sin(rot + 2 * math.pi * i / n), z0)
          for i in range(n)]
    vs.append((cx, cy, z0 + hgt))
    fs = [[i, (i + 1) % n, n] for i in range(n)] + [list(range(n - 1, -1, -1))]
    return vs, fs


def blob(cx, cy, cz, r, rng, n_lat=5, n_lon=8, squash=0.8):
    """Ujevn klump (bladverk), en lav-poly kule med tilfeldig radius per punkt."""
    vs = [(cx, cy, cz + r * squash)]
    for i in range(1, n_lat):
        th = math.pi * i / n_lat
        for j in range(n_lon):
            ph = 2 * math.pi * j / n_lon
            rr = r * (0.75 + 0.45 * rng.random())
            vs.append((cx + rr * math.sin(th) * math.cos(ph), cy + rr * math.sin(th) * math.sin(ph),
                       cz + rr * math.cos(th) * squash))
    vs.append((cx, cy, cz - r * squash))
    fs = [[0, 1 + (j + 1) % n_lon, 1 + j] for j in range(n_lon)]
    for i in range(n_lat - 2):
        a, b = 1 + i * n_lon, 1 + (i + 1) * n_lon
        fs += [[a + j, a + (j + 1) % n_lon, b + (j + 1) % n_lon, b + j] for j in range(n_lon)]
    last, bot = 1 + (n_lat - 2) * n_lon, len(vs) - 1
    fs += [[last + j, last + (j + 1) % n_lon, bot] for j in range(n_lon)]
    return vs, fs


def spruce(batch, x, y, z, hgt, rng):
    """Gran: fem uregelmessige kranser, smalere oppover; to fargetoner så skogen ikke blir én flate."""
    tiers = 5
    mat = "gran" if rng.random() < 0.6 else "gran2"
    for k in range(tiers):
        r = hgt * (0.27 - 0.045 * k) * rng.uniform(0.85, 1.15)
        z0 = z + hgt * (0.08 + 0.16 * k)
        v, f = cone(x + rng.normal(0, 0.1), y + rng.normal(0, 0.1), z0, r, hgt * (0.36 - 0.03 * k),
                    n=9, rot=rng.random() * 6.28)
        batch.add(mat, v, f)


def birch(batch, x, y, z, hgt, rng, mat_leaf="bjorkelauv", detail=True):
    lean = rng.normal(0, 0.06, 2)
    v, f = box(x, y, z, hgt * 0.045, hgt * 0.045, hgt * 0.75, rot=rng.random())
    v = [(vx + lean[0] * (vz - z), vy + lean[1] * (vz - z), vz) for vx, vy, vz in v]
    batch.add("bjorkestamme", v, f)
    for k in range(5 + int(rng.random() * 4)):
        a = rng.random() * 6.28
        rr = hgt * (0.05 + 0.18 * rng.random())
        cz = z + hgt * (0.45 + 0.45 * rng.random())
        vb, fb = blob(x + rr * math.cos(a) + lean[0] * (cz - z), y + rr * math.sin(a) + lean[1] * (cz - z), cz,
                      hgt * (0.13 + 0.08 * rng.random()), rng, *((5, 8) if detail else (3, 5)))
        batch.add(mat_leaf, vb, fb)


# ---------------------------------------------------------------- scenen

def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for c in list(bpy.data.collections):
        bpy.data.collections.remove(c)


def setup_render(sc):
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = SAMPLES
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 4
    sc.render.resolution_x, sc.render.resolution_y = W, H
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.view_settings.view_transform = "AgX"
    sc.view_settings.look = "AgX - Medium High Contrast"
    sc.view_settings.exposure = 0.35


def setup_world(sc):
    if not sc.world:
        sc.world = bpy.data.worlds.new("himmel")
    w = sc.world
    w.use_nodes = True
    nt = w.node_tree
    for n in list(nt.nodes):
        if n.type != "OUTPUT_WORLD":
            nt.nodes.remove(n)
    out = [n for n in nt.nodes if n.type == "OUTPUT_WORLD"][0]
    coord = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(coord.outputs["Generated"], sep.inputs[0])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    cr = ramp.color_ramp
    cr.elements[0].position = 0.0
    cr.elements[0].color = (*lin((0.80, 0.72, 0.66)), 1)
    cr.elements[1].position = 0.75
    cr.elements[1].color = (*lin((0.34, 0.49, 0.70)), 1)
    e = cr.elements.new(0.06)
    e.color = (*lin((0.98, 0.80, 0.60)), 1)
    e = cr.elements.new(0.22)
    e.color = (*lin((0.72, 0.74, 0.78)), 1)
    # Generated z går fra 0 (ned) til 1 (opp) for verdenen; vi bruker bare øvre halvdel
    m = nt.nodes.new("ShaderNodeMapRange")
    m.inputs["From Min"].default_value = 0.5
    m.inputs["From Max"].default_value = 0.85
    nt.links.new(sep.outputs["Z"], m.inputs["Value"])
    nt.links.new(m.outputs["Result"], ramp.inputs["Fac"])
    bg = nt.nodes.new("ShaderNodeBackground")
    bg.inputs["Strength"].default_value = 1.0
    nt.links.new(ramp.outputs["Color"], bg.inputs["Color"])
    nt.links.new(bg.outputs[0], out.inputs["Surface"])


def add_sun(col):
    ld = bpy.data.lights.new("sol", "SUN")
    ld.energy = 5.5
    ld.color = lin((1.0, 0.80, 0.58))
    ld.angle = math.radians(1.5)
    ob = bpy.data.objects.new("sol", ld)
    ob.rotation_mode = "QUATERNION"
    ob.rotation_quaternion = (-SUN_DIR).to_track_quat("Z", "Y")
    col.objects.link(ob)
    # svakt fyllys fra himmelen på skyggesiden
    ld2 = bpy.data.lights.new("himmellys", "SUN")
    ld2.energy = 0.5
    ld2.color = lin((0.65, 0.75, 1.0))
    ob2 = bpy.data.objects.new("himmellys", ld2)
    ob2.rotation_euler = (math.radians(55), 0, math.radians(200))
    col.objects.link(ob2)


def ground_z(x, y):
    return float(height(np.array([x]), np.array([y]))[0])


def build_farm(batch, cx, cy, rot):
    """Et vestlandstun: våningshus, stabbur, fjøs/låve og eldhus, med torvtak. Returnerer pipas posisjon."""
    c, s = math.cos(rot), math.sin(rot)

    def place(lx, ly):
        x, y = cx + lx * c - ly * s, cy + lx * s + ly * c
        return x, y, ground_z(x, y)

    # (lokal x, y, lengde, bredde, vegghøyde, vegg, tak)
    houses = [
        (0, 0, 13, 7.5, 5.2, "laft", "torv"),          # våningshus
        (-20, 11, 19, 10, 6.5, "raudt", "torv"),       # fjøs og låve
        (11, 14, 5, 5, 3.2, "laft", "torv"),            # stabbur
        (14, -7, 6, 4.5, 2.8, "laft", "torv"),          # eldhus
    ]
    chimney = None
    for lx, ly, L, B, wh, wall, roof in houses:
        x, y, z = place(lx, ly)
        z0 = z - 1.0
        if lx == 11:                                   # stabburet står på stolper
            for px in (-1.6, 1.6):
                for py in (-1.6, 1.6):
                    v, f = box(x + px * c - py * s, y + px * s + py * c, z0, 0.35, 0.35, 2.2, rot)
                    batch.add("laft", v, f)
            z0 += 2.2
        v, f = box(x, y, z0, L, B, wh + 1.0 if lx != 11 else wh, rot)
        batch.add(wall, v, f)
        v, f = box(x, y, z - 1.2, L + 0.6, B + 0.6, 1.4, rot)    # grunnmur
        batch.add("grunnmur", v, f)
        top = z0 + (wh + 1.0 if lx != 11 else wh)
        v, f = gable_roof(x, y, top, L, B, B * 0.42, 0.6, rot)
        batch.add(roof, v, f)
        if lx == 0:                                   # pipe på våningshuset
            px, py = 2.5 * c, 2.5 * s
            v, f = box(x + px, y + py, top, 0.9, 0.9, B * 0.42 + 1.4, rot)
            batch.add("grunnmur", v, f)
            chimney = Vector((x + px, y + py, top + B * 0.42 + 1.6))
    # åker og eng rundt tunet (flate flekker litt over bakken) og hesjer
    for i, (lx, ly, sx, sy, matn) in enumerate([(-6, -30, 46, 22, "aker"), (26, -18, 30, 26, "eng"),
                                                 (-40, -14, 26, 34, "eng")]):
        nx, ny = 12, 10
        gx = np.linspace(-sx / 2, sx / 2, nx)
        gy = np.linspace(-sy / 2, sy / 2, ny)
        vs = []
        for yy in gy:
            for xx in gx:
                x, y, z = place(lx + xx, ly + yy)
                vs.append((x, y, z + 0.25))
        batch.add(matn, vs, grid_faces(ny, nx).tolist())
    for k in range(4):                                 # hesjer: lange, lave vegger med høy
        lx, ly = -2 + k * 6.5, -24 - (k % 2) * 4
        x, y, z = place(lx, ly)
        v, f = box(x, y, z, 14, 0.7, 1.9, rot + 0.15)
        batch.add("hoy", v, f)
    # steingard
    for k in range(30):
        lx, ly = -60 + k * 3.8, -46 + 1.5 * math.sin(k)
        x, y, z = place(lx, ly)
        v, f = box(x, y, z - 0.3, 3.4, 0.9, 1.1, rot + 0.05 * math.sin(k * 1.7))
        batch.add("grunnmur", v, f)
    return chimney


def scatter_trees(batch, rng, avoid):
    """Gran og bjørk i liene innen 5 km. Ikke på dyrket mark, i vann eller over tregrensen."""
    n = 12000 if PREVIEW else 42000
    xs = rng.uniform(-3200, 3200, n)
    ys = -100 + 6600 * rng.uniform(0, 1, n) ** 1.8
    zs = height(xs, ys)
    gx = (height(xs + 4, ys) - zs) / 4
    gy = (height(xs, ys + 4) - zs) / 4
    slope = np.hypot(gx, gy)
    dens = fbm(xs / 260.0, ys / 260.0, 3)
    ok = (zs > 8) & (zs < 520 + 60 * dens) & (slope < 1.1) & (dens > -0.05 + 0.25 * np.clip(-zs / 400 + 0.6, 0, 1))
    for x, y, z, d in zip(xs[ok], ys[ok], zs[ok], dens[ok]):
        if any((x - ax) ** 2 + (y - ay) ** 2 < r * r for ax, ay, r in avoid):
            continue
        scale = 1.0 + 0.0003 * y          # litt større langt unna, ellers forsvinner de
        if z > 300 or rng.random() < 0.35:
            birch(batch, x, y, z, rng.uniform(7, 12) * scale, rng, detail=False)
        else:
            spruce(batch, x, y, z, rng.uniform(10, 18) * scale, rng)


def birch_fine(batch, x, y, z, hgt, rng):
    """Bjørk på nært hold: tynn stamme, greiner som henger, og mange små blad (malt ser det ut som løv)."""
    lean = rng.normal(0, 0.05, 2)
    segs, sides = 24, 10
    vs = []
    for k in range(segs + 1):                              # stammen smalner oppover og bøyer litt
        z0 = z + hgt * k / segs
        r = hgt * 0.010 * (1.0 - 0.55 * k / segs)
        cx = x + lean[0] * (z0 - z) + 0.15 * math.sin(k * 0.7)
        cy = y + lean[1] * (z0 - z)
        vs += [(cx + r * math.cos(2 * math.pi * j / sides), cy + r * math.sin(2 * math.pi * j / sides), z0)
               for j in range(sides)]
    fs_w, fs_d = [], []
    for k in range(segs):
        for j in range(sides):
            q = [k * sides + j, k * sides + (j + 1) % sides, (k + 1) * sides + (j + 1) % sides, (k + 1) * sides + j]
            (fs_d if rng.random() < 0.18 else fs_w).append(q)   # svarte flekker i never
    batch.add("bjorkestamme", vs, fs_w)
    batch.add("never", vs, fs_d)
    leaves_v, leaves_f = [], []
    for b in range(18):
        a = rng.uniform(0, 2 * math.pi)
        zb = z + hgt * rng.uniform(0.55, 0.95)
        bx, by = x + lean[0] * (zb - z), y + lean[1] * (zb - z)
        reach = hgt * rng.uniform(0.12, 0.28)
        for t in np.linspace(0.15, 1.0, 9):               # greina går ut og henger ned
            px = bx + math.cos(a) * reach * t
            py = by + math.sin(a) * reach * t
            pz = zb + reach * (0.35 * t - 0.9 * t * t)
            for _ in range(46):
                lx, ly, lz = px + rng.normal(0, 0.32), py + rng.normal(0, 0.32), pz - abs(rng.normal(0, 0.65))
                s_ = rng.uniform(0.10, 0.18)
                o = rng.uniform(0, math.pi)
                n0 = len(leaves_v)
                leaves_v += [(lx - s_ * math.cos(o), ly - s_ * math.sin(o), lz),
                             (lx, ly, lz + s_ * 0.8),
                             (lx + s_ * math.cos(o), ly + s_ * math.sin(o), lz),
                             (lx, ly, lz - s_ * 0.8)]
                leaves_f.append([n0, n0 + 1, n0 + 2, n0 + 3])
    half = len(leaves_f) // 2
    order = rng.permutation(len(leaves_f))
    batch.add("bjorkelauv_naer", leaves_v, [leaves_f[i] for i in order[:half]])
    batch.add("bjorkelauv_naer2", leaves_v, [leaves_f[i] for i in order[half:]])


def build_foreground(batch, rng, cam):
    """Bjørker på en knaus rett foran kameraet: kronene rammer inn hjørnene oppe, stammene går ut nederst."""
    for x, y, hh in ((-17.0, 28, 25), (-22, 36, 29), (20.5, 27, 24)):
        birch_fine(batch, cam.x + x, cam.y + y, cam.z - 17.0, hh, rng)


def main():
    clear()
    sc = bpy.context.scene
    setup_render(sc)
    setup_world(sc)

    land = bpy.data.collections.new("land")
    near = bpy.data.collections.new("forgrunn")
    sc.collection.children.link(land)
    sc.collection.children.link(near)

    mats = {
        "terreng": material("terreng", vertex=True, rough=0.9, spec=0.1),
        "gran": material("gran", (0.11, 0.19, 0.10), 0.9),
        "gran2": material("gran2", (0.15, 0.23, 0.12), 0.9),
        "bjorkestamme": material("bjorkestamme", (0.80, 0.78, 0.72), 0.8),
        "bjorkelauv": material("bjorkelauv", (0.86, 0.60, 0.15), 0.8),
        "bjorkelauv_naer": material("bjorkelauv_naer", (0.82, 0.55, 0.12), 0.7, fog=False),
        "laft": material("laft", (0.27, 0.17, 0.10), 0.9),
        "raudt": material("raudt", (0.50, 0.14, 0.09), 0.85),
        "grunnmur": material("grunnmur", (0.45, 0.44, 0.42), 0.95),
        "torv": material("torv", (0.36, 0.40, 0.16), 1.0),
        "aker": material("aker", (0.78, 0.66, 0.32), 0.95),
        "eng": material("eng", (0.44, 0.56, 0.22), 0.95),
        "hoy": material("hoy", (0.62, 0.56, 0.30), 1.0),
        "gras": material("gras", (0.55, 0.50, 0.22), 1.0, fog=False),
    }
    # forgrunnens stammer uten dis
    mats_near = dict(mats)
    mats_near["bjorkestamme"] = material("bjorkestamme_naer", (0.80, 0.78, 0.72), 0.8, fog=False)
    mats_near["never"] = material("never", (0.12, 0.11, 0.10), 0.9, fog=False)
    mats_near["bjorkelauv_naer2"] = material("bjorkelauv_naer2", (0.62, 0.40, 0.08), 0.75, fog=False)

    X, Y, Z = terrain_grid()
    cols = ground_colours(X, Y, Z)
    verts = np.stack([X, Y, Z], -1).reshape(-1, 3)
    terr = make_mesh("terreng", verts, grid_faces(*Z.shape), cols.reshape(-1, 3))
    terr.data.materials.append(mats["terreng"])
    land.objects.link(terr)

    wv = [(-6000, -400, 0), (6000, -400, 0), (6000, 14000, 0), (-6000, 14000, 0)]
    water = make_mesh("fjord", wv, [[0, 1, 2, 3]])
    water.data.materials.append(water_material())
    land.objects.link(water)

    add_sun(sc.collection)

    # kameraet står i lia på venstre side, ser innover og litt ned mot fjorden
    cam_xy = (-470.0, -260.0)
    cz = ground_z(*cam_xy) + 95.0
    cam_pos = Vector((cam_xy[0], cam_xy[1], cz))
    target = Vector((valley_center(5500) + 380, 5500, -60))
    cd = bpy.data.cameras.new("kamera")
    cd.lens = 28
    cd.clip_start = 0.5
    cd.clip_end = 40000.0
    cd.sensor_width = 36
    cam = bpy.data.objects.new("kamera", cd)
    cam.location = cam_pos
    cam.rotation_mode = "QUATERNION"
    cam.rotation_quaternion = (target - cam_pos).to_track_quat("-Z", "Y")
    sc.collection.objects.link(cam)
    sc.camera = cam
    bpy.context.view_layer.update()

    farm_xy = FARM
    farm_rot = -0.35
    rng = np.random.default_rng(7)
    batch = Batch()
    chimney = build_farm(batch, farm_xy[0], farm_xy[1], farm_rot)
    scatter_trees(batch, rng, [(farm_xy[0], farm_xy[1], 85.0), (cam_xy[0], cam_xy[1], 70.0)])
    batch.build(mats, land, "land")

    fb = Batch()
    build_foreground(fb, np.random.default_rng(11), cam_pos)
    fb.build(mats_near, near, "naer")

    # posisjoner i bildet (0–1, y nedover) til Godot
    def screen(p):
        v = world_to_camera_view(sc, cam, p)
        return [round(v.x, 4), round(1.0 - v.y, 4)]

    mist = screen(Vector((valley_center(3500), 3500, 0)))
    info = {
        "size": [W, H],
        "view": [1920.0 / 2240.0, 1080.0 / 1260.0],
        "chimney": screen(chimney),
        "mist_y": mist[1],
        "horizon_y": screen(Vector((valley_center(12000), 12000, 900)))[1],
    }

    vl = sc.view_layers[0]
    # 1) landskapet uten forgrunnen
    vl.layer_collection.children["forgrunn"].exclude = True
    sc.render.film_transparent = False
    sc.render.filepath = os.path.join(TMP, "bakgrunn_raw.png")
    bpy.ops.render.render(write_still=True)
    # 2) forgrunnen alene, gjennomsiktig
    vl.layer_collection.children["forgrunn"].exclude = False
    vl.layer_collection.children["land"].exclude = True
    sc.render.film_transparent = True
    sc.render.filepath = os.path.join(TMP, "forgrunn_raw.png")
    bpy.ops.render.render(write_still=True)

    # 3) himmelmasken: bare alfa trengs, så få sampler holder
    vl.layer_collection.children["forgrunn"].exclude = True
    vl.layer_collection.children["land"].exclude = False
    sc.cycles.samples = 4
    sc.cycles.use_denoising = False
    sc.render.filepath = os.path.join(TMP, "himmel_raw.png")
    bpy.ops.render.render(write_still=True)
    sky = _load(os.path.join(TMP, "himmel_raw.png"))
    m = 1.0 - sky[..., 3]
    _save(os.path.join(OUT, "himmel.png"), np.dstack([m, m, m, np.ones_like(m)]).astype(np.float32))

    post(os.path.join(TMP, "bakgrunn_raw.png"), os.path.join(OUT, "bakgrunn.png"), alpha=False)
    post(os.path.join(TMP, "forgrunn_raw.png"), os.path.join(OUT, "forgrunn.png"), alpha=True)
    with open(os.path.join(OUT, "title.json"), "w", encoding="utf-8") as fh:
        json.dump(info, fh, indent=1)
    print("TITLE", OUT, info)


# ---------------------------------------------------------------- malt etterbehandling

def _load(path):
    img = bpy.data.images.load(path)
    w, h = img.size
    a = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(a)
    bpy.data.images.remove(img)
    return a.reshape(h, w, 4)[::-1]      # Blender lagrer nederste rad først


def _save(path, a):
    h, w = a.shape[:2]
    img = bpy.data.images.new("ut", w, h, alpha=True)
    img.pixels.foreach_set(np.ascontiguousarray(a[::-1]).ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def _box(a, k):
    """Gjennomsnitt i et (2k+1)²-vindu (integralbilde)."""
    p = np.pad(a, ((k + 1, k), (k + 1, k)) + ((0, 0),) * (a.ndim - 2), mode="edge")
    s = p.cumsum(0).cumsum(1)
    n = 2 * k + 1
    return (s[n:, n:] - s[:-n, n:] - s[n:, :-n] + s[:-n, :-n]) / (n * n)


def kuwahara(rgb, r):
    """Kuwahara-filter: hvert punkt tar fargen fra det roligste av fire nabofelt (penselflater)."""
    lum = rgb @ np.array([0.299, 0.587, 0.114])
    m = _box(rgb, r)
    m2 = _box(lum * lum, r)
    ml = _box(lum, r)
    var = m2 - ml * ml
    h, w = lum.shape
    best = np.full((h, w), np.inf)
    out = np.zeros_like(rgb)
    pv = np.pad(var, r, mode="edge")
    pm = np.pad(m, ((r, r), (r, r), (0, 0)), mode="edge")
    for dy in (-r, r):
        for dx in (-r, r):
            v = pv[r + dy:r + dy + h, r + dx:r + dx + w]
            c = pm[r + dy:r + dy + h, r + dx:r + dx + w]
            take = v < best
            best = np.where(take, v, best)
            out[take] = c[take]
    return out


def post(src, dst, alpha):
    a = _load(src)
    rgb, al = a[..., :3], a[..., 3]
    r = max(1, round(3 * a.shape[0] / 1260))
    painted = kuwahara(rgb, r)
    # lerret: svak, fast struktur
    h, w = al.shape
    yy, xx = np.mgrid[0:h, 0:w]
    canvas = 0.5 + 0.5 * np.sin(xx * 1.7 + np.sin(yy * 0.31) * 2) * np.sin(yy * 1.9 + np.sin(xx * 0.27) * 2)
    painted = painted * (0.975 + 0.05 * canvas[..., None])
    if not alpha:
        # svak vignett
        cx, cy = (xx / w - 0.5) * 1.2, (yy / h - 0.45)
        vig = 1.0 - 0.32 * np.clip(cx * cx + cy * cy * 1.6, 0, 1)
        painted *= vig[..., None]
        al = np.ones_like(al)
    else:
        # kantene i bladverket mjukes, men fargen under halvgjennomsiktige punkter beholdes
        al = np.clip(_box(al, 1) * 1.1, 0, 1)
    out = np.concatenate([np.clip(painted, 0, 1), al[..., None]], -1).astype(np.float32)
    _save(dst, out)


if __name__ == "__main__":
    main()
