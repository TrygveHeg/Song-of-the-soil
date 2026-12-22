"""Tittelbildet til hovedmenyen: en vestlandsdal om høsten i morgensol, med fjord, gard, hesjer og bjørk.

Kjør (Blender 5.2):
  "E:/Program Files/Blender Foundation/Blender 5.2/blender.exe" --background --python tools/blender/build_title.py -- [--preview] [--out mappe]
  eller: python3 tools/blender/build_title.py --preview   (med pakken bpy installert)

Skriver til game/assets/title/:
  bakgrunn.png  landskapet (himmel, fjell, fjord, gard), malt med samme filter som portrettene skal få
  bakgrunn_sol.png  samme landskap i klarvær med sola bak fjellet innerst; menyen glir mellom de to
  stamme.png    bjørkestammene i forgrunnen (står stille)
  kvist.png     greinene og hengekvistene uten løv (svaier)
  blad.png, blad_sol.png  løvet i vanlig lys og i motlys (svaier med kvistene, faller av over tid)
  blad_id.png   når hvert bladknippe faller: rekkefølgen som 16 bit i rødt og grønt
  boy.png       rødt = hvor bøyelig greina er her, grønt = stammen ligger foran løvet
  blad.json     synlige bladknipper i den rekkefølgen de faller, 8 byte hver (base64): x, y (uint16, 0–65535), r, g, b, 0
  skystoy.png   sømløs støy som skyene, vindkastene og glitteret i menyen lages av
  himmel.png    rødt = himmel (skyene havner bak fjellene), grønt = vann (solglitter)
  title.json    skjermposisjoner (0–1) til pipa på våningshuset (røyk), sola, tåkebandet over fjorden og bildeformatet

Alt er prosedyrisk og deterministisk (fast seed). Ingen eksterne modeller eller teksturer.
1 Blender-enhet = 1 meter. Kameraet ser innover dalen (+y). Sola står lavt i sørøst (venstre bak).
"""
import base64
import json
import math
import os
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import trees_real as trees  # noqa: E402  (ligger ved siden av dette skriptet)
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
PREVIEW = "--preview" in argv
# --only bakgrunn,sol,forgrunn,himmel,skyer: rendrer bare disse lagene på nytt; de andre filene røres ikke.
# forgrunn = alle bjørkelagene (stamme, kvist, blad, bladsol, data), som også kan velges hver for seg.
# --post: gjør etterbehandlingen på nytt fra forrige rendring, uten å rendre lagene i --only
ONLY = set(argv[argv.index("--only") + 1].split(",")) if "--only" in argv else {"bakgrunn", "sol", "forgrunn", "himmel", "skyer"}
if "forgrunn" in ONLY:
    ONLY |= {"stamme", "kvist", "blad", "bladsol", "data"}
POST_ONLY = "--post" in argv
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


# klarværsversjonen: sola står i skaret innerst i dalen, lavt over fjellet (skjermposisjon 0–1 i hele bildet)
SUN_SCREEN = (0.4655, 0.312)
SUN_LIFT = math.radians(4.0)    # lampa står litt høyere enn sola vises, ellers ligger hele dalen i skyggen av fjellet
FOG_SUN = (0.74, 0.62, 0.58)    # disen er gyllen i motlys
FOG_NODES = []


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
    FOG_NODES.append(em)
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
    sc.cycles.transparent_max_bounces = 16      # blad og nåler er kort med gjennomsiktighet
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
    return ob, ob2


def clear_weather(sc, cam, sun, fill, water):
    """Klarvær i motlys: sola bak fjellet innerst, klar himmel som gløder rundt sola, og gyllen dis."""
    fr = cam.data.view_frame(scene=sc)          # hjørnene: oppe høyre, nede høyre, nede venstre, oppe venstre
    px = fr[3].lerp(fr[0], SUN_SCREEN[0])
    py = fr[3].lerp(fr[2], SUN_SCREEN[1])
    d = (cam.matrix_world.to_3x3() @ Vector((px.x, py.y, fr[0].z))).normalized()     # mot sola
    flat = Vector((d.x, d.y, 0)).normalized()
    elev = math.asin(d.z) + SUN_LIFT
    to_sun = flat * math.cos(elev) + Vector((0, 0, math.sin(elev)))
    sun.rotation_quaternion = to_sun.to_track_quat("Z", "Y")
    sun.data.energy = 3.6
    # sola lyser ikke på vannet: solstripa på fjorden lages levende i title_land.gdshader
    no_sun = bpy.data.collections.new("uten_sol")
    no_sun.objects.link(water)
    no_sun.collection_objects[0].light_linking.link_state = "EXCLUDE"
    sun.light_linking.receiver_collection = no_sun
    sun.data.color = lin((1.0, 0.74, 0.46))
    fill.data.energy = 0.45
    for em in FOG_NODES:
        em.inputs["Color"].default_value = (*lin(FOG_SUN), 1)
    nt = sc.world.node_tree
    ramp = [n for n in nt.nodes if n.type == "VALTORGB"][0].color_ramp
    for e, c in zip(ramp.elements, ((1.0, 0.62, 0.26), (0.96, 0.66, 0.36), (0.70, 0.62, 0.62), (0.22, 0.38, 0.64))):
        e.color = (*lin(c), 1)
    rng_node = [n for n in nt.nodes if n.type == "MAP_RANGE"][0]     # hele overgangen fra horisonten og opp til 40°
    rng_node.inputs["From Min"].default_value = 0.05
    rng_node.inputs["From Max"].default_value = 0.65
    # gløden rundt sola: potens av cosinus til vinkelen fra solretningen
    bg = [n for n in nt.nodes if n.type == "BACKGROUND"][0]
    base = bg.inputs["Color"].links[0].from_socket
    geo = nt.nodes.new("ShaderNodeTexCoord")
    dot = nt.nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    dot.inputs[1].default_value = d
    nt.links.new(geo.outputs["Generated"], dot.inputs[0])
    # Generated for verdenen er retningen selv (−1..1) i Cycles
    for power, colour in ((12.0, (0.55, 0.20, 0.03)), (140.0, (1.3, 0.62, 0.14))):
        pw = nt.nodes.new("ShaderNodeMath")
        pw.operation = "POWER"
        pw.use_clamp = True
        pw.inputs[1].default_value = power
        nt.links.new(dot.outputs["Value"], pw.inputs[0])
        mul = nt.nodes.new("ShaderNodeVectorMath")
        mul.operation = "SCALE"
        mul.inputs[0].default_value = colour
        nt.links.new(pw.outputs[0], mul.inputs["Scale"])
        add = nt.nodes.new("ShaderNodeVectorMath")
        add.operation = "ADD"
        nt.links.new(base, add.inputs[0])
        nt.links.new(mul.outputs[0], add.inputs[1])
        base = add.outputs[0]
    nt.links.new(base, bg.inputs["Color"])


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


def scatter_trees(rng, avoid, variants, collection):
    """Gran og bjørk i liene innen 6,5 km som instanser av noen få ferdige trær (Geometry Nodes).
    Ikke på dyrket mark, i vann eller over tregrensen. Bjørk høyere oppe og innimellom granene."""
    n = 80000 if PREVIEW else 320000
    xs = rng.uniform(-3200, 3200, n)
    ys = -100 + 6600 * rng.uniform(0, 1, n) ** 1.8
    zs = height(xs, ys)
    gx = (height(xs + 4, ys) - zs) / 4
    gy = (height(xs, ys + 4) - zs) / 4
    slope = np.hypot(gx, gy)
    dens = fbm(xs / 260.0, ys / 260.0, 3)
    ok = (zs > 8) & (zs < 520 + 60 * dens) & (slope < 1.1) & (dens > -0.05 + 0.25 * np.clip(-zs / 400 + 0.6, 0, 1))
    ok &= rng.random(n) < np.clip((dens + 0.15) * 2.2, 0.08, 1.0)     # tette holt og glisne lier, ikke jevnt strødd
    for ax, ay, r in avoid:
        ok &= (xs - ax) ** 2 + (ys - ay) ** 2 >= r * r
    xs, ys, zs = xs[ok], ys[ok], zs[ok]
    k = len(xs)
    is_birch = (zs > 300) | (rng.random(k) < 0.35)
    n_spruce, n_birch = variants
    var = np.where(is_birch, n_spruce + rng.integers(0, n_birch, k), rng.integers(0, n_spruce, k))
    grow = 1.0 + 0.0003 * ys          # litt større langt unna, ellers forsvinner de
    size = np.where(is_birch, rng.uniform(7, 12, k) / 16.0, rng.uniform(10, 20, k) / 18.0) * grow
    pts = np.stack([xs, ys, zs - 0.3], 1)
    trees.scatter_instances("skog", pts, var, rng.uniform(0, 2 * math.pi, k), size, VARIANTS, collection)
    return k


VARIANTS = None


def make_variants(mats):
    """Noen få ferdige trær i lav detalj som skogen settes sammen av: grantrær (høyde 18) og bjørker (høyde 16)."""
    global VARIANTS
    VARIANTS = bpy.data.collections.new("trevarianter")       # ikke koblet til scenen: brukes bare av instansene
    n_spruce, n_birch = (3, 2) if PREVIEW else (6, 4)
    for i in range(n_spruce):
        c = bpy.data.collections.new(f"v{i:02d}_gran")
        VARIANTS.children.link(c)
        bark, needles = trees.spruce(100 + i, 18.0, detail=0.5)
        trees.make_object(f"gran{i}_stamme", bark, mats["granbark"], c)
        trees.make_object(f"gran{i}_naal", needles, mats["naal"], c)
    for i in range(n_birch):
        c = bpy.data.collections.new(f"v{n_spruce + i:02d}_bjork")
        VARIANTS.children.link(c)
        bark, leaf = trees.birch(200 + i, 16.0, detail=0.45, leaves=0.8)
        trees.make_object(f"bjork{i}_stamme", bark, mats["never"], c)
        trees.make_object(f"bjork{i}_blad", leaf, mats["blad"], c)
    return n_spruce, n_birch

def build_foreground(cam, mats, collection):
    """Tre hengebjørker på en knaus rett foran kameraet, i full detalj: kronene rammer inn hjørnene oppe,
    stammene går ut nederst. Uten dis (de står nær). Returnerer {"stamme"/"kvist"/"blad": [objekter]}."""
    parts = {"stamme": [], "kvist": [], "blad": []}
    for k, (x, y, hh) in enumerate(((-13.5, 28, 24), (-18.5, 36, 27), (22.5, 28, 22))):
        geos = trees.birch(11 + k * 7, hh, detail=1.0, leaves=1.0, split=True)
        for nm, geo in zip(parts, geos):
            ob = trees.make_object(f"naerbjork{k}_{nm}", geo, mats["blad_naer" if nm == "blad" else "never_naer"], collection)
            ob.location = (cam.x + x, cam.y + y, cam.z - 17.0)
            ob.rotation_euler = (0, 0, k * 2.1)
            parts[nm].append(ob)
    # hvert bladknippe (fire punkter) får sitt eget nummer
    base = 1
    for ob in parts["blad"]:
        n = len(ob.data.vertices)
        a = ob.data.attributes.new("nr", "FLOAT", "POINT")
        a.data.foreach_set("value", (base + np.arange(n) // 4).astype(np.float32))
        base += n // 4
    print("BLADKNIPPER", base - 1)
    return parts


def data_material(name, attribute, channel, tex=None):
    """Lyser med verdien av en punktegenskap (flyttall, uten lys og skygge); alfa fra bladteksturen."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    at = nt.nodes.new("ShaderNodeAttribute")
    at.attribute_name = attribute
    value = at.outputs[channel] if channel != "Blue" else None
    if value is None:
        sep = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(at.outputs["Color"], sep.inputs["Color"])
        value = sep.outputs["Blue"]
    em = nt.nodes.new("ShaderNodeEmission")
    nt.links.new(value, em.inputs["Color"])
    surf = em.outputs[0]
    if tex:
        im = nt.nodes.new("ShaderNodeTexImage")
        im.image = tex
        tsp = nt.nodes.new("ShaderNodeBsdfTransparent")
        cut = nt.nodes.new("ShaderNodeMath")        # hard kant: aldri en blanding av to numre
        cut.operation = "GREATER_THAN"
        cut.inputs[1].default_value = 0.4
        nt.links.new(im.outputs["Alpha"], cut.inputs[0])
        mix = nt.nodes.new("ShaderNodeMixShader")
        nt.links.new(cut.outputs[0], mix.inputs[0])
        nt.links.new(tsp.outputs[0], mix.inputs[1])
        nt.links.new(surf, mix.inputs[2])
        surf = mix.outputs[0]
    nt.links.new(surf, out.inputs["Surface"])
    return m


def render(sc, name, data=False, samples=1):
    """Rendrer til TMP. data: rå flyttall (EXR), uten støyfjerning; én sampel når verdier ikke kan blandes."""
    path = raw(name, data)
    if POST_ONLY:
        return path
    keep = (sc.cycles.samples, sc.cycles.use_denoising, sc.cycles.transparent_max_bounces)
    if data:
        sc.cycles.samples, sc.cycles.use_denoising, sc.cycles.transparent_max_bounces = samples, False, 128
        sc.cycles.use_adaptive_sampling = False
        sc.render.image_settings.file_format = "OPEN_EXR"
        sc.render.image_settings.color_depth = "32"
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    sc.cycles.samples, sc.cycles.use_denoising, sc.cycles.transparent_max_bounces = keep
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_depth = "8"
    return path


def raw(name, data=False):
    return os.path.join(TMP, name + ("_raw.exr" if data else "_raw.png"))


def out(name):
    return os.path.join(OUT, name)


def main():
    if "skyer" in ONLY:
        cloud_noise()
    if ONLY <= {"skyer", "ingen"}:
        return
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
        "never": trees.bark_material("never", fogged),
        "never_naer": trees.bark_material("never_naer", band_scale=2.6),
        "granbark": trees.plain_bark_material("granbark", (0.20, 0.17, 0.15), fogged),
        "blad": trees.leaf_material("blad", trees.birch_cluster_texture(), 0.5, fogged),
        "blad_naer": trees.leaf_material("blad_naer", trees.birch_cluster_texture(), 0.5),
        "naal": trees.leaf_material("naal", trees.spruce_twig_texture(), 0.15, fogged, rough=0.7),
        "laft": material("laft", (0.27, 0.17, 0.10), 0.9),
        "raudt": material("raudt", (0.50, 0.14, 0.09), 0.85),
        "grunnmur": material("grunnmur", (0.45, 0.44, 0.42), 0.95),
        "torv": material("torv", (0.36, 0.40, 0.16), 1.0),
        "aker": material("aker", (0.78, 0.66, 0.32), 0.95),
        "eng": material("eng", (0.44, 0.56, 0.22), 0.95),
        "hoy": material("hoy", (0.62, 0.56, 0.30), 1.0),
    }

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

    sun, fill = add_sun(sc.collection)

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
    batch.build(mats, land, "land")
    variants = make_variants(mats)
    count = scatter_trees(rng, [(farm_xy[0], farm_xy[1], 85.0), (cam_xy[0], cam_xy[1], 70.0)], variants, land)
    print("TRÆR", count)
    parts = build_foreground(cam_pos, mats, near)

    # posisjoner i bildet (0–1, y nedover) til Godot
    def screen(p):
        v = world_to_camera_view(sc, cam, p)
        return [round(v.x, 4), round(1.0 - v.y, 4)]

    mist = screen(Vector((valley_center(3500), 3500, 0)))
    info = {
        "size": [W, H],
        "view": [1920.0 / 2240.0, 1080.0 / 1260.0],
        "chimney": screen(chimney),
        "sun": list(SUN_SCREEN),
        "mist_y": mist[1],
        "horizon_y": screen(Vector((valley_center(12000), 12000, 900)))[1],
    }

    vl = sc.view_layers[0]
    near_lc, land_lc = vl.layer_collection.children["forgrunn"], vl.layer_collection.children["land"]

    def show(camera=(), gone=()):
        """Hvilke bjørkedeler kameraet ser; resten kaster bare skygge (gone: er ikke med i det hele tatt)."""
        for nm, obs in parts.items():
            for ob in obs:
                ob.hide_render = nm in gone
                ob.visible_camera = nm in camera

    # 1) landskapet uten forgrunnen, i vanlig vær
    near_lc.exclude = True
    sc.render.film_transparent = False
    if "bakgrunn" in ONLY:
        post(render(sc, "bakgrunn"), out("bakgrunn.png"), alpha=False)

    # 2) himmel og vann: bare masker trengs, så få sampler holder
    sc.render.film_transparent = True
    if "himmel" in ONLY:
        keep = sc.cycles.samples
        sc.cycles.samples, sc.cycles.use_denoising = 4, False
        sky = 1.0 - _load(render(sc, "himmel"))[..., 3]
        for ob in land.objects:
            ob.is_holdout = ob is not water
        wet = _load(render(sc, "vann"))[..., 3]
        wet *= np.clip(_box(wet.astype(np.float64), 4) * 6.0 - 1.6, 0, 1)       # bort med enkeltprikker mellom trærne
        for ob in land.objects:
            ob.is_holdout = False
        sc.cycles.samples, sc.cycles.use_denoising = keep, True
        _save(out("himmel.png"), np.dstack([sky, wet, np.zeros_like(sky), np.ones_like(sky)]).astype(np.float32))

    # 3) bjørkene i lag, gjennomsiktig
    near_lc.exclude = False
    land_lc.exclude = True
    if "stamme" in ONLY:
        show(camera=("stamme",))
        post(render(sc, "stamme"), out("stamme.png"), alpha=True)
    if "kvist" in ONLY:
        show(camera=("kvist",), gone=("blad",))
        post(render(sc, "kvist"), out("kvist.png"), alpha=True)
    if "blad" in ONLY:
        show(camera=("blad",))
        post(render(sc, "blad"), out("blad.png"), alpha=True)
    if "data" in ONLY:
        tex = trees.birch_cluster_texture()
        swap = {}

        def use(nm, mat):
            for ob in parts[nm]:
                swap.setdefault(ob, ob.data.materials[0])
                ob.data.materials[0] = mat

        # stammen lyser med 1, resten med 0 (egenskapen «ingen» finnes ikke): lys = stammen ligger ytterst
        for ob in parts["stamme"]:
            ob.data.attributes.new("en", "FLOAT", "POINT").data.foreach_set("value", np.ones(len(ob.data.vertices), np.float32))
        use("stamme", data_material("foran_stamme", "en", "Fac"))
        use("kvist", data_material("foran_kvist", "ingen", "Fac"))
        use("blad", data_material("foran_blad", "ingen", "Fac", tex))
        show(camera=("stamme", "kvist", "blad"))
        front = np.clip(_load(render(sc, "foran", data=True, samples=8))[..., 0], 0, 1)
        use("blad", data_material("nr", "nr", "Fac", tex))
        show(camera=("blad",), gone=("kvist", "stamme"))
        ids = _load(render(sc, "nr", data=True))
        use("blad", data_material("boy_blad", "farge", "Alpha", tex))
        use("kvist", data_material("boy_kvist", "farge", "Blue"))
        show(camera=("blad", "kvist"), gone=("stamme",))
        flex = _load(render(sc, "boy", data=True))
        for ob, mat in swap.items():
            ob.data.materials[0] = mat
        leaf_data(ids, flex, front)

    # 4) klarvær i motlys (endrer lys og himmel, derfor til slutt)
    clear_weather(sc, cam, sun, fill, water)
    if "bladsol" in ONLY:
        show(camera=("blad",))
        post(render(sc, "blad_sol"), out("blad_sol.png"), alpha=True)
    if "sol" in ONLY:
        near_lc.exclude = True
        land_lc.exclude = False
        sc.render.film_transparent = False
        post(render(sc, "bakgrunn_sol"), out("bakgrunn_sol.png"), alpha=False)

    with open(out("title.json"), "w", encoding="utf-8") as fh:
        json.dump(info, fh, indent=1)
    print("TITLE", OUT, info)


def cloud_noise(n=1024):
    """Sømløs støy til skyene. Rødt: bulkete skyformer (Perlin × Worley), grønt: fine kanter (Worley i flere
    størrelser), blått: store, myke variasjoner."""
    rng = np.random.default_rng(404)
    yy, xx = (np.mgrid[0:n, 0:n] + 0.5) / n

    def perlin(freq):
        ang = rng.uniform(0, 2 * math.pi, (freq, freq))
        x, y = xx * freq, yy * freq
        xi, yi = x.astype(int), y.astype(int)
        fx, fy = x - xi, y - yi

        def corner(dx, dy):
            a = ang[(yi + dy) % freq, (xi + dx) % freq]
            return np.cos(a) * (fx - dx) + np.sin(a) * (fy - dy)

        u, v = (f * f * f * (f * (f * 6 - 15) + 10) for f in (fx, fy))
        top = corner(0, 0) * (1 - u) + corner(1, 0) * u
        low = corner(0, 1) * (1 - u) + corner(1, 1) * u
        return (top * (1 - v) + low * v) * 1.4

    def worley(freq):
        """1 midt i en bulk, 0 mellom bulkene."""
        px, py = rng.random((2, freq, freq))
        x, y = xx * freq, yy * freq
        xi, yi = x.astype(int), y.astype(int)
        best = np.full((n, n), 9.0)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                cx, cy = (xi + dx) % freq, (yi + dy) % freq
                best = np.minimum(best, (xi + dx + px[cy, cx] - x) ** 2 + (yi + dy + py[cy, cx] - y) ** 2)
        return 1.0 - np.clip(np.sqrt(best), 0, 1)

    def layers(fn, freq, octaves, gain=0.5):
        s, amp, tot = 0.0, 1.0, 0.0
        for o in range(octaves):
            s = s + amp * fn(freq * 2 ** o)
            tot += amp
            amp *= gain
        return s / tot

    def norm(a):
        lo, hi = np.percentile(a, (0.5, 99.5))
        return np.clip((a - lo) / (hi - lo), 0, 1)

    bulk = layers(worley, 7, 4)
    shape = norm(0.62 * norm(layers(perlin, 4, 7, 0.55)) + 0.38 * norm(bulk))
    edge = norm(0.6 * layers(worley, 10, 4, 0.6) + 0.4 * norm(layers(perlin, 12, 5, 0.6)))
    wide = norm(layers(perlin, 3, 4, 0.45))
    _save(out("skystoy.png"), np.dstack([shape, edge, wide, np.ones((n, n))]).astype(np.float32))


def leaf_data(ids, flex, front):
    """Lager blad_id.png, blad.bin og boy.png av de rå datalagene."""
    nr = np.where(ids[..., 3] > 0.5, np.round(ids[..., 0]), 0).astype(np.int64)
    h, w = nr.shape
    seen, inv, count = np.unique(nr, return_inverse=True, return_counts=True)
    inv = inv.reshape(h, w)
    yy, xx = np.mgrid[0:h, 0:w]
    cx = np.bincount(inv.ravel(), xx.ravel()) / count
    cy = np.bincount(inv.ravel(), yy.ravel()) / count
    # rekkefølgen er tilfeldig, men litt klumpet: noen greiner blir tidlig bare, andre holder lenge på løvet
    rng = np.random.default_rng(91)
    when = rng.random(len(seen)) + 0.35 * fbm(cx * 9.0 / w, cy * 9.0 / w, 2)
    rgb = _load(out("blad.png"))[..., :3]
    col = np.stack([np.bincount(inv.ravel(), rgb[..., c].ravel()) / count for c in range(3)], 1)
    # knipper som er nesten svarte av skygge eller bare noen få piksler, går først: når krona er glissen, ser de ut som rusk
    when -= 0.55 * np.clip((0.42 - col.max(1)) / 0.3, 0, 1) + 0.25 * np.clip((14 - count) / 12.0, 0, 1)
    leafy = seen > 0
    order = np.argsort(np.where(leafy, when, np.inf))[: int(leafy.sum())]
    n = len(order)
    assert n < 65535
    rank = np.zeros(len(seen), dtype=np.int64)
    rank[order] = 1 + (np.arange(n) * 65533) // max(n - 1, 1)       # 0 = ikke blad, 1..65534 = tidspunktet
    code = rank[inv]
    # de malte bladene er litt større enn masken: fyll ut fra nærmeste nabo noen piksler
    for _ in range(5):
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            code = np.where(code == 0, np.roll(code, (dy, dx), (0, 1)), code)
    code[code == 0] = 65534
    _save(out("blad_id.png"), np.dstack([(code >> 8) / 255.0, (code & 255) / 255.0, np.zeros((h, w)), np.ones((h, w))]).astype(np.float32))
    # fargen på hvert knippe fra det rendrede løvet (de lyseste, for skyggesida er nesten svart)
    col = col[order]
    lum = col.max(1, keepdims=True)
    col = np.clip(col / np.maximum(lum, 0.05) * np.maximum(lum, 0.62), 0, 1)
    rec = np.zeros(n, dtype=[("x", "<u2"), ("y", "<u2"), ("c", "u1", 4)])
    rec["x"] = cx[order] / w * 65535
    rec["y"] = cy[order] / h * 65535
    rec["c"][:, :3] = col * 255
    with open(out("blad.json"), "w", encoding="utf-8") as fh:
        json.dump({"count": n, "data": base64.b64encode(rec.tobytes()).decode("ascii")}, fh)
    # bøyeligheten glattes og flyter utover tomrommet, så forskyvningen aldri får hakk
    a = np.clip(flex[..., 3], 0, 1).astype(np.float64)
    v = np.nan_to_num(flex[..., 0]) * a
    num, den = np.zeros((h, w)), np.zeros((h, w))
    for k, weight in ((6, 1.0), (16, 0.02), (64, 0.0004), (200, 0.000008)):
        k = max(1, round(k * h / 1260))
        num += weight * _box(_box(v, k), k)
        den += weight * _box(_box(a, k), k)
    f = np.clip(num / np.maximum(den, 1e-9), 0, 1)
    _save(out("boy.png"), np.dstack([f, front, np.zeros((h, w)), np.ones((h, w))]).astype(np.float32))
    print("SYNLIGE BLADKNIPPER", n)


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


def kuwahara(rgb, r, alpha=None):
    """Kuwahara-filter: hvert punkt tar fargen fra det roligste av fire nabofelt (penselflater).
    Med `alpha` (og ferdigmultiplisert rgb) tas alfa fra samme felt, og (rgb, alfa) returneres."""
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
    if alpha is not None:
        pa = np.pad(_box(alpha, r), r, mode="edge")
        out_a = np.zeros_like(alpha)
    for dy in (-r, r):
        for dx in (-r, r):
            v = pv[r + dy:r + dy + h, r + dx:r + dx + w]
            c = pm[r + dy:r + dy + h, r + dx:r + dx + w]
            take = v < best
            best = np.where(take, v, best)
            out[take] = c[take]
            if alpha is not None:
                out_a[take] = pa[r + dy:r + dy + h, r + dx:r + dx + w][take]
    if alpha is not None:
        return out, out_a
    return out


def post(src, dst, alpha):
    a = _load(src)
    rgb, al = a[..., :3], a[..., 3]
    r = max(1, round(3 * a.shape[0] / 1260))
    if alpha:
        # løvet og stammene nær: ferdigmultiplisert, så tomrommet mellom bladene ikke blir svarte flekker; fin
        # pensel og litt av det umalte bildet blandet inn, så nevermerkene og kvistene ikke males bort
        r = max(1, round(1 * a.shape[0] / 1260))
        a0 = al.copy()
        pre, al = kuwahara(rgb * al[..., None], r, al)
        pre = 0.7 * pre + 0.3 * rgb * a0[..., None]
        al = 0.7 * al + 0.3 * a0
        painted = pre / np.maximum(al[..., None], 1e-4)
    else:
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
        al = np.clip(al * 1.15, 0, 1)
    out = np.concatenate([np.clip(painted, 0, 1), al[..., None]], -1).astype(np.float32)
    _save(dst, out)


if __name__ == "__main__":
    main()
