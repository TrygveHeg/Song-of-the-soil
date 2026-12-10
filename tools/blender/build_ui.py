"""Vindusrammer og knapper (grafikk 1): rendres rett ovenfra til game/assets/ui/*.png (9-delte bilder).

Kjør:
  "E:/Program Files/Blender Foundation/Blender 5.2/blender.exe" --background --python tools/blender/build_ui.py -- [utmappe]

panel.png      128×128: mørk treramme med smijernsbeslag i hjørnene rundt en mørk, litt gjennomsiktig flate.
               Kantene som ikke strekkes er PANEL_MARGIN piksler (brukes i theme.tres).
button_*.png   96×32: planke med fasede kanter og en spiker i hver ende (normal, hover, pressed, disabled).
               Kantene er BUTTON_MARGIN piksler.
1 piksel = 1 cm i Blender; lys fra nordvest som for folk.
"""
import math
import os
import sys

import bpy
import numpy as np

SS = 2   # rendres i dobbel oppløsning og skaleres ned
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.join(ROOT, "game", "assets", "ui")
TMP = os.path.join(os.environ.get("TEMP", "/tmp"), "sots_ui")
os.makedirs(TMP, exist_ok=True)
PX = 0.01   # meter per piksel


def lin(c):
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for m in list(bpy.data.materials):
        bpy.data.materials.remove(m)


def setup(w, h):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 64
    sc.cycles.use_denoising = False
    sc.render.resolution_x = w * SS
    sc.render.resolution_y = h * SS
    sc.render.film_transparent = True
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.view_settings.view_transform = "Standard"
    if not sc.world:
        sc.world = bpy.data.worlds.new("himmel")
    sc.world.use_nodes = True
    bg = sc.world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (*lin((0.7, 0.72, 0.78)), 1.0)
    bg.inputs["Strength"].default_value = 0.6
    cd = bpy.data.cameras.new("kamera")
    cd.type = "ORTHO"
    cd.ortho_scale = max(w, h) * PX
    cam = bpy.data.objects.new("kamera", cd)
    cam.location = (0, 0, 5)
    sc.collection.objects.link(cam)
    sc.camera = cam
    sd = bpy.data.lights.new("sol", "SUN")
    sd.energy = 3.0
    sd.angle = math.radians(3)
    sun = bpy.data.objects.new("sol", sd)
    from mathutils import Vector
    elev, az = math.radians(55), math.radians(135)
    d = Vector((math.cos(elev) * math.cos(az), math.cos(elev) * math.sin(az), math.sin(elev)))
    sun.rotation_euler = d.to_track_quat("Z", "Y").to_euler()
    sc.collection.objects.link(sun)


def wood(name, rgb, scale=1.0, grain_x=True):
    """Tre med årer langs X (eller Y) og litt støy"""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Roughness"].default_value = 0.75
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (0.6 * scale, 14.0 * scale, 1.0) if grain_x else (14.0 * scale, 0.6 * scale, 1.0)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    wave = nt.nodes.new("ShaderNodeTexWave")
    wave.wave_type = "BANDS"
    wave.bands_direction = "Y" if grain_x else "X"
    wave.inputs["Scale"].default_value = 2.0
    wave.inputs["Distortion"].default_value = 6.0
    wave.inputs["Detail"].default_value = 3.0
    nt.links.new(mp.outputs["Vector"], wave.inputs["Vector"])
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 40.0
    nt.links.new(tc.outputs["Object"], noise.inputs["Vector"])
    mix = nt.nodes.new("ShaderNodeMix")
    mix.data_type = "FLOAT"
    mix.inputs["Factor"].default_value = 0.25
    nt.links.new(wave.outputs["Fac"], mix.inputs["A"])
    nt.links.new(noise.outputs["Fac"], mix.inputs["B"])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    dark = tuple(c * 0.5 for c in rgb)
    ramp.color_ramp.elements[0].color = (*lin(dark), 1.0)
    ramp.color_ramp.elements[1].color = (*lin(rgb), 1.0)
    nt.links.new(mix.outputs["Result"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], b.inputs["Base Color"])
    return m


def plain(name, rgb, rough=0.6, metal=0.0, alpha=1.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*lin(rgb), 1.0)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if alpha < 1.0:   # delvis gjennomsiktig flate (alfa i bildet)
        out = nt.nodes["Material Output"]
        tr = nt.nodes.new("ShaderNodeBsdfTransparent")
        mx = nt.nodes.new("ShaderNodeMixShader")
        mx.inputs["Fac"].default_value = alpha
        nt.links.new(tr.outputs["BSDF"], mx.inputs[1])
        nt.links.new(b.outputs["BSDF"], mx.inputs[2])
        nt.links.new(mx.outputs["Shader"], out.inputs["Surface"])
    return m


def bevel_box(x0, y0, x1, y1, z0, z1, m, bevel_px=2.0):
    """Boks i piksler (x mot høyre, y nedover som i bildet) med fasede kanter"""
    cx = ((x0 + x1) / 2) * PX
    cy = -((y0 + y1) / 2) * PX
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0, 0, (z0 + z1) / 2))
    o = bpy.context.active_object
    o.scale = ((x1 - x0) * PX, (y1 - y0) * PX, z1 - z0)
    bpy.ops.object.transform_apply(scale=True)
    o.location.x, o.location.y = cx, cy
    bv = o.modifiers.new("fas", "BEVEL")
    bv.width = bevel_px * PX
    bv.segments = 2
    o.data.materials.append(m)
    return o


def stud(x, y, r_px, z, m):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, radius=r_px * PX, location=(x * PX, -y * PX, z))
    o = bpy.context.active_object
    o.scale = (1, 1, 0.45)
    for p in o.data.polygons:
        p.use_smooth = True
    o.data.materials.append(m)
    return o


def center_offset(w, h):
    """Flytter alt slik at bildets øvre venstre hjørne er (0, 0) i pikselkoordinater"""
    for o in bpy.context.scene.objects:
        if o.type == "MESH":
            o.location.x -= w / 2 * PX
            o.location.y += h / 2 * PX


def render(name, w, h):
    sc = bpy.context.scene
    path = os.path.join(TMP, name + ".png")
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(path)
    a = np.array(img.pixels[:], dtype=np.float32).reshape(h * SS, w * SS, 4)
    bpy.data.images.remove(img)
    pm = a.copy()
    pm[..., :3] *= pm[..., 3:4]
    pm = pm.reshape(h, SS, w, SS, 4).mean(axis=(1, 3))
    al = pm[..., 3:4]
    pm[..., :3] = np.where(al > 1e-4, pm[..., :3] / np.maximum(al, 1e-4), 0)
    out = bpy.data.images.new(name, w, h, alpha=True)
    out.pixels[:] = np.clip(pm, 0, 1).ravel().tolist()
    os.makedirs(OUT, exist_ok=True)
    out.filepath_raw = os.path.join(OUT, name + ".png")
    out.file_format = "PNG"
    out.save()
    bpy.data.images.remove(out)
    print("UI: skrev", name, w, h, flush=True)


# ---- vindusramme -----------------------------------------------------------------------------------
PANEL = 128
FRAME = 11      # rammebredde i piksler
PANEL_MARGIN = 18


def build_panel():
    clear()
    setup(PANEL, PANEL)
    inner = plain("flate", (0.10, 0.09, 0.08), rough=0.9, alpha=0.9)
    bevel_box(FRAME - 2, FRAME - 2, PANEL - FRAME + 2, PANEL - FRAME + 2, 0.0, 0.005, inner, 0.5)
    w_h = wood("ramme_vannrett", (0.36, 0.25, 0.15), grain_x=True)
    w_v = wood("ramme_loddrett", (0.36, 0.25, 0.15), grain_x=False)
    # Fire planker; de vannrette går helt ut, de loddrette mellom dem
    bevel_box(0, 0, PANEL, FRAME, 0.0, 0.05, w_h, 2.5)
    bevel_box(0, PANEL - FRAME, PANEL, PANEL, 0.0, 0.05, w_h, 2.5)
    bevel_box(0, FRAME - 1, FRAME, PANEL - FRAME + 1, 0.0, 0.045, w_v, 2.5)
    bevel_box(PANEL - FRAME, FRAME - 1, PANEL, PANEL - FRAME + 1, 0.0, 0.045, w_v, 2.5)
    # Smijernsbeslag i hjørnene (vinkel) med nagler
    iron = plain("jern", (0.20, 0.20, 0.21), rough=0.45, metal=0.8)
    rivet = plain("nagle", (0.42, 0.40, 0.38), rough=0.35, metal=0.9)
    L, T = 17, 6
    for (cx, cy, sx, sy) in [(0, 0, 1, 1), (PANEL, 0, -1, 1), (0, PANEL, 1, -1), (PANEL, PANEL, -1, -1)]:
        x0, x1 = sorted((cx + sx * 1, cx + sx * L))
        y0, y1 = sorted((cy + sy * 1, cy + sy * T))
        bevel_box(x0, y0, x1, y1, 0.05, 0.062, iron, 1.0)
        x0, x1 = sorted((cx + sx * 1, cx + sx * T))
        y0, y1 = sorted((cy + sy * 1, cy + sy * L))
        bevel_box(x0, y0, x1, y1, 0.05, 0.062, iron, 1.0)
        stud(cx + sx * 3.5, cy + sy * 3.5, 1.6, 0.064, rivet)
        stud(cx + sx * 13, cy + sy * 3.5, 1.3, 0.064, rivet)
        stud(cx + sx * 3.5, cy + sy * 13, 1.3, 0.064, rivet)
    center_offset(PANEL, PANEL)
    render("panel", PANEL, PANEL)


# ---- knapper ---------------------------------------------------------------------------------------
BW, BH = 96, 32
BUTTON_MARGIN = 10
BUTTONS = {
    "button_normal": ((0.36, 0.25, 0.15), 0.0, False),
    "button_hover": ((0.47, 0.34, 0.20), 0.0, False),
    "button_pressed": ((0.28, 0.19, 0.11), 0.0, True),
    "button_disabled": ((0.30, 0.29, 0.27), 0.0, False),
}


def build_button(name, rgb, _unused, pressed):
    clear()
    setup(BW, BH)
    if pressed:   # senket i en mørk fals
        bevel_box(0, 0, BW, BH, 0.0, 0.03, plain("fals", (0.07, 0.06, 0.05), rough=0.9), 1.0)
        bevel_box(2, 2, BW - 2, BH - 2, 0.0, 0.034, wood("planke", rgb), 1.5)
        z = 0.034
    else:
        bevel_box(0, 0, BW, BH, 0.0, 0.05, wood("planke", rgb), 3.0)
        z = 0.05
    nail = plain("spiker", (0.30, 0.29, 0.28) if "disabled" not in name else (0.35, 0.34, 0.33), rough=0.4, metal=0.85)
    stud(5, BH / 2, 1.8, z, nail)
    stud(BW - 5, BH / 2, 1.8, z, nail)
    center_offset(BW, BH)
    render(name, BW, BH)


def main():
    build_panel()
    for name, (rgb, a, pressed) in BUTTONS.items():
        build_button(name, rgb, a, pressed)


main()
