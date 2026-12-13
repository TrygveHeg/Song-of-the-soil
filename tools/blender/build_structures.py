"""Hesjer, bro, voller, steingard og graver sett rett ovenfra (grafikk 5).

Kjør:
  "E:/Program Files/Blender Foundation/Blender 5.2/blender.exe" --background --python tools/blender/build_structures.py -- [utmappe]

Lange bygg rendres som striper som gjentar seg sømløst langs lengden: 4 ruter (256 px) per bilde. Alt som har
mønster, lages én gang per periode (12 m) og kopieres ±12 m, så kanter og skygger går rundt; lange deler
(streng, jordvoll) har periodisk støy langs lengden.
  <navn>_ns.png: (bredde + 1) ruter bredt, stripa i de venstre rutene, skyggen faller i ruta til høyre.
  <navn>_ew.png: (bredde + 1) ruter høyt, stripa i de øverste rutene.
  steingard_*: 1 rute på tvers med muren midt i (tegnes sentrert på kanten av gravplassen).
Graver: game/assets/graves.png, 4 celler à 64 px (én rute): fersk haug med trekors, grodd haug med trekors,
grodd haug med bautastein, grodd haug med jernkors. Hodet (korset) mot vest.
Lys fra nordvest som for alt annet (oppsettet fra build_items.py). Blender: X øst, Y nord, Z opp; meter, 1 rute = 3 m.
"""
import math
import os
import random
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_items as bi  # noqa: E402

TILE = 3.0
PX = 64
PERIOD = 4 * TILE
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.join(ROOT, "game", "assets", "structures")
GRAVES = os.path.join(os.path.dirname(OUT), "graves.png") if argv else os.path.join(ROOT, "game", "assets", "graves.png")
os.makedirs(OUT, exist_ok=True)

mat = bi.mat
lin = bi.lin
_pm = {}


def pmat(name, dark, light, scale=3.0, bump=0.4):
    """Farge med støy som er periodisk langs Y (periode 12 m), for lange deler som går gjennom hele bildet"""
    if name in _pm:
        return _pm[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    n, link = nt.nodes, nt.links.new
    b = n["Principled BSDF"]
    b.inputs["Roughness"].default_value = 0.9
    tc = n.new("ShaderNodeTexCoord")
    sep = n.new("ShaderNodeSeparateXYZ")
    link(tc.outputs["Object"], sep.inputs[0])

    def op(o, a, v):
        mm = n.new("ShaderNodeMath")
        mm.operation = o
        link(a, mm.inputs[0])
        mm.inputs[1].default_value = v
        return mm.outputs[0]
    ang = op("MULTIPLY", sep.outputs[1], 2 * math.pi / PERIOD)
    R = scale * PERIOD / (2 * math.pi)
    comb = n.new("ShaderNodeCombineXYZ")
    link(op("MULTIPLY", sep.outputs[0], scale), comb.inputs[0])
    cs = n.new("ShaderNodeMath")
    cs.operation = "COSINE"
    link(ang, cs.inputs[0])
    sn = n.new("ShaderNodeMath")
    sn.operation = "SINE"
    link(ang, sn.inputs[0])
    link(op("MULTIPLY", cs.outputs[0], R), comb.inputs[1])
    link(op("MULTIPLY", sn.outputs[0], R), comb.inputs[2])
    t = n.new("ShaderNodeTexNoise")
    t.noise_dimensions = "4D"
    t.inputs["Scale"].default_value = 1.0
    t.inputs["Detail"].default_value = 6.0
    link(comb.outputs[0], t.inputs["Vector"])
    link(op("MULTIPLY", sep.outputs[2], scale), t.inputs["W"])
    r = n.new("ShaderNodeValToRGB")
    r.color_ramp.elements[0].position = 0.3
    r.color_ramp.elements[0].color = (*lin(dark), 1.0)
    r.color_ramp.elements[1].position = 0.7
    r.color_ramp.elements[1].color = (*lin(light), 1.0)
    link(t.outputs["Fac"], r.inputs["Fac"])
    link(r.outputs["Color"], b.inputs["Base Color"])
    bp = n.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = bump
    link(t.outputs["Fac"], bp.inputs["Height"])
    link(bp.outputs["Normal"], b.inputs["Normal"])
    _pm[name] = m
    return m


def active(m=None, smooth=False):
    o = bpy.context.active_object
    if m is not None:
        o.data.materials.append(m)
    if smooth:
        for p in o.data.polygons:
            p.use_smooth = True
    return o


def box(x, y, z, sx, sy, sz, m, rz=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(x, y, z))
    o = active(m)
    o.scale = (sx, sy, sz)
    o.rotation_euler = (0, 0, rz)
    return o


def rod_y(x, z, r, m, y0=-3 * PERIOD / 2, y1=3 * PERIOD / 2, verts=8):
    """Lang stang langs Y gjennom alle tre periodene"""
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=y1 - y0, location=(x, (y0 + y1) / 2, z))
    o = active(m, True)
    o.rotation_euler = (math.pi / 2, 0, 0)
    return o


def stone(x, y, z, r, m, rng, flat=0.7):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=r, location=(x, y, z))
    o = active(m)
    o.scale = (rng.uniform(0.8, 1.25), rng.uniform(0.8, 1.25), rng.uniform(flat - 0.1, flat + 0.1))
    o.rotation_euler = (rng.uniform(0, 3), rng.uniform(0, 3), rng.uniform(0, 3))
    return o


def mound(width, height, m):
    """Langstrakt jordrygg langs Y (halv sylinder, underdelt så lyset blir mykt)"""
    o = rod_y(0, 0, 1.0, m, verts=96)
    o.scale = (width / 2, height, 1.0)   # sylinderen er rotert: lokal Z går langs Y
    # Bak inn dreiing og skala, så objektkoordinatene er i meter med Y langs vollen (den periodiske støyen bruker Y)
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    sub = o.modifiers.new("myk", "SUBSURF")
    sub.levels = sub.render_levels = 2
    return o


# ---------------------------------------------------------------- striper
# Hver bygger lager delene i én periode (y i [-6, 6)) og returnerer dem; lange deler lages i long().

def hesje_poles(rng):
    m = mat("staur", (0.30, 0.22, 0.14), (0.42, 0.31, 0.19), 18.0)
    out = []
    for k in range(4):
        y = -PERIOD / 2 + TILE * (k + 0.5)
        bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=0.07, depth=1.9, location=(0, y, 0.95))
        o = active(m, True)
        o.rotation_euler = (rng.uniform(-0.05, 0.05), rng.uniform(-0.05, 0.05), 0)
        out.append(o)
    return out


def hesje_long(_w):
    m = mat("streng", (0.20, 0.18, 0.15))
    for z in (0.45, 0.72, 0.99, 1.26, 1.53):
        rod_y(0, z, 0.025, m)


def hesje_grass(rng, dry):
    """Gras hengt over strengene: buntar i lag, grønne eller gule"""
    if dry:
        ms = [mat("hoy%d" % i, c, tuple(min(1, v * 1.25) for v in c), 22.0, 0.6)
              for i, c in enumerate([(0.58, 0.52, 0.28), (0.66, 0.60, 0.33), (0.52, 0.47, 0.25)])]
    else:
        ms = [mat("gras%d" % i, c, tuple(min(1, v * 1.3) for v in c), 22.0, 0.6)
              for i, c in enumerate([(0.24, 0.40, 0.14), (0.30, 0.47, 0.17), (0.34, 0.45, 0.20)])]
    out = []
    y = -PERIOD / 2
    while y < PERIOD / 2 - 1e-6:
        for side in (-1, 1):
            for z in (0.55, 1.05, 1.45):
                bpy.ops.mesh.primitive_uv_sphere_add(segments=10, ring_count=6, radius=0.22,
                                                     location=(side * rng.uniform(0.12, 0.28), y + rng.uniform(-0.05, 0.05), z))
                o = active(rng.choice(ms), True)
                o.scale = (rng.uniform(0.8, 1.1), rng.uniform(1.0, 1.4), rng.uniform(1.6, 2.2))
                o.rotation_euler = (rng.uniform(-0.15, 0.15), rng.uniform(-0.15, 0.15), 0)
                out.append(o)
        y += 0.3
    return out


def bridge(rng, w):
    W = w * TILE
    ms = [mat("planke%d" % i, c, tuple(min(1, v * 1.2) for v in c), 9.0, 0.3)
          for i, c in enumerate([(0.46, 0.33, 0.20), (0.52, 0.38, 0.23), (0.40, 0.29, 0.18)])]
    post = mat("stolpe", (0.30, 0.21, 0.13), (0.40, 0.29, 0.18), 12.0)
    out = []
    y = -PERIOD / 2
    while y < PERIOD / 2 - 1e-6:
        out.append(box(rng.uniform(-0.04, 0.04), y + 0.125, 0.45 + rng.uniform(-0.01, 0.01), W - 0.1, 0.22, 0.08,
                       rng.choice(ms), rng.uniform(-0.01, 0.01)))
        y += 0.25
    for k in range(4):
        y = -PERIOD / 2 + TILE * k + 0.1
        for s in (-1, 1):
            out.append(box(s * (W / 2 - 0.12), y, 0.85, 0.16, 0.16, 0.8, post))
        for s in (-1, 1):   # rekkverk: én stokk per rute, fra stolpe til stolpe
            bpy.ops.mesh.primitive_cylinder_add(vertices=10, radius=0.08, depth=TILE, location=(s * (W / 2 - 0.12), y + TILE / 2, 1.2))
            o = active(mat("rekkverk", (0.38, 0.27, 0.16), (0.52, 0.38, 0.23), 14.0), True)
            o.rotation_euler = (math.pi / 2, 0, 0)
            out.append(o)
    return out


def bridge_long(w):
    # Bjelkene under dekket (sees bare i skyggen) – flate farger
    W = w * TILE
    for s in (-1, 0, 1):
        rod_y(s * (W / 2 - 0.4), 0.25, 0.15, mat("bjelke", (0.25, 0.18, 0.11)))


def flood_wall(rng, w):
    W = w * TILE
    m = mat("voll_stein", (0.38, 0.38, 0.36), (0.60, 0.59, 0.56), 8.0, 0.8)
    out = []
    y = -PERIOD / 2
    while y < PERIOD / 2 - 1e-6:
        for s in (-1, 1):
            out.append(stone(s * (W / 2 - 0.25 + rng.uniform(-0.1, 0.1)), y + rng.uniform(-0.1, 0.1), 0.15,
                             rng.uniform(0.22, 0.34), m, rng))
        y += 0.42
    for _ in range(int(6 * w)):   # noen steiner i gresset
        out.append(stone(rng.uniform(-W / 3, W / 3), rng.uniform(-PERIOD / 2, PERIOD / 2), 0.9 * (1.1 + 0.4 * w) * 0.8,
                         rng.uniform(0.12, 0.2), m, rng))
    return out


def flood_wall_long(w):
    mound(w * TILE - 0.3, 1.1 + 0.4 * w, pmat("voll_gras", (0.27, 0.38, 0.15), (0.45, 0.55, 0.25), 2.5, 0.6))


def slide_wall(rng, w):
    W = w * TILE
    ms = [mat("blokk%d" % i, c, tuple(min(1, v * 1.4) for v in c), 5.0, 0.9)
          for i, c in enumerate([(0.42, 0.42, 0.40), (0.48, 0.46, 0.42), (0.38, 0.39, 0.40)])]
    out = []
    y = -PERIOD / 2
    while y < PERIOD / 2 - 1e-6:
        n = 3 * w
        for i in range(n):
            x = (i - (n - 1) / 2) * W / n + rng.uniform(-0.15, 0.15)
            ridge = 1.0 - abs(x) / (W / 2)
            out.append(stone(x, y + rng.uniform(-0.2, 0.2), 0.4 + 1.2 * ridge, rng.uniform(0.45, 0.75), rng.choice(ms), rng, 0.65))
        y += 0.75
    return out


def slide_wall_long(w):
    mound(w * TILE - 0.2, 0.8 + 0.2 * w, pmat("skred_jord", (0.33, 0.31, 0.27), (0.45, 0.43, 0.38), 3.0, 0.6))


def dry_wall(rng, _w):
    """Lav steingard: to rader steiner i to lag"""
    m = mat("gard_stein", (0.40, 0.40, 0.38), (0.63, 0.62, 0.58), 9.0, 0.8)
    moss = mat("gard_mose", (0.34, 0.42, 0.22), (0.46, 0.52, 0.30), 9.0, 0.5)
    out = []
    y = -PERIOD / 2
    while y < PERIOD / 2 - 1e-6:
        for s in (-1, 1):
            out.append(stone(s * 0.2, y + rng.uniform(-0.04, 0.04), 0.18, rng.uniform(0.18, 0.24), m, rng))
        out.append(stone(rng.uniform(-0.08, 0.08), y + 0.18, 0.45, rng.uniform(0.16, 0.22),
                         moss if rng.random() < 0.3 else m, rng))
        y += 0.36
    return out


STRIPS = [
    # navn, bredder, periodisk del, lang del
    ("hesje_tom", [1], hesje_poles, hesje_long),
    ("hesje_vat", [1], lambda rng, w: hesje_poles(rng) + hesje_grass(rng, False), hesje_long),
    ("hesje_torr", [1], lambda rng, w: hesje_poles(rng) + hesje_grass(rng, True), hesje_long),
    ("bro", [1, 2], bridge, bridge_long),
    ("flomvoll", [1, 2], flood_wall, flood_wall_long),
    ("skredvoll", [1, 2], slide_wall, slide_wall_long),
    ("steingard", [0], dry_wall, None),
]


def clear():
    for o in list(bpy.data.objects):
        if o.type in ("MESH", "EMPTY") and o.name != "skyggefanger":
            bpy.data.objects.remove(o, do_unlink=True)


def build_strip(build, long, w, seed):
    """Bygger stripa langs Y midt i origo og henger alt på en tom forelder som kan dreies"""
    clear()
    rng = random.Random(seed)
    if build in (hesje_poles,):
        parts = build(rng)
    else:
        parts = build(rng, w)
    for o in parts:   # kopier perioden én gang til hver side
        for k in (-1, 1):
            c = o.copy()
            c.location.y += k * PERIOD
            bpy.context.scene.collection.objects.link(c)
    if long:
        long(w)
    root = bpy.data.objects.new("stripe", None)
    bpy.context.scene.collection.objects.link(root)
    for o in bpy.context.scene.objects:
        if o.type == "MESH" and o.name != "skyggefanger" and o.parent is None:
            o.parent = root
    return root


def render_strip(root, name, w):
    sc = bpy.context.scene
    cross = (w + 1) if w > 0 else 1
    off = 0.5 * TILE if w > 0 else 0.0
    sc.camera.data.ortho_scale = PERIOD
    for tag in ("ns", "ew"):
        if tag == "ns":
            sc.render.resolution_x, sc.render.resolution_y = PX * cross, PX * 4
            root.rotation_euler = (0, 0, 0)
            root.location = (-off, 0, 0)
        else:
            sc.render.resolution_x, sc.render.resolution_y = PX * 4, PX * cross
            root.rotation_euler = (0, 0, -math.pi / 2)
            root.location = (0, off, 0)
        suffix = ("_%d" % w) if name in ("bro", "flomvoll", "skredvoll") else ""
        path = os.path.join(OUT, "%s%s_%s.png" % (name, suffix, tag))
        sc.render.filepath = path
        bpy.ops.render.render(write_still=True)
        clean_alpha(path)
        print("skrev", name, w, tag, flush=True)


def clean_alpha(path):
    """Skyggefangeren gir et svakt slør over hele bildet (himmellyset): fjern det, og demp de rene skyggene litt"""
    img = bpy.data.images.load(path, check_existing=False)
    w, h = img.size
    px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)
    a = px[..., 3]
    a[:] = np.clip((a - 0.08) / 0.92, 0.0, 1.0)
    shadow = px[..., :3].max(axis=2) < 0.03
    a[shadow] *= 0.75
    img.pixels = px.ravel().tolist()
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


# ---------------------------------------------------------------- graver

def grave(variant, rng):
    """Grav i én rute: haug øst–vest, kors eller stein i vestenden"""
    earth = mat("grav_jord", (0.26, 0.19, 0.12), (0.40, 0.30, 0.19), 10.0, 0.7)
    grass = mat("grav_gras", (0.28, 0.40, 0.16), (0.44, 0.55, 0.26), 12.0, 0.6)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=1.0, location=(0.1, 0, 0))
    h = active(earth if variant == 0 else grass, True)
    h.scale = (0.95, 0.42, 0.28)
    x0 = -0.95
    if variant in (0, 1):
        wood = mat("kors_tre", (0.36, 0.26, 0.16), (0.50, 0.37, 0.23), 14.0)
        box(x0, 0, 0.55, 0.14, 0.14, 1.1, wood)
        box(x0, 0, 0.82, 0.12, 0.7, 0.12, wood)
    elif variant == 2:
        s = stone(x0, 0, 0.45, 0.32, mat("bauta", (0.42, 0.42, 0.40), (0.62, 0.61, 0.58), 7.0, 0.7), rng, 1.0)
        s.scale = (0.45, 1.0, 1.9)
        s.rotation_euler = (0, 0, 0)
    else:
        iron = mat("kors_jern", (0.10, 0.10, 0.11), rough=0.5)
        box(x0, 0, 0.5, 0.09, 0.09, 1.0, iron)
        box(x0, 0, 0.75, 0.08, 0.6, 0.08, iron)
    if variant == 0:   # litt løs jord rundt en fersk grav
        for _ in range(5):
            stone(rng.uniform(-0.6, 0.9), rng.choice((-1, 1)) * rng.uniform(0.45, 0.6), 0.03, rng.uniform(0.06, 0.1), earth, rng, 0.5)


def render_graves():
    sc = bpy.context.scene
    sc.render.resolution_x = sc.render.resolution_y = PX
    sc.camera.data.ortho_scale = TILE
    atlas = np.zeros((PX, PX * 4, 4), dtype=np.float32)
    for v in range(4):
        clear()
        grave(v, random.Random(500 + v))
        atlas[:, v * PX:(v + 1) * PX] = bi.render_cell(os.path.join(bi.TMP, "grav_%d.png" % v))
        print("rendret grav", v, flush=True)
    out = bpy.data.images.new("graver", PX * 4, PX, alpha=True)
    out.pixels = atlas[::-1].ravel().tolist()
    out.filepath_raw = GRAVES
    out.file_format = "PNG"
    out.save()
    print("skrev", GRAVES)


def main():
    bi.setup()
    cam = bpy.context.scene.camera
    cam.location = (0, 0, 30)
    cam.data.clip_end = 100
    catcher = bpy.data.objects["skyggefanger"]
    catcher.scale = (3, 3, 1)
    only = argv[1] if len(argv) > 1 else ""
    for i, (name, widths, build, long) in enumerate(STRIPS):
        if only and only != name:
            continue
        for w in widths:
            root = build_strip(build, long, w, 1000 + i * 10 + w)
            render_strip(root, name, w)
    if not only or only == "graver":
        render_graves()


main()
