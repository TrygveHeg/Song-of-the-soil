"""Varer og kyr sett rett ovenfra (grafikk 4): bygger modeller og rendrer dem til game/assets/items_atlas.png.

Kjør:
  "E:/Program Files/Blender Foundation/Blender 5.2/blender.exe" --background --python tools/blender/build_items.py -- [utfil]

Atlas (brukes av game/scripts/buildings_layer.gd): CELL×CELL piksler per celle, én celle = én rute (3 m).
  Kolonner: 0 tømmerstabel, 1 vedstabel, 2 kornsekker, 3 steinhaug, 4 høystakk, 5 ost, 6 tørrfisk, 7 ku, 8 melsekker (M26).
  Rad = mengde (0 = ¼, 1 = ½, 2 = ¾, 3 = full); for kua fargevariant (rødkolle, sidet, brun, grå).
Lys fra nordvest, skygge mot sørøst på en skyggefanger. Blender: X øst, Y nord, Z opp; meter.
"""
import math
import os
import random
import sys

import bpy
import numpy as np

CELL = 64
METERS = 3.0
COLS = ["tommer", "ved", "korn", "stein", "hoy", "ost", "fisk", "ku", "mel", "bord", "myrmalm", "jern", "kjott", "lin", "klaer", "ull", "sau",
        "skinn", "geit", "gris", "hest", "glass", "ovn", "slamaskin", "poteter", "torrfisk", "kull", "tjaere", "hund", "vogn", "klovsal",
        "hesterive", "stalplog", "treskeverk", "redskap", "hestesko"]   # M35, M42, M45, M48, M49, M52, M61, M65
ROWS = 4

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.join(ROOT, "game", "assets", "items_atlas.png")
TMP = os.path.join(os.environ.get("TEMP", "/tmp"), "sots_items")
os.makedirs(TMP, exist_ok=True)


def lin(c):
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


def setup():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 48
    sc.cycles.use_denoising = False
    sc.render.resolution_x = CELL
    sc.render.resolution_y = CELL
    sc.render.film_transparent = True
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.view_settings.view_transform = "Standard"
    if not sc.world:
        sc.world = bpy.data.worlds.new("himmel")
    sc.world.use_nodes = True
    bg = sc.world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (*lin((0.62, 0.68, 0.78)), 1.0)
    bg.inputs["Strength"].default_value = 0.9
    cd = bpy.data.cameras.new("kamera")
    cd.type = "ORTHO"
    cd.ortho_scale = METERS
    cam = bpy.data.objects.new("kamera", cd)
    cam.location = (0, 0, 20)
    sc.collection.objects.link(cam)
    sc.camera = cam
    sd = bpy.data.lights.new("sol", "SUN")
    sd.energy = 3.6
    sd.angle = math.radians(4)
    sun = bpy.data.objects.new("sol", sd)
    from mathutils import Vector
    elev, az = math.radians(58), math.radians(135)
    d = Vector((math.cos(elev) * math.cos(az), math.cos(elev) * math.sin(az), math.sin(elev)))
    sun.rotation_euler = d.to_track_quat("Z", "Y").to_euler()
    sc.collection.objects.link(sun)
    bpy.ops.mesh.primitive_plane_add(size=20, location=(0, 0, 0))
    g = bpy.context.active_object
    g.name = "skyggefanger"
    g.is_shadow_catcher = True


_mats = {}


def mat(name, dark, light=None, scale=6.0, bump=0.4, rough=0.85):
    """Farge (med støy mellom dark og light om light er gitt)"""
    if name in _mats:
        return _mats[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Roughness"].default_value = rough
    if light is None:
        b.inputs["Base Color"].default_value = (*lin(dark), 1.0)
    else:
        tc = nt.nodes.new("ShaderNodeTexCoord")
        n = nt.nodes.new("ShaderNodeTexNoise")
        n.inputs["Scale"].default_value = scale
        n.inputs["Detail"].default_value = 6.0
        nt.links.new(tc.outputs["Object"], n.inputs["Vector"])
        r = nt.nodes.new("ShaderNodeValToRGB")
        r.color_ramp.elements[0].position = 0.3
        r.color_ramp.elements[0].color = (*lin(dark), 1.0)
        r.color_ramp.elements[1].position = 0.7
        r.color_ramp.elements[1].color = (*lin(light), 1.0)
        nt.links.new(n.outputs["Fac"], r.inputs["Fac"])
        nt.links.new(r.outputs["Color"], b.inputs["Base Color"])
        bp = nt.nodes.new("ShaderNodeBump")
        bp.inputs["Strength"].default_value = bump
        nt.links.new(n.outputs["Fac"], bp.inputs["Height"])
        nt.links.new(bp.outputs["Normal"], b.inputs["Normal"])
    _mats[name] = m
    return m


def smooth(o, m):
    o.data.materials.append(m)
    for p in o.data.polygons:
        p.use_smooth = True
    return o


def log(x, y, z, length, r, rng):
    """Stokk langs X med lyse endeflater"""
    bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=r, depth=length, location=(x, y, z))
    o = bpy.context.active_object
    o.rotation_euler = (0, math.pi / 2, rng.uniform(-0.04, 0.04))
    smooth(o, mat("bark", (0.30, 0.20, 0.12), (0.48, 0.34, 0.20), 14.0))
    for s in (-1, 1):
        bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=r * 0.96, depth=0.02,
                                            location=(x + s * length / 2, y, z))
        e = bpy.context.active_object
        e.rotation_euler = (0, math.pi / 2, 0)
        e.data.materials.append(mat("ende", (0.80, 0.64, 0.42)))


def timber(level, rng):
    """Stabel av stokker: 3, 5, 7, 10 (i lag som en pyramide)"""
    n = [3, 5, 7, 10][level]
    r = 0.16
    layers = [4, 3, 2, 1]
    k = 0
    for li, cnt in enumerate(layers):
        for i in range(cnt):
            if k >= n:
                return
            y = (i - (cnt - 1) / 2) * r * 2.05
            log(rng.uniform(-0.08, 0.08), y, r + li * r * 1.75, 2.4, r * rng.uniform(0.9, 1.05), rng)
            k += 1


def planks(level, rng):
    """Bordstabel (M27): lyse, nysagde bord i lag på to strøbjelker; bredere og høyere med mengden
    (ovenfra ses bredden, med strø på tvers mellom lagene)"""
    layers = [1, 2, 3, 4][level]
    wide = [2, 3, 4, 5][level]
    m = mat("bord", (0.72, 0.56, 0.36), (0.90, 0.76, 0.52), 30.0, bump=0.2, rough=0.7)
    dark = mat("strø", (0.35, 0.26, 0.16))
    for y in (-0.55, 0.55):
        bpy.ops.mesh.primitive_cube_add(size=1, location=(y, 0, 0.06))
        o = bpy.context.active_object
        o.scale = (0.14, 1.2, 0.12)
        o.data.materials.append(dark)
    t = 0.07
    for li in range(layers):
        z = 0.12 + t * (li + 0.5)
        if li > 0:   # strø på tvers mellom lagene
            for x in (-0.7, 0.7):
                bpy.ops.mesh.primitive_cube_add(size=1, location=(x, 0, z - t * 0.5))
                o = bpy.context.active_object
                o.scale = (0.06, wide * 0.23 + 0.05, 0.03)
                o.data.materials.append(dark)
            z += 0.03 * li
        for i in range(wide):
            bpy.ops.mesh.primitive_cube_add(size=1, location=(rng.uniform(-0.04, 0.04),
                                                              (i - (wide - 1) / 2) * 0.23 + rng.uniform(-0.01, 0.01), z))
            o = bpy.context.active_object
            o.scale = (2.3, 0.21, t * 0.92)
            o.rotation_euler = (0, 0, rng.uniform(-0.02, 0.02))
            o.data.materials.append(m)


def firewood(level, rng):
    """Vedstabel: kløyvde kubber i rader (sett ovenfra ser man oversiden og endene)"""
    rows = [1, 2, 3, 4][level]
    m = mat("ved", (0.55, 0.40, 0.25), (0.75, 0.58, 0.38), 20.0)
    for row in range(rows):
        y = 0.9 - row * 0.55
        for i in range(9):
            x = -1.05 + i * 0.26 + rng.uniform(-0.03, 0.03)
            bpy.ops.mesh.primitive_cylinder_add(vertices=3, radius=0.13, depth=0.5,
                                                location=(x, y + rng.uniform(-0.03, 0.03), 0.12 + rng.uniform(0, 0.08)))
            o = bpy.context.active_object
            o.rotation_euler = (math.pi / 2, rng.uniform(0, math.tau), 0)
            o.data.materials.append(m)


def sacks(level, rng, flour=False):
    n = [2, 4, 6, 9][level]
    m = (mat("melsekk", (0.86, 0.85, 0.80), (0.97, 0.96, 0.92), 10.0, 0.6) if flour
         else mat("sekk", (0.70, 0.62, 0.45), (0.84, 0.77, 0.58), 10.0, 0.6))
    spots = [(-0.6, 0.6), (0.0, 0.65), (0.6, 0.6), (-0.6, 0.0), (0.0, 0.0), (0.6, 0.0), (-0.6, -0.6), (0.0, -0.6), (0.6, -0.6)]
    for i in range(n):
        x, y = spots[i]
        bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=10, radius=0.32,
                                             location=(x + rng.uniform(-0.05, 0.05), y + rng.uniform(-0.05, 0.05), 0.2))
        o = bpy.context.active_object
        o.scale = (1.0, 0.8, 0.6)
        o.rotation_euler = (0, 0, rng.uniform(-0.4, 0.4))
        smooth(o, m)


def stones(level, rng):
    n = [4, 7, 11, 16][level]
    m = mat("stein", (0.40, 0.40, 0.39), (0.62, 0.61, 0.58), 8.0, 0.8)
    for i in range(n):
        a = rng.uniform(0, math.tau)
        d = 0.9 * math.sqrt(rng.random()) * (0.6 + 0.4 * level / 3)
        r = rng.uniform(0.16, 0.26)
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=r,
                                              location=(d * math.cos(a), d * math.sin(a), r * 0.5 + (0.15 if i > n * 0.7 else 0)))
        o = bpy.context.active_object
        o.scale = (rng.uniform(0.8, 1.2), rng.uniform(0.8, 1.2), rng.uniform(0.6, 0.8))
        o.rotation_euler = (rng.uniform(0, 3), rng.uniform(0, 3), rng.uniform(0, 3))
        o.data.materials.append(m)


def ore(level, rng):
    """Myrmalm (M28): rustbrune, porøse klumper i en haug"""
    n = [4, 7, 11, 16][level]
    m = mat("myrmalm", (0.30, 0.15, 0.07), (0.62, 0.33, 0.14), 14.0, 1.0, 0.95)
    for i in range(n):
        a = rng.uniform(0, math.tau)
        d = 0.6 * math.sqrt(rng.random()) * (0.6 + 0.4 * level / 3)
        r = rng.uniform(0.22, 0.34)
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=r,
                                              location=(d * math.cos(a), d * math.sin(a), r * 0.5 + (0.12 if i > n * 0.7 else 0)))
        o = bpy.context.active_object
        o.scale = (rng.uniform(0.7, 1.3), rng.uniform(0.7, 1.3), rng.uniform(0.5, 0.8))
        o.rotation_euler = (rng.uniform(0, 3), rng.uniform(0, 3), rng.uniform(0, 3))
        o.data.materials.append(m)


def iron(level, rng):
    """Jern (M28): mørke, smidde stenger i kryss, 2, 4, 6 eller 9"""
    n = [2, 4, 6, 9][level]
    m = mat("jern", (0.06, 0.06, 0.07), (0.20, 0.19, 0.19), 25.0, 0.5, 0.7)
    for i in range(n):
        layer, k = divmod(i, 3)
        across = layer % 2 == 1
        off = (k - 1) * 0.42
        bpy.ops.mesh.primitive_cube_add(size=1, location=(off if across else rng.uniform(-0.05, 0.05),
                                                          rng.uniform(-0.05, 0.05) if across else off, 0.1 + layer * 0.17))
        o = bpy.context.active_object
        o.scale = (0.3, 1.7, 0.16) if across else (1.7, 0.3, 0.16)
        o.rotation_euler = (0, 0, rng.uniform(-0.05, 0.05))
        o.data.materials.append(m)


def meat(level, rng):
    """Kjøtt (M29): saltet og tørket kjøtt – mørkerøde stykker med lys fettkant på en trebrikke, 2, 4, 6 eller 9"""
    n = [2, 4, 6, 9][level]
    board = mat("brikke", (0.45, 0.32, 0.20), (0.62, 0.47, 0.30), 20.0)
    red = mat("kjott", (0.38, 0.08, 0.06), (0.62, 0.20, 0.14), 18.0, 0.5, 0.6)
    fat = mat("fett", (0.85, 0.78, 0.66))
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 0.04))
    o = bpy.context.active_object
    o.scale = (2.2, 1.7, 0.08)
    o.data.materials.append(board)
    for i in range(n):
        row, col = divmod(i, 3)
        x = (col - 1) * 0.65 + rng.uniform(-0.05, 0.05)
        y = (row - 1) * 0.5 + rng.uniform(-0.04, 0.04)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=0.3, location=(x, y, 0.2))
        o = bpy.context.active_object
        o.scale = (1.0, 0.7, 0.45)
        o.rotation_euler = (0, 0, rng.uniform(-0.3, 0.3))
        o.data.materials.append(red)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=0.3, location=(x - 0.18, y + 0.05, 0.19))
        f = bpy.context.active_object
        f.scale = (0.35, 0.62, 0.42)
        f.rotation_euler = o.rotation_euler
        f.data.materials.append(fat)


def flax(level, rng):
    """Lin (M30): bunter av gyllent linstrå bundet om midten, liggende side om side: 1, 2, 3 eller 5"""
    n = [1, 2, 3, 5][level]
    straw = mat("linstraa", (0.55, 0.45, 0.24), (0.80, 0.70, 0.42), 40.0, 0.7)
    band = mat("linband", (0.30, 0.22, 0.12))
    for i in range(n):
        layer = 1 if i >= 3 else 0
        k = i - 3 * layer
        x = (k - 1) * 0.42 * (1 if n > 1 else 0) + (0.21 if layer else 0) + rng.uniform(-0.04, 0.04)
        z = 0.16 + layer * 0.26
        bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=0.2, depth=1.7, location=(x, 0, z))
        o = bpy.context.active_object
        o.rotation_euler = (1.5708, 0, rng.uniform(-0.12, 0.12))
        o.scale = (1.0, 0.75, 1.0)
        tex = bpy.data.textures.new("lin%d_%d" % (level, i), "STUCCI")
        tex.noise_scale = 0.05
        dm = o.modifiers.new("strå", "DISPLACE")
        dm.texture = tex
        dm.strength = 0.03
        o.data.materials.append(straw)
        bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=0.215, depth=0.12, location=(x, 0, z))
        b = bpy.context.active_object
        b.rotation_euler = o.rotation_euler
        b.scale = (1.0, 0.77, 1.0)
        b.data.materials.append(band)


def clothes(level, rng):
    """Klær (M30): sammenbrettet vadmel og lin i en stabel, 1, 2, 4 eller 6 plagg"""
    n = [1, 2, 4, 6][level]
    cols = [((0.28, 0.12, 0.08), (0.48, 0.22, 0.14)),   # rødbrun vadmel
            ((0.12, 0.16, 0.30), (0.22, 0.28, 0.48)),   # blå
            ((0.70, 0.66, 0.56), (0.86, 0.82, 0.72)),   # ubleket lin
            ((0.20, 0.26, 0.14), (0.34, 0.42, 0.24))]   # grønn
    for i in range(n):
        stack, h = divmod(i, 3)
        x = (stack - 0.5) * 0.95 if n > 3 else 0.0
        c = cols[(i + level) % 4]
        bpy.ops.mesh.primitive_cube_add(size=1, location=(x + rng.uniform(-0.04, 0.04), rng.uniform(-0.04, 0.04), 0.09 + h * 0.17))
        o = bpy.context.active_object
        o.scale = (0.85, 0.65, 0.15)
        o.rotation_euler = (0, 0, rng.uniform(-0.15, 0.15))
        bv = o.modifiers.new("kant", "BEVEL")
        bv.width = 0.05
        bv.segments = 3
        o.data.materials.append(mat("klaer%d" % ((i + level) % 4), c[0], c[1], 25.0, 0.3))


def wool(level, rng):
    """Ull (M31): kvite ulldotter i en kurv av never, 1, 2, 4 eller 6"""
    n = [1, 2, 4, 6][level]
    basket = mat("neverkurv", (0.45, 0.33, 0.20), (0.60, 0.46, 0.30), 25.0)
    fleece = mat("ull", (0.80, 0.77, 0.70), (0.95, 0.93, 0.88), 30.0, 0.9)
    for i in range(n):
        row, col = divmod(i, 3)
        x = (col - 1) * 0.6 * (1 if n > 1 else 0) + rng.uniform(-0.04, 0.04)
        y = (row - 0.5) * 0.6 * (1 if n > 3 else 0) + rng.uniform(-0.04, 0.04)
        bpy.ops.mesh.primitive_cylinder_add(vertices=20, radius=0.3, depth=0.22, location=(x, y, 0.11))
        bpy.context.active_object.data.materials.append(basket)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=10, radius=0.3, location=(x, y, 0.27))
        o = bpy.context.active_object
        o.scale = (1.0, 1.0, 0.6)
        tex = bpy.data.textures.new("ull%d_%d" % (level, i), "CLOUDS")
        tex.noise_scale = 0.08
        dm = o.modifiers.new("dott", "DISPLACE")
        dm.texture = tex
        dm.strength = 0.06
        smooth(o, fleece)


def hay(level, rng):
    """Høystakk: kuppel som vokser"""
    r = [0.55, 0.8, 1.0, 1.2][level]
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=r, location=(0, 0, 0))
    o = bpy.context.active_object
    o.scale = (1.0, 1.0, 0.8)
    tex = bpy.data.textures.new("hoy%d" % level, "CLOUDS")
    tex.noise_scale = 0.15
    dm = o.modifiers.new("strå", "DISPLACE")
    dm.texture = tex
    dm.strength = 0.08
    smooth(o, mat("hoy", (0.52, 0.48, 0.26), (0.74, 0.66, 0.38), 30.0, 0.8))


def cheese(level, rng):
    n = [2, 4, 6, 9][level]
    m = mat("ost", (0.62, 0.42, 0.20), (0.78, 0.55, 0.28), 10.0, 0.2)
    for i in range(n):
        x = -0.6 + (i % 3) * 0.6
        y = 0.6 - (i // 3) * 0.6
        bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=0.24, depth=0.18, location=(x, y, 0.09))
        smooth(bpy.context.active_object, m)


def fish(level, rng):
    """Tørrfisk i par, lagt i rader"""
    n = [2, 4, 6, 8][level]
    m = mat("fisk", (0.55, 0.55, 0.52), (0.78, 0.77, 0.72), 12.0, 0.3)
    for i in range(n):
        x = -0.9 + (i % 4) * 0.6
        y = 0.45 - (i // 4) * 0.9
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=0.4, location=(x, y, 0.06))
        o = bpy.context.active_object
        o.scale = (0.25, 1.0, 0.12)
        o.rotation_euler = (0, 0, rng.uniform(-0.2, 0.2))
        smooth(o, m)
        bpy.ops.mesh.primitive_cone_add(vertices=3, radius1=0.12, depth=0.2, location=(x, y - 0.42, 0.06))
        t = bpy.context.active_object
        t.rotation_euler = (math.pi / 2, 0, 0)
        t.scale = (1.0, 1.0, 0.4)
        t.data.materials.append(m)


COW_COLORS = [((0.55, 0.20, 0.12), (0.92, 0.90, 0.85)), ((0.10, 0.10, 0.10), (0.92, 0.90, 0.86)),
              ((0.42, 0.28, 0.16), (0.50, 0.35, 0.20)), ((0.55, 0.53, 0.50), (0.85, 0.84, 0.80))]


def cow(variant, rng):
    """Ku sett ovenfra, mot øst: kropp, hode, horn og flekker (variant = farge)"""
    dark, light = COW_COLORS[variant]
    m = bpy.data.materials.new("ku%d" % variant)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Roughness"].default_value = 0.8
    tc = nt.nodes.new("ShaderNodeTexCoord")
    v = nt.nodes.new("ShaderNodeTexVoronoi")
    v.inputs["Scale"].default_value = 3.0
    nt.links.new(tc.outputs["Object"], v.inputs["Vector"])
    r = nt.nodes.new("ShaderNodeValToRGB")
    r.color_ramp.interpolation = "CONSTANT"
    r.color_ramp.elements[0].color = (*lin(dark), 1.0)
    r.color_ramp.elements[1].position = 0.55 if variant in (0, 1) else 0.99
    r.color_ramp.elements[1].color = (*lin(light), 1.0)
    nt.links.new(v.outputs["Distance"], r.inputs["Fac"])
    nt.links.new(r.outputs["Color"], b.inputs["Base Color"])
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=0.5, location=(-0.1, 0, 0.9))
    body = bpy.context.active_object
    body.scale = (1.9, 0.85, 0.75)
    smooth(body, m)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, radius=0.25, location=(0.95, 0, 0.95))
    head = bpy.context.active_object
    head.scale = (1.4, 0.85, 0.8)
    smooth(head, mat("hode%d" % variant, dark))
    bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=6, radius=0.11, location=(1.25, 0, 0.88))
    smooth(bpy.context.active_object, mat("mule", (0.75, 0.55, 0.50)))
    for s in (-1, 1):
        bpy.ops.mesh.primitive_cone_add(vertices=6, radius1=0.04, radius2=0.01, depth=0.22, location=(0.88, s * 0.24, 1.12))
        h = bpy.context.active_object
        h.rotation_euler = (s * 1.2, 0, 0)
        h.data.materials.append(mat("horn", (0.85, 0.80, 0.65)))
    bpy.ops.mesh.primitive_cylinder_add(vertices=6, radius=0.03, depth=0.5, location=(-1.1, 0, 0.75))
    t = bpy.context.active_object
    t.rotation_euler = (0, 1.2, 0)
    t.data.materials.append(mat("hode%d" % variant, dark))


SHEEP_COLORS = [((0.78, 0.75, 0.68), (0.92, 0.90, 0.84)),   # kvit
                ((0.48, 0.46, 0.43), (0.62, 0.60, 0.56)),   # grå
                ((0.10, 0.09, 0.08), (0.20, 0.18, 0.16)),   # svart
                ((0.36, 0.25, 0.16), (0.50, 0.37, 0.25))]   # brun


def sheep(variant, rng):
    """Sau (M31) sett ovenfra, mot øst: ullen kropp, mørkt hode og ører (variant = farge)"""
    dark, light = SHEEP_COLORS[variant]
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=0.5, location=(-0.1, 0, 0.8))
    body = bpy.context.active_object
    body.scale = (1.45, 0.95, 0.8)
    tex = bpy.data.textures.new("ullsau%d" % variant, "CLOUDS")
    tex.noise_scale = 0.12
    dm = body.modifiers.new("ull", "DISPLACE")
    dm.texture = tex
    dm.strength = 0.07
    smooth(body, mat("sau%d" % variant, dark, light, 30.0, 0.9))
    face = (0.12, 0.10, 0.09) if variant != 2 else (0.06, 0.05, 0.05)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, radius=0.2, location=(0.72, 0, 0.88))
    head = bpy.context.active_object
    head.scale = (1.35, 0.8, 0.8)
    smooth(head, mat("saueansikt%d" % variant, face))
    for sd in (-1, 1):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=8, ring_count=4, radius=0.08, location=(0.62, sd * 0.2, 0.95))
        e = bpy.context.active_object
        e.scale = (0.6, 1.4, 0.4)
        smooth(e, mat("saueansikt%d" % variant, face))


def hides(level, rng):
    """Skinn (M35): flate, brune skinn i en bunke med lysere kjøttside og mørkere hårside, 1, 2, 3 eller 5"""
    n = [1, 2, 3, 5][level]
    for i in range(n):
        bpy.ops.mesh.primitive_plane_add(size=1, location=(rng.uniform(-0.12, 0.12), rng.uniform(-0.1, 0.1), 0.03 + i * 0.05))
        o = bpy.context.active_object
        o.scale = (1.5, 1.05, 1)
        o.rotation_euler = (0, 0, rng.uniform(-0.5, 0.5))
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.subdivide(number_cuts=6)
        bpy.ops.object.mode_set(mode="OBJECT")
        for v in o.data.vertices:   # uregelmessig kant, som et skinn med bein
            r = (v.co.x ** 2 + v.co.y ** 2) ** 0.5
            k = 1.0 - 0.18 * abs(((v.co.x * 7.0 + v.co.y * 5.0 + i) % 2.0) - 1.0) * min(1.0, r * 2.0)
            v.co.x *= k
            v.co.y *= k
            v.co.z = 0.04 * rng.uniform(-1, 1)
        shade = [(0.36, 0.24, 0.14), (0.48, 0.34, 0.20), (0.30, 0.22, 0.16), (0.55, 0.42, 0.28), (0.25, 0.18, 0.12)][i % 5]
        smooth(o, mat("skinn%d" % i, shade, tuple(min(1.0, c + 0.15) for c in shade), 25.0, 0.6))


GOAT_COLORS = [((0.92, 0.90, 0.85), (0.98, 0.96, 0.92)), ((0.45, 0.32, 0.20), (0.60, 0.45, 0.30)),
               ((0.12, 0.10, 0.09), (0.25, 0.22, 0.20)), ((0.55, 0.50, 0.45), (0.80, 0.76, 0.70))]


def goat(variant, rng):
    """Geit (M35) sett ovenfra, mot øst: smal kropp, hode med skjegg og bakoverbøyde horn"""
    dark, light = GOAT_COLORS[variant]
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=0.5, location=(-0.1, 0, 0.75))
    body = bpy.context.active_object
    body.scale = (1.35, 0.7, 0.7)
    smooth(body, mat("geit%d" % variant, dark, light, 20.0, 0.5))
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, radius=0.18, location=(0.7, 0, 0.95))
    head = bpy.context.active_object
    head.scale = (1.5, 0.8, 0.8)
    smooth(head, mat("geithode%d" % variant, dark))
    for sd in (-1, 1):
        bpy.ops.mesh.primitive_cone_add(vertices=6, radius1=0.04, radius2=0.01, depth=0.3, location=(0.58, sd * 0.08, 1.12))
        h = bpy.context.active_object
        h.rotation_euler = (0, -1.0, 0)
        h.data.materials.append(mat("geithorn", (0.35, 0.30, 0.24)))
        bpy.ops.mesh.primitive_uv_sphere_add(segments=8, ring_count=4, radius=0.06, location=(0.62, sd * 0.16, 0.98))
        e = bpy.context.active_object
        e.scale = (0.6, 1.5, 0.4)
        smooth(e, mat("geithode%d" % variant, dark))


PIG_COLORS = [((0.92, 0.72, 0.66), (0.98, 0.82, 0.76)), ((0.85, 0.66, 0.60), (0.95, 0.78, 0.70)),
              ((0.30, 0.24, 0.22), (0.92, 0.72, 0.66)), ((0.62, 0.42, 0.30), (0.75, 0.55, 0.42))]


def pig(variant, rng):
    """Gris (M35) sett ovenfra, mot øst: rund, rosa kropp, tryne og flate ører"""
    dark, light = PIG_COLORS[variant]
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=0.5, location=(-0.05, 0, 0.6))
    body = bpy.context.active_object
    body.scale = (1.4, 0.9, 0.75)
    smooth(body, mat("gris%d" % variant, dark, light, 4.0, 0.2, 0.6))
    bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=0.13, depth=0.12, location=(0.78, 0, 0.62))
    sn = bpy.context.active_object
    sn.rotation_euler = (0, 1.5708, 0)
    smooth(sn, mat("tryne", (0.85, 0.55, 0.52)))
    for sd in (-1, 1):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=8, ring_count=4, radius=0.13, location=(0.52, sd * 0.2, 0.9))
        e = bpy.context.active_object
        e.scale = (1.0, 0.8, 0.25)
        smooth(e, mat("gris%d" % variant, dark, light, 4.0, 0.2, 0.6))


HORSE_COLORS = [((0.40, 0.24, 0.12), (0.10, 0.08, 0.06)),   # brun med mørk man
                ((0.78, 0.66, 0.42), (0.92, 0.88, 0.80)),   # fjordhest: blakk med lys man
                ((0.12, 0.10, 0.09), (0.05, 0.05, 0.05)),   # svart
                ((0.62, 0.60, 0.58), (0.90, 0.90, 0.88))]   # grå


def horse(variant, rng):
    """Hest (M35) sett ovenfra, mot øst: lang kropp, hals og hode fram, man og hale"""
    coat, mane = HORSE_COLORS[variant]
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=0.5, location=(-0.15, 0, 1.2))
    body = bpy.context.active_object
    body.scale = (2.1, 0.8, 0.8)
    smooth(body, mat("hest%d" % variant, coat, tuple(min(1.0, c + 0.06) for c in coat), 8.0, 0.2, 0.5))
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, radius=0.22, location=(1.05, 0, 1.45))
    neck = bpy.context.active_object
    neck.scale = (1.6, 0.75, 0.9)
    neck.rotation_euler = (0, -0.5, 0)
    smooth(neck, mat("hest%d" % variant, coat))
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, radius=0.2, location=(1.45, 0, 1.55))
    head = bpy.context.active_object
    head.scale = (1.6, 0.7, 0.7)
    smooth(head, mat("hest%d" % variant, coat))
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0.95, 0, 1.68))
    m = bpy.context.active_object
    m.scale = (0.75, 0.12, 0.1)
    m.rotation_euler = (0, -0.45, 0)
    m.data.materials.append(mat("man%d" % variant, mane))
    bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=0.08, depth=0.7, location=(-1.3, 0, 1.05))
    t = bpy.context.active_object
    t.rotation_euler = (0, 1.2, 0)
    t.data.materials.append(mat("man%d" % variant, mane))


def glass(level, rng):
    """Glass (M42): lyse, blågrønne glassruter i trekasser med halm, 1, 2, 3 eller 4 kasser"""
    n = [1, 2, 3, 4][level]
    wood = mat("kasse", (0.55, 0.42, 0.26), (0.72, 0.58, 0.38), 20.0)
    pane = mat("glassrute", (0.62, 0.80, 0.82), None, rough=0.08)
    straw = mat("halm", (0.80, 0.70, 0.40), (0.92, 0.84, 0.56), 30.0)
    spots = [(-0.55, -0.45), (0.55, -0.45), (-0.55, 0.5), (0.55, 0.5)]
    for i in range(n):
        x, y = spots[i]
        bpy.ops.mesh.primitive_cube_add(size=1, location=(x, y, 0.22))
        o = bpy.context.active_object
        o.scale = (0.9, 0.75, 0.44)
        o.rotation_euler = (0, 0, rng.uniform(-0.06, 0.06))
        o.data.materials.append(wood)
        bpy.ops.mesh.primitive_cube_add(size=1, location=(x, y, 0.445))
        o = bpy.context.active_object
        o.scale = (0.78, 0.63, 0.02)
        o.data.materials.append(straw)
        for k in range(3):   # rutene står på høykant i kassen
            bpy.ops.mesh.primitive_cube_add(size=1, location=(x - 0.24 + k * 0.24, y, 0.5))
            o = bpy.context.active_object
            o.scale = (0.03, 0.56, 0.16)
            o.data.materials.append(pane)


def stove(level, rng):
    """Vedovn (M42): svart støpejernsovn med kokeplater og rør, 1, 1, 2 eller 2 ovner"""
    n = [1, 1, 2, 2][level]
    iron_m = mat("stopejern", (0.05, 0.05, 0.06), (0.16, 0.15, 0.15), 25.0, 0.4, 0.5)
    plate = mat("kokeplate", (0.20, 0.19, 0.19), None, rough=0.4)
    for i in range(n):
        x = 0.0 if n == 1 else (-0.5 if i == 0 else 0.5)
        bpy.ops.mesh.primitive_cube_add(size=1, location=(x, 0, 0.4))
        o = bpy.context.active_object
        o.scale = (0.7, 0.55, 0.8)
        o.data.materials.append(iron_m)
        for dy in (-0.13, 0.13):
            bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=0.11, depth=0.03, location=(x - 0.1, dy, 0.81))
            bpy.context.active_object.data.materials.append(plate)
        bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=0.07, depth=0.5, location=(x + 0.22, 0, 1.05))
        bpy.context.active_object.data.materials.append(iron_m)


def mower(level, rng):
    """Slåmaskin (M42): to store jernhjul, sete, skaft fram og kniven ut til siden"""
    iron_m = mat("maskinjern", (0.10, 0.10, 0.11), (0.25, 0.24, 0.24), 25.0, 0.4, 0.5)
    red = mat("maskinrod", (0.55, 0.10, 0.07), (0.70, 0.16, 0.10), 15.0, 0.3, 0.6)
    wood = mat("skaft", (0.55, 0.42, 0.26), (0.72, 0.58, 0.38), 20.0)
    for sd in (-1, 1):
        bpy.ops.mesh.primitive_cylinder_add(vertices=20, radius=0.42, depth=0.08, location=(0, sd * 0.42, 0.42))
        w = bpy.context.active_object
        w.rotation_euler = (math.pi / 2, 0, 0)
        w.data.materials.append(iron_m)
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 0.5))
    o = bpy.context.active_object
    o.scale = (0.4, 0.75, 0.18)
    o.data.materials.append(red)
    bpy.ops.mesh.primitive_cube_add(size=1, location=(-0.3, 0, 0.85))   # setet
    o = bpy.context.active_object
    o.scale = (0.22, 0.3, 0.05)
    o.data.materials.append(iron_m)
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0.85, 0, 0.5))    # skaftet til hesten
    o = bpy.context.active_object
    o.scale = (1.0, 0.06, 0.06)
    o.data.materials.append(wood)
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0.15, -0.95, 0.08))   # kniven ut til siden
    o = bpy.context.active_object
    o.scale = (0.12, 1.1, 0.04)
    o.data.materials.append(iron_m)


def potatoes(level, rng):
    """M45: poteter i en lav trekasse – flere og høyere haug med mengden"""
    wood = mat("kasse", (0.36, 0.25, 0.15), (0.52, 0.38, 0.23), 7.0, 0.5)
    skin = mat("potet", (0.50, 0.38, 0.22), (0.70, 0.56, 0.36), 14.0, 0.7)
    for (x, y, sx, sy) in [(0, 0.95, 1.0, 0.06), (0, -0.95, 1.0, 0.06), (0.95, 0, 0.06, 1.0), (-0.95, 0, 0.06, 1.0)]:
        bpy.ops.mesh.primitive_cube_add(size=2, location=(x, y, 0.15))
        o = bpy.context.active_object
        o.scale = (sx, sy, 0.15)
        o.data.materials.append(wood)
    n = [10, 22, 36, 52][level]
    for i in range(n):
        a = rng.uniform(0, math.tau)
        d = 0.8 * math.sqrt(rng.random())
        z = 0.12 + (1.0 - d / 0.8) * 0.12 * level + rng.uniform(0, 0.08)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=10, ring_count=6, radius=0.13,
                                             location=(d * math.cos(a), d * math.sin(a), z))
        o = bpy.context.active_object
        o.scale = (rng.uniform(1.0, 1.4), rng.uniform(0.8, 1.0), 0.8)
        o.rotation_euler = (0, 0, rng.uniform(0, math.tau))
        smooth(o, skin)


def stockfish(level, rng):
    """M48: tørrfisk – flate, gråbrune fisk i kryssede lag, bundet med vidje; flere lag med mengden"""
    m = mat("torrfisk", (0.42, 0.36, 0.28), (0.66, 0.60, 0.50), 10.0, 0.45)
    band = mat("vidje", (0.25, 0.18, 0.10), (0.35, 0.26, 0.15), 6.0, 0.4)
    for layer in range(level + 1):
        across = layer % 2 == 1
        z = 0.05 + layer * 0.11
        for i in range(4):
            off = -0.6 + i * 0.4 + rng.uniform(-0.04, 0.04)
            loc = (0, off, z) if across else (off, 0, z)
            bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=6, radius=0.5, location=loc)
            o = bpy.context.active_object
            o.scale = (1.6, 0.32, 0.1) if across else (0.32, 1.6, 0.1)
            o.rotation_euler = (0, 0, rng.uniform(-0.08, 0.08))
            smooth(o, m)
            # halen: en flat trekant i enden
            tail = (0.85, off, z) if across else (off, 0.85, z)
            bpy.ops.mesh.primitive_cone_add(vertices=3, radius1=0.16, depth=0.22, location=tail)
            t = bpy.context.active_object
            t.rotation_euler = (0, math.pi / 2, 0) if across else (-math.pi / 2, 0, 0)
            t.scale = (1.0, 1.0, 0.35)
            t.data.materials.append(m)
    top = 0.05 + level * 0.11
    for s in (-0.35, 0.35):   # to vidjebånd rundt bunten
        bpy.ops.mesh.primitive_cube_add(size=2, location=(s, 0, top / 2 + 0.02))
        o = bpy.context.active_object
        o.scale = (0.04, 0.95, top / 2 + 0.07)
        o.data.materials.append(band)


def charcoal(level, rng):
    """M49: kull i en vidjekurv – svarte, kantete biter, høyere haug med mengden"""
    basket = mat("kurv", (0.40, 0.30, 0.17), (0.58, 0.45, 0.27), 9.0, 0.5)
    coal = mat("kull", (0.04, 0.04, 0.045), (0.12, 0.12, 0.13), 18.0, 0.35)
    bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=0.85, depth=0.35, location=(0, 0, 0.18))
    o = bpy.context.active_object
    o.data.materials.append(basket)
    n = [12, 24, 38, 54][level]
    for i in range(n):
        a = rng.uniform(0, math.tau)
        d = 0.68 * math.sqrt(rng.random())
        z = 0.36 + (1.0 - d / 0.68) * 0.1 * level + rng.uniform(0, 0.06)
        bpy.ops.mesh.primitive_cube_add(size=0.2, location=(d * math.cos(a), d * math.sin(a), z))
        o = bpy.context.active_object
        o.scale = (rng.uniform(0.7, 1.3), rng.uniform(0.6, 1.1), rng.uniform(0.5, 0.9))
        o.rotation_euler = (rng.uniform(0, 1), rng.uniform(0, 1), rng.uniform(0, math.tau))
        o.data.materials.append(coal)


def tar(level, rng):
    """M49: tjæretønner – én til fire tønner med jernband og svart tjære i lokket"""
    wood = mat("tonne", (0.30, 0.20, 0.11), (0.45, 0.31, 0.17), 6.0, 0.5)
    hoop = mat("band", (0.10, 0.10, 0.11), (0.18, 0.18, 0.19), 10.0, 0.4)
    pitch = mat("tjaere", (0.02, 0.015, 0.01), (0.05, 0.04, 0.03), 4.0, 0.1)
    spots = [(0, 0), (-0.45, 0.45), (0.45, -0.45), (0.45, 0.45)][:level + 1]
    if level == 0:
        spots = [(0, 0)]
    for (x, y) in spots:
        r = 0.42 if level > 0 else 0.55
        bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=r, depth=0.9, location=(x, y, 0.45))
        o = bpy.context.active_object
        o.data.materials.append(wood)
        for z in (0.2, 0.7):
            bpy.ops.mesh.primitive_torus_add(major_radius=r * 1.02, minor_radius=0.03, location=(x, y, z))
            bpy.context.active_object.data.materials.append(hoop)
        bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=r * 0.88, depth=0.02, location=(x, y, 0.905))
        bpy.context.active_object.data.materials.append(pitch)


DOG_COLORS = [((0.12, 0.10, 0.08), (0.85, 0.82, 0.76)), ((0.45, 0.30, 0.16), (0.80, 0.66, 0.46)),
              ((0.30, 0.28, 0.26), (0.62, 0.60, 0.56))]


def dog(level, rng):
    """Gjeterhund (M52) sett ovenfra: liggende hunder med lys bringe, spisse ører og bøyd hale (1, 1, 2 eller 3)"""
    n = [1, 1, 2, 3][level]
    spots = [(0.0, 0.0)] if n == 1 else [(-0.05, -0.42), (0.05, 0.42)] if n == 2 else [(-0.1, -0.55), (0.1, 0.0), (-0.1, 0.55)]
    for i, (x, y) in enumerate(spots[:n]):
        dark, light = DOG_COLORS[(i + level) % len(DOG_COLORS)]
        rot = rng.uniform(-0.3, 0.3)
        c, sn = math.cos(rot), math.sin(rot)
        def at(dx, dy, z):
            return (x + dx * c - dy * sn, y + dx * sn + dy * c, z)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=0.32, location=at(-0.08, 0, 0.22))
        body = bpy.context.active_object
        body.scale = (1.45, 0.75, 0.6)
        body.rotation_euler = (0, 0, rot)
        smooth(body, mat("hund%d" % i, dark, light, 25.0, 0.6))
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=6, radius=0.13, location=at(0.32, 0, 0.3))
        chest = bpy.context.active_object
        chest.scale = (1.0, 1.1, 0.8)
        smooth(chest, mat("hundebringe%d" % i, light))
        bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, radius=0.14, location=at(0.5, 0, 0.32))
        head = bpy.context.active_object
        head.scale = (1.5, 0.95, 0.85)
        head.rotation_euler = (0, 0, rot)
        smooth(head, mat("hundehode%d" % i, dark))
        for sd in (-1, 1):
            bpy.ops.mesh.primitive_cone_add(vertices=6, radius1=0.06, radius2=0.0, depth=0.14, location=at(0.44, sd * 0.09, 0.45))
            ear = bpy.context.active_object
            ear.rotation_euler = (0, -0.3, rot)
            ear.data.materials.append(mat("hundehode%d" % i, dark))
        bpy.ops.mesh.primitive_torus_add(major_radius=0.14, minor_radius=0.045, location=at(-0.55, 0.08, 0.18))
        tail = bpy.context.active_object
        tail.scale = (1, 1, 0.5)
        tail.data.materials.append(mat("hund%d" % i, dark, light, 25.0, 0.6))


def box(x, y, z, sx, sy, sz, m, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(x, y, z))
    o = bpy.context.active_object
    o.scale = (sx, sy, sz)
    o.rotation_euler = rot
    o.data.materials.append(m)
    return o


def cart(level, rng):
    """Vogn (M61) sett ovenfra, mot øst: plan av bord med karmer, to jernbeslåtte hjul og drag framover"""
    tone = [0.0, 0.05, -0.04, 0.02][level]
    wood = mat("vogn%d" % level, (0.40 + tone, 0.27 + tone, 0.14 + tone), (0.60 + tone, 0.43 + tone, 0.25 + tone), 14.0, 0.5)
    dark = mat("vognkarm%d" % level, (0.24, 0.15, 0.08), (0.36, 0.24, 0.13), 12.0, 0.5)
    iron_m = mat("beslag", (0.10, 0.10, 0.11), (0.20, 0.20, 0.21), 20.0, 0.3, 0.5)
    for i in range(5):
        box(-0.35, -0.48 + i * 0.24, 0.62, 1.7, 0.21, 0.06, wood)
    for s in (-1, 1):
        box(-0.35, s * 0.62, 0.76, 1.75, 0.07, 0.26, dark)
        box(0.85, s * 0.36, 0.6, 1.1, 0.07, 0.07, dark)   # dragene
        bpy.ops.mesh.primitive_torus_add(major_radius=0.5, minor_radius=0.055, location=(-0.4, s * 0.78, 0.5), rotation=(math.pi / 2, 0, 0))
        bpy.context.active_object.data.materials.append(iron_m)
        for k in range(4):
            box(-0.4, s * 0.78, 0.5, 0.95, 0.05, 0.05, dark, (0, k * math.pi / 4, 0))
    box(-1.2, 0, 0.76, 0.07, 1.25, 0.26, dark)
    box(0.5, 0, 0.76, 0.07, 1.25, 0.26, dark)


def pack_saddle(level, rng):
    """Kløvsal (M61): tresal med skinnpute og to kurver, 1–4 saler"""
    spots = [[(0, 0)], [(-0.5, 0), (0.5, 0)], [(-0.5, 0.5), (0.5, 0.5), (0, -0.5)], [(-0.5, 0.5), (0.5, 0.5), (-0.5, -0.5), (0.5, -0.5)]][level]
    leather = mat("skinnpute", (0.30, 0.17, 0.09), (0.44, 0.27, 0.15), 10.0, 0.4)
    wood = mat("saltre", (0.52, 0.38, 0.22), (0.68, 0.52, 0.32), 14.0, 0.4)
    wicker = mat("kurv", (0.40, 0.30, 0.17), (0.58, 0.45, 0.27), 9.0, 0.5)
    for (x, y) in spots:
        box(x, y, 0.2, 0.5, 0.36, 0.2, leather)
        for dx in (-0.16, 0.16):
            box(x + dx, y, 0.36, 0.06, 0.5, 0.08, wood)
        for s in (-1, 1):
            bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=0.15, depth=0.26, location=(x, y + s * 0.3, 0.2))
            o = bpy.context.active_object
            o.scale = (1.35, 0.85, 1)
            o.data.materials.append(wicker)


def wheel(x, y, r, m, depth=0.06):
    bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=depth * 0.6, location=(x, y, r), rotation=(math.pi / 2, 0, 0))
    bpy.context.active_object.data.materials.append(m)
    for k in range(3):
        o = box(x, y, r, 2 * r, 0.04, 0.04, m)
        o.rotation_euler = (0, k * math.pi / 3, 0)


def horse_rake(level, rng):
    """Hesterive (M65): to høye hjul, en bred bom med krumme tinder, sete og skjæker"""
    iron_m = mat("rivejern", (0.10, 0.10, 0.11), (0.25, 0.24, 0.24), 25.0, 0.4, 0.5)
    green = mat("rivegronn", (0.10, 0.28, 0.14), (0.17, 0.40, 0.20), 15.0, 0.3, 0.6)
    wood = mat("skjaeker", (0.55, 0.42, 0.26), (0.72, 0.58, 0.38), 20.0)
    for sd in (-1, 1):
        wheel(0.1, sd * 1.12, 0.45, iron_m)
        box(0.75, sd * 0.28, 0.5, 1.2, 0.07, 0.07, wood)
    box(0.1, 0, 0.5, 0.14, 2.2, 0.12, green)
    for k in range(15):
        y = -1.0 + k * 2.0 / 14
        o = box(-0.3, y, 0.42, 0.75, 0.035, 0.05, iron_m)
        o.rotation_euler = (0, -0.45, 0)
    box(-0.15, 0, 0.85, 0.24, 0.32, 0.06, iron_m)


def plough(level, rng):
    """Stålplog (M65): ås, blankt veltefjøl, skjær og to styrer bak"""
    steel = mat("plogstaal", (0.45, 0.47, 0.50), (0.68, 0.70, 0.73), 20.0, 0.25, 0.8)
    red = mat("plograd", (0.50, 0.10, 0.07), (0.66, 0.16, 0.10), 15.0, 0.3, 0.6)
    wood = mat("plogstyre", (0.55, 0.42, 0.26), (0.72, 0.58, 0.38), 20.0)
    box(0.25, 0, 0.45, 1.7, 0.12, 0.12, red)
    o = box(-0.1, 0.2, 0.25, 0.95, 0.10, 0.42, steel)
    o.rotation_euler = (0.5, 0, 0.45)
    o = box(0.4, 0.02, 0.1, 0.45, 0.3, 0.06, steel)
    o.rotation_euler = (0, 0, 0.5)
    for sd in (-1, 1):
        o = box(-0.85, sd * 0.24, 0.6, 1.0, 0.07, 0.07, wood)
        o.rotation_euler = (0, 0.3, -sd * 0.22)
    wheel(0.95, 0, 0.18, steel)


def thresher(level, rng):
    """Treskeverk (M65): stor trekasse på fire hjul, svinghjul og reim på siden, halm ut bak"""
    wood = mat("treskekasse", (0.50, 0.24, 0.13), (0.66, 0.34, 0.19), 9.0, 0.4)
    top = mat("treskelokk", (0.62, 0.48, 0.30), (0.78, 0.63, 0.42), 9.0, 0.4)
    iron_m = mat("treskejern", (0.10, 0.10, 0.11), (0.25, 0.24, 0.24), 25.0, 0.4, 0.5)
    straw = mat("treskehalm", (0.70, 0.56, 0.26), (0.88, 0.74, 0.40), 20.0, 0.8)
    box(0.1, 0, 0.7, 1.9, 1.1, 0.9, wood)
    box(0.35, 0, 1.2, 1.1, 0.8, 0.12, top)
    box(0.55, 0, 1.28, 0.4, 0.6, 0.06, iron_m)
    for x in (-0.55, 0.75):
        for sd in (-1, 1):
            wheel(x, sd * 0.68, 0.26, iron_m)
    bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=0.36, depth=0.08, location=(0.2, 0.75, 0.85), rotation=(math.pi / 2, 0, 0))
    bpy.context.active_object.data.materials.append(iron_m)
    for k in range(26):
        o = box(-1.05 + rng.uniform(-0.2, 0.2), rng.uniform(-0.45, 0.45), 0.08 + rng.uniform(0, 0.25), 0.45, 0.035, 0.035, straw)
        o.rotation_euler = (0, rng.uniform(-0.4, 0.4), rng.uniform(0, math.pi))


def hand_tools(level, rng):
    """Håndverktøy (M65): øks, hammer, spade og ljå side om side, ett til fire"""
    steel = mat("verktoystaal", (0.38, 0.40, 0.43), (0.62, 0.64, 0.67), 20.0, 0.3, 0.8)
    wood = mat("skaftved", (0.55, 0.40, 0.23), (0.72, 0.55, 0.34), 16.0, 0.4)
    ys = [[0], [-0.35, 0.35], [-0.6, 0, 0.6], [-0.78, -0.26, 0.26, 0.78]][level]
    for k, y in enumerate(ys):
        box(-0.05, y, 0.08, 1.5, 0.09, 0.09, wood)
        if k == 0:
            box(0.62, y + 0.12, 0.09, 0.30, 0.34, 0.08, steel)
        elif k == 1:
            box(0.66, y, 0.12, 0.18, 0.46, 0.18, steel)
        elif k == 2:
            box(0.78, y, 0.07, 0.45, 0.34, 0.05, steel)
        else:
            for q in range(5):
                o = box(0.70 - q * q * 0.025, y - 0.05 - q * 0.14, 0.09, 0.12, 0.17, 0.04, steel)
                o.rotation_euler = (0, 0, -q * 0.14)


def horseshoes(level, rng):
    """Hestesko (M65): åpne buer av jern, flere med mengden"""
    iron_m = mat("skojern", (0.22, 0.22, 0.24), (0.42, 0.42, 0.44), 20.0, 0.35, 0.7)
    spots = [[(0, 0)], [(-0.42, 0), (0.42, 0)], [(-0.45, 0.42), (0.45, 0.42), (0, -0.42)],
             [(-0.45, 0.45), (0.45, 0.45), (-0.45, -0.45), (0.45, -0.45)]][level]
    for (x, y) in spots:
        turn = rng.uniform(-0.5, 0.5)
        for k in range(13):
            a = math.radians(-60 + k * 25) + turn
            o = box(x + 0.27 * math.cos(a), y + 0.33 * math.sin(a), 0.06, 0.12, 0.17, 0.08, iron_m)
            o.rotation_euler = (0, 0, a)


BUILD = {"tommer": timber, "ved": firewood, "korn": sacks, "stein": stones, "hoy": hay, "ost": cheese, "fisk": fish,
         "ku": cow, "mel": lambda level, rng: sacks(level, rng, True), "bord": planks, "myrmalm": ore, "jern": iron, "kjott": meat,
         "lin": flax, "klaer": clothes, "ull": wool, "sau": sheep,
         "skinn": hides, "geit": goat, "gris": pig, "hest": horse,   # M35
         "glass": glass, "ovn": stove, "slamaskin": mower,   # M42
         "poteter": potatoes,   # M45
         "torrfisk": stockfish,   # M48
         "kull": charcoal, "tjaere": tar,   # M49
         "hund": dog,   # M52
         "vogn": cart, "klovsal": pack_saddle,   # M61
         "hesterive": horse_rake, "stalplog": plough, "treskeverk": thresher, "redskap": hand_tools, "hestesko": horseshoes}   # M65


def clear_models():
    for o in list(bpy.data.objects):
        if o.type == "MESH" and o.name != "skyggefanger":
            bpy.data.objects.remove(o, do_unlink=True)


def render_cell(path):
    bpy.context.scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(path, check_existing=False)
    px = np.array(img.pixels[:], dtype=np.float32).reshape(CELL, CELL, 4)[::-1]
    bpy.data.images.remove(img)
    e = np.minimum(np.arange(CELL), np.arange(CELL)[::-1]).astype(np.float32)
    f = np.clip(e / 6.0, 0.0, 1.0)
    px[..., 3] *= np.minimum.outer(f, f)
    return px


def main():
    setup()
    atlas = np.zeros((CELL * ROWS, CELL * len(COLS), 4), dtype=np.float32)
    for c, name in enumerate(COLS):
        for row in range(ROWS):
            clear_models()
            BUILD[name](row, random.Random(c * 100 + row))
            px = render_cell(os.path.join(TMP, "%s_%d.png" % (name, row)))
            atlas[row * CELL:(row + 1) * CELL, c * CELL:(c + 1) * CELL] = px
            print("rendret", name, row, flush=True)
    h, w = atlas.shape[:2]
    out = bpy.data.images.new("atlas", w, h, alpha=True)
    out.pixels = atlas[::-1].ravel().tolist()
    out.filepath_raw = OUT
    out.file_format = "PNG"
    out.save()
    print("skrev", OUT)


if __name__ == "__main__":
    main()
