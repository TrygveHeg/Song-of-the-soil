"""Trær og steinblokker sett rett ovenfra (grafikk 3): bygger modeller og rendrer dem til game/assets/objects_atlas.png.

Kjør:
  "E:/Program Files/Blender Foundation/Blender 5.2/blender.exe" --background --python tools/blender/build_trees.py -- [utfil]

Atlas (brukes av game/shaders/objects.gdshader):
  Kolonne = slag × VARIANTS + variant (slag 0 løvtre, 1 gran, 2 bjørk, 3 steinblokk; objekttype 1–4 → slag type−1),
  rad = størrelse (0–3, 4–7, 8–11, 12–15). CELL×CELL piksler per celle; en celle dekker 3×3 ruter (9 m), slik at
  store kroner og skygger når inn i naborutene. Gjennomsiktig bakgrunn.
Lys fra nordvest (som folk og bakke), skygge mot sørøst på en skyggefanger. Blender: X øst, Y nord, Z opp.
"""
import math
import os
import random
import sys

import bpy
import numpy as np

CELL = 96          # piksler per celle (32 per rute)
TILES = 3          # ruter per celle
METERS = 3.0 * TILES
KINDS = ["lov", "gran", "bjork", "stein"]
VARIANTS = 4
ROWS = 4
RADIUS = {          # kronas (steinens) radius i meter per størrelsesrad
    "lov": [1.4, 2.2, 2.9, 3.5],
    "gran": [1.1, 1.7, 2.4, 3.1],
    "bjork": [1.1, 1.6, 2.2, 2.8],
    "stein": [0.6, 1.0, 1.5, 2.1],
}

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.join(ROOT, "game", "assets", "objects_atlas.png")
TMP = os.path.join(os.environ.get("TEMP", "/tmp"), "sots_trees")
os.makedirs(TMP, exist_ok=True)


def lin(c):
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


def setup():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 40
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
    cam.location = (0, 0, 40)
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
    bpy.ops.mesh.primitive_plane_add(size=40, location=(0, 0, 0))
    g = bpy.context.active_object
    g.name = "skyggefanger"
    g.is_shadow_catcher = True


def material(name, dark, light, bump=0.6, scale=3.0, lichen=None, rough=0.9):
    """Farge mellom dark og light etter støy (objektkoordinater), med relieff; lichen = (farge, andel)"""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    n = nt.nodes
    bsdf = n["Principled BSDF"]
    bsdf.inputs["Roughness"].default_value = rough
    tc = n.new("ShaderNodeTexCoord")
    noise = n.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = scale
    noise.inputs["Detail"].default_value = 8.0
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
    ramp = n.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.3
    ramp.color_ramp.elements[0].color = (*lin(dark), 1.0)
    ramp.color_ramp.elements[1].position = 0.7
    ramp.color_ramp.elements[1].color = (*lin(light), 1.0)
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    col = ramp.outputs["Color"]
    if lichen is not None:
        ln = n.new("ShaderNodeTexNoise")
        ln.inputs["Scale"].default_value = scale * 2.2
        ln.inputs["Detail"].default_value = 4.0
        nt.links.new(tc.outputs["Object"], ln.inputs["Vector"])
        lr = n.new("ShaderNodeValToRGB")
        lr.color_ramp.elements[0].position = 1.0 - lichen[1] - 0.04
        lr.color_ramp.elements[1].position = 1.0 - lichen[1] + 0.04
        nt.links.new(ln.outputs["Fac"], lr.inputs["Fac"])
        mix = n.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        nt.links.new(lr.outputs["Color"], mix.inputs[0])
        nt.links.new(col, mix.inputs[6])
        mix.inputs[7].default_value = (*lin(lichen[0]), 1.0)
        col = mix.outputs[2]
    nt.links.new(col, bsdf.inputs["Base Color"])
    bp = n.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = bump
    nt.links.new(noise.outputs["Fac"], bp.inputs["Height"])
    nt.links.new(bp.outputs["Normal"], bsdf.inputs["Normal"])
    return m


def displace(o, strength, size, seed):
    tex = bpy.data.textures.new("st%d" % seed, "CLOUDS")
    tex.noise_scale = size
    tex.noise_depth = 2
    m = o.modifiers.new("ujevn", "DISPLACE")
    m.texture = tex
    m.texture_coords = "GLOBAL"
    m.strength = strength
    m.mid_level = 0.5


def blob(r, loc, mat, rng, strength=0.35):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, radius=r, location=loc)
    o = bpy.context.active_object
    o.scale = (1.0, 1.0, 0.75)
    displace(o, strength * r, max(0.15, r * 0.5), rng.randrange(1 << 30))
    o.data.materials.append(mat)
    for p in o.data.polygons:
        p.use_smooth = True
    return o


def leafy(R, rng, mat, n, spread, rmin, rmax, gaps=0.0):
    """Løvkrone: klase av ujevne kuler innenfor radius R (bjørk: flere hull)"""
    blob(R * 0.5, (0, 0, R * 0.9), mat, rng)
    for _ in range(n):
        a = rng.uniform(0, math.tau)
        d = R * spread * math.sqrt(rng.uniform(0.05, 1.0))
        if gaps > 0 and rng.random() < gaps:
            continue
        r = R * rng.uniform(rmin, rmax)
        x, y = d * math.cos(a), d * math.sin(a)
        blob(r, (x, y, R * (0.6 + 0.4 * (1.0 - d / R)) + rng.uniform(-0.1, 0.1) * R), mat, rng)


def spruce(R, rng, mat, dark):
    """Gran: lag av greiner rundt stammen, smalere oppover"""
    tiers = 6
    H = R * 1.8
    for k in range(tiers):
        f = k / tiers
        rk = R * (1.0 - f) ** 0.85 * rng.uniform(0.9, 1.05)
        z = H * f + 0.2
        nb = 14 if k < tiers - 2 else 9
        off = rng.uniform(0, math.tau)
        for b in range(nb):
            a = off + b * math.tau / nb + rng.uniform(-0.15, 0.15)
            ln = rk * rng.uniform(0.85, 1.05)
            bpy.ops.mesh.primitive_cone_add(vertices=6, radius1=max(0.16, 0.42 * ln), radius2=0.02, depth=ln,
                                            location=(math.cos(a) * ln * 0.5, math.sin(a) * ln * 0.5, z))
            o = bpy.context.active_object
            o.rotation_euler = (0, math.pi / 2 + 0.25, a)   # liggende, peker utover og litt ned
            o.scale = (1.0, 0.7, 1.0)
            o.data.materials.append(mat if (b + k) % 3 else dark)
    bpy.ops.mesh.primitive_cone_add(vertices=10, radius1=R * 0.55, radius2=0.0, depth=H, location=(0, 0, H * 0.5 + 0.2))
    bpy.context.active_object.data.materials.append(dark)   # kjernen fyller mellom greinene


def boulder(R, rng, mat):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=4, radius=R, location=(0, 0, R * 0.2))
    o = bpy.context.active_object
    o.scale = (rng.uniform(0.85, 1.15), rng.uniform(0.8, 1.1), rng.uniform(0.45, 0.6))
    o.rotation_euler = (0, 0, rng.uniform(0, math.tau))
    displace(o, 0.35 * R, max(0.3, R * 0.7), rng.randrange(1 << 30))
    o.data.materials.append(mat)
    # Kantete: flate skygger på noen av flatene
    for p in o.data.polygons:
        p.use_smooth = rng.random() < 0.6


def clear_models():
    for o in list(bpy.data.objects):
        if o.type == "MESH" and o.name != "skyggefanger":
            bpy.data.objects.remove(o, do_unlink=True)


def build(kind, row, var):
    rng = random.Random((KINDS.index(kind) * 1000 + row * 10 + var) * 7919)
    R = RADIUS[kind][row] * rng.uniform(0.92, 1.05)
    j = rng.uniform(-0.03, 0.03)   # litt annen farge per variant
    if kind == "lov":
        m = material("lov%d%d" % (row, var), (0.15 + j, 0.27 + j, 0.10), (0.34 + j, 0.46 + j, 0.20), scale=2.5)
        leafy(R, rng, m, 6 + row * 4, 0.72, 0.3, 0.48)
    elif kind == "bjork":
        m = material("bjork%d%d" % (row, var), (0.32 + j, 0.42 + j, 0.16), (0.56 + j, 0.62 + j, 0.30), scale=3.0)
        leafy(R, rng, m, 7 + row * 4, 0.8, 0.22, 0.36, gaps=0.2)
    elif kind == "gran":
        m = material("gran%d%d" % (row, var), (0.07 + j, 0.20 + j, 0.11), (0.18 + j, 0.36 + j, 0.20), scale=4.0, bump=0.8)
        dark = material("granm%d%d" % (row, var), (0.05, 0.14, 0.08), (0.12, 0.26, 0.15), scale=4.0, bump=0.8)
        spruce(R, rng, m, dark)
    else:
        m = material("stein%d%d" % (row, var), (0.30 + j, 0.30 + j, 0.29), (0.52 + j, 0.51 + j, 0.48), scale=2.0,
                     bump=1.0, lichen=((0.55, 0.58, 0.34), 0.25))
        boulder(R, rng, m)


def render_cell(path):
    bpy.context.scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(path, check_existing=False)
    px = np.array(img.pixels[:], dtype=np.float32).reshape(CELL, CELL, 4)[::-1]   # Blender: nederste rad først
    bpy.data.images.remove(img)
    # Skyggen og den svake himmelskyggen tones ut mot kanten av cella (ellers synes en firkant)
    e = np.minimum(np.arange(CELL), np.arange(CELL)[::-1]).astype(np.float32)
    f = np.clip(e / 10.0, 0.0, 1.0)
    px[..., 3] *= np.minimum.outer(f, f)
    return px


def main():
    setup()
    atlas = np.zeros((CELL * ROWS, CELL * len(KINDS) * VARIANTS, 4), dtype=np.float32)
    for k, kind in enumerate(KINDS):
        for row in range(ROWS):
            for var in range(VARIANTS):
                clear_models()
                build(kind, row, var)
                px = render_cell(os.path.join(TMP, "%s_%d_%d.png" % (kind, row, var)))
                c = k * VARIANTS + var
                atlas[row * CELL:(row + 1) * CELL, c * CELL:(c + 1) * CELL] = px
                print("rendret", kind, row, var, flush=True)
    h, w = atlas.shape[:2]
    out = bpy.data.images.new("atlas", w, h, alpha=True)
    out.pixels = atlas[::-1].ravel().tolist()
    out.filepath_raw = OUT
    out.file_format = "PNG"
    out.save()
    print("skrev", OUT)


main()
