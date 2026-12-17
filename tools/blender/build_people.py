"""Folk sett rett ovenfra (grafikk 1): bygger enkle figurer og rendrer dem til game/assets/people_atlas.png, og
maska people_mask.png (rød = hår, grønn = hud), som shaderen farger etter portrettet (M58).

Kjør:
  "E:/Program Files/Blender Foundation/Blender 5.2/blender.exe" --background --python tools/blender/build_people.py -- [utmappe]

Atlas: celler på CELL×CELL piksler. Kolonne = retning * FRAMES + bilde, rad = type.
  Typer: 0 mann, 1 kvinne, 2 gutt, 3 jente, 4 gammel mann, 5 gammel kone, 6–9 de fire voksne barhodet (M58).
  Bilder: 0 står, 1–4 gange, 5 arbeid. Retning 0 = øst, så med klokka på skjermen i steg på 45°.
Lys fra nordvest (fast), skygge mot sørøst på en skyggefanger. Figuren står midt i cella, vendt mot +X før
den dreies. Blender-koordinater: X øst, Y nord, Z opp; kameraet ser rett ned.
"""
import math
import os
import sys

import bpy
import numpy as np

CELL = 32           # piksler per celle i atlaset
RENDER = 96         # rendres større og skaleres ned (renere kanter)
ORTHO = 1.25        # meter som en celle dekker
DIRS = 8
FRAMES = 6
TYPES = ["mann", "kvinne", "gutt", "jente", "gammel_mann", "gammel_kone", "mann_bar", "kvinne_bar", "gammel_mann_bar", "gammel_kone_bar"]
SWING = [0.0, 22.0, 0.0, -22.0, 0.0]   # bilde 0–4: beinsving i grader (gange 1–4)

TMP = os.path.join(os.environ.get("TEMP", "/tmp"), "sots_people")
os.makedirs(TMP, exist_ok=True)
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.join(ROOT, "game", "assets")
QUICK = "--quick" in argv     # prøve: bare retning 1 (sørøst)
if QUICK:
    OUT = argv[1] if len(argv) > 1 else TMP


def lin(c):
    """sRGB 0–1 → lineær (Principled BSDF bruker lineære farger)"""
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


_mats = {}


def mat(name, rgb, rough=0.85):
    if name in _mats:
        return _mats[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*lin(rgb), 1.0)
    b.inputs["Roughness"].default_value = rough
    _mats[name] = m
    return m


def clear_scene():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)


def setup_scene():
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 48
    sc.cycles.use_denoising = False
    sc.render.resolution_x = RENDER
    sc.render.resolution_y = RENDER
    sc.render.film_transparent = True
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("himmel") if not sc.world else sc.world
    sc.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (*lin((0.62, 0.68, 0.78)), 1.0)
    bg.inputs["Strength"].default_value = 1.1


def add_static():
    """Kamera, sol og skyggefanger (blir stående mellom figurene)"""
    cam_data = bpy.data.cameras.new("kamera")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = ORTHO
    cam = bpy.data.objects.new("kamera", cam_data)
    cam.location = (0, 0, 10)
    bpy.context.scene.collection.objects.link(cam)
    bpy.context.scene.camera = cam
    sun_data = bpy.data.lights.new("sol", "SUN")
    sun_data.energy = 4.0
    sun_data.angle = math.radians(6)
    sun = bpy.data.objects.new("sol", sun_data)
    # Lyset kommer fra nordvest, 70° over horisonten
    elev, az = math.radians(74), math.radians(135)   # az: fra øst mot nord
    d = (math.cos(elev) * math.cos(az), math.cos(elev) * math.sin(az), math.sin(elev))   # mot sola
    from mathutils import Vector
    sun.rotation_euler = Vector(d).to_track_quat("Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(sun)
    bpy.ops.mesh.primitive_plane_add(size=6, location=(0, 0, 0))
    ground = bpy.context.active_object
    ground.name = "skyggefanger"
    ground.is_shadow_catcher = True


# ---- byggeklosser --------------------------------------------------------------------------------
def _finish(o, m, parent):
    o.data.materials.append(m)
    for p in o.data.polygons:
        p.use_smooth = True
    if parent is not None:
        o.parent = parent
    return o


def cyl(r, depth, loc, m, parent=None, sx=1.0, sy=1.0, r2=None, verts=20):
    if r2 is None:
        bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=depth, location=loc)
    else:
        bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r, radius2=r2, depth=depth, location=loc)
    o = bpy.context.active_object
    o.scale = (sx, sy, 1.0)
    return _finish(o, m, parent)


def ball(r, loc, m, parent=None, s=(1.0, 1.0, 1.0)):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=r, location=loc)
    o = bpy.context.active_object
    o.scale = s
    return _finish(o, m, parent)


def box(size, loc, m, parent=None, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc, rotation=rot)
    o = bpy.context.active_object
    o.scale = size
    return _finish(o, m, parent)


def empty(name, loc, parent=None):
    e = bpy.data.objects.new(name, None)
    e.location = loc
    bpy.context.scene.collection.objects.link(e)
    if parent is not None:
        e.parent = parent
    return e


SKIN = (0.86, 0.68, 0.55)
LINEN = (0.88, 0.85, 0.76)
BLOND = (0.86, 0.73, 0.43)
SHOE = (0.17, 0.12, 0.08)

STYLE = {
    "mann": {"coat": (0.27, 0.33, 0.43), "legs": (0.33, 0.27, 0.20), "head": "lue", "headc": (0.72, 0.18, 0.12)},
    "kvinne": {"dress": (0.56, 0.16, 0.13), "bodice": (0.17, 0.20, 0.30), "apron": LINEN, "head": "skaut",
               "headc": (0.94, 0.92, 0.86)},
    "gutt": {"coat": (0.36, 0.43, 0.28), "legs": (0.36, 0.29, 0.21), "head": "hår", "headc": BLOND},
    "jente": {"dress": (0.30, 0.39, 0.60), "bodice": (0.30, 0.39, 0.60), "apron": LINEN, "head": "flette",
              "headc": BLOND},
    "gammel_mann": {"coat": (0.31, 0.25, 0.19), "legs": (0.22, 0.20, 0.18), "head": "hatt", "headc": (0.11, 0.10, 0.09)},
    "gammel_kone": {"dress": (0.14, 0.13, 0.13), "bodice": (0.14, 0.13, 0.13), "apron": (0.26, 0.28, 0.37),
                    "head": "skaut", "headc": (0.30, 0.27, 0.25)},
}

for _k, _head in (("mann", "hår"), ("kvinne", "knute"), ("gammel_mann", "krans"), ("gammel_kone", "knute")):   # M58: barhodet
    STYLE[_k + "_bar"] = dict(STYLE[_k], head=_head, headc=BLOND)
HAIRY = ("hår", "flette", "knute", "krans")


def build_person(kind):
    """Figur vendt mot +X. Gir (rot, bein[2], armer[2], redskap)"""
    st = STYLE[kind]
    child = kind in ("gutt", "jente")
    k = 0.8 if child else 1.0        # barn: kortere kropp, relativt større hode
    hk = 1.15 if child else 1.0
    root = empty("rot", (0, 0, 0))
    skirt = "dress" in st
    legs = []
    for s in (1, -1):
        piv = empty("hofte", (0, s * 0.1 * k, 0.88 * k), root)
        cyl(0.072 * k, 0.8 * k, (0, 0, -0.4 * k), mat("bein_" + kind, st.get("legs", (0.2, 0.18, 0.16))), piv)
        box((0.24 * k, 0.1 * k, 0.08 * k), (0.05 * k, 0, -0.82 * k), mat("sko", SHOE), piv)
        legs.append(piv)
    if skirt:
        dress = mat("kjole_" + kind, st["dress"])
        cyl(0.27 * k, 0.86 * k, (0, 0, 0.5 * k), dress, root, sx=0.95, sy=1.05, r2=0.15 * k)
        bod = mat("liv_" + kind, st["bodice"])
        cyl(0.13 * k, 0.5 * k, (0, 0, 1.18 * k), bod, root, sx=1.0, sy=1.45)
        ap = mat("forkle_" + kind, st["apron"])
        tilt = math.atan2(0.12, 0.86)
        box((0.03, 0.3 * k, 0.74 * k), (0.215 * k, 0, 0.5 * k), ap, root, rot=(0, -tilt, 0))
        ball(0.15 * k, (0, 0, 1.4 * k), bod, root, s=(0.95, 1.55, 0.55))
    else:
        coat = mat("kofte_" + kind, st["coat"])
        cyl(0.14 * k, 0.66 * k, (0, 0, 1.12 * k), coat, root, sx=1.0, sy=1.6)
        ball(0.15 * k, (0, 0, 1.42 * k), coat, root, s=(1.0, 1.65, 0.55))
        cyl(0.16 * k, 0.04 * k, (0, 0, 0.86 * k), mat("belte", (0.20, 0.14, 0.09)), root, sx=1.0, sy=1.5)
    arms = []
    sleeve = mat("arm_" + kind, st.get("coat", st.get("bodice")))
    for s in (1, -1):
        piv = empty("skulder", (0, s * 0.25 * k, 1.4 * k), root)
        cyl(0.055 * k, 0.56 * k, (0, 0, -0.28 * k), sleeve, piv)
        ball(0.05 * k, (0, 0, -0.6 * k), mat("hud", SKIN), piv)
        arms.append(piv)
    # Hode
    hz = (1.42 + 0.19 * hk) * k
    hr = 0.105 * hk * k
    ball(hr, (0.01, 0, hz), mat("hud", SKIN), root)
    hc = mat(st["head"] + "_" + kind, st["headc"])
    h = st["head"]
    if h == "lue":   # topplue med dusk bakover
        ball(hr * 1.1, (-0.005, 0, hz + 0.02), hc, root, s=(1.0, 1.0, 0.85))
        cyl(hr * 0.75, 0.24, (-0.12, 0, hz + 0.06), hc, root, r2=0.02).rotation_euler = (0, math.radians(-75), 0)
        ball(0.03, (-0.23, 0, hz + 0.02), mat("dusk", (0.9, 0.85, 0.7)), root)
    elif h == "skaut":   # hodeklut som henger ned bak
        ball(hr * 1.15, (-0.012, 0, hz + 0.012), hc, root, s=(1.0, 1.0, 0.9))
        box((0.1, 0.2, 0.18), (-0.1, 0, hz - 0.1), hc, root, rot=(0, math.radians(20), 0))
    elif h == "hår":
        ball(hr * 1.06, (-0.012, 0, hz + 0.015), hc, root, s=(1.0, 1.0, 0.85))
    elif h == "flette":
        ball(hr * 1.06, (-0.012, 0, hz + 0.015), hc, root, s=(1.0, 1.0, 0.85))
        cyl(0.03, 0.26, (-0.12, 0, hz - 0.12), hc, root).rotation_euler = (0, math.radians(25), 0)
    elif h == "knute":   # oppsatt hår med knute bak
        ball(hr * 1.07, (-0.012, 0, hz + 0.015), hc, root, s=(1.0, 1.0, 0.85))
        ball(hr * 0.5, (-hr * 1.1, 0, hz + 0.03), hc, root)
    elif h == "krans":   # tynt på issen
        ball(hr * 1.07, (-0.022, 0, hz - 0.005), hc, root, s=(1.0, 1.0, 0.85))
        ball(hr * 0.75, (0.012, 0, hz + 0.045), mat("hud", SKIN), root, s=(1.0, 1.0, 0.8))
    elif h == "hatt":   # svart hatt med brem
        cyl(0.17, 0.02, (0, 0, hz + 0.05), hc, root)
        cyl(0.1, 0.1, (0, 0, hz + 0.1), hc, root)
    # Redskap (bare i arbeidsbildet): skaft med jernhode, holdt foran
    tool = empty("redskap", (0.24 * k, 0, 0.9 * k), root)
    cyl(0.025, 0.5, (0, 0, 0), mat("skaft", (0.45, 0.32, 0.18)), tool).rotation_euler = (0, math.radians(70), 0)
    box((0.07, 0.14, 0.04), (0.22, 0, -0.08), mat("jern", (0.35, 0.36, 0.38), 0.5), tool)
    return root, legs, arms, tool


def pose(legs, arms, tool, frame):
    if frame == 5:   # arbeid: armene fram mot redskapet
        for p in legs:
            p.rotation_euler = (0, 0, 0)
        for a in arms:
            a.rotation_euler = (0, math.radians(-50), 0)
        tool.hide_render = False
        return
    tool.hide_render = True
    sw = math.radians(SWING[frame])
    legs[0].rotation_euler = (0, -sw, 0)
    legs[1].rotation_euler = (0, sw, 0)
    arms[0].rotation_euler = (0, sw * 0.8, 0)
    arms[1].rotation_euler = (0, -sw * 0.8, 0)


def apply_tool_visibility(tool):
    for c in tool.children_recursive:
        c.hide_render = tool.hide_render


def load_pixels(path):
    img = bpy.data.images.load(path)
    w, h = img.size
    a = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)[::-1]   # øverste rad først
    bpy.data.images.remove(img)
    return a


def downscale(a, n):
    """Boksfilter med forhåndsmultiplisert alfa"""
    f = a.shape[0] // n
    pm = a.copy()
    pm[..., :3] *= pm[..., 3:4]
    pm = pm.reshape(n, f, n, f, 4).mean(axis=(1, 3))
    out = pm.copy()
    al = out[..., 3:4]
    out[..., :3] = np.where(al > 1e-4, out[..., :3] / np.maximum(al, 1e-4), 0)
    return out


def save_png(a, path):
    h, w = a.shape[:2]
    img = bpy.data.images.new("ut", w, h, alpha=True)
    img.pixels[:] = np.clip(a[::-1], 0, 1).ravel().tolist()
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def mask_mat(which):
    """Rent lys: rødt for hår, grønt for hud, svart for resten"""
    name = "maske_" + which
    if name not in _mats:
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        nt = m.node_tree
        nt.nodes.clear()
        e = nt.nodes.new("ShaderNodeEmission")
        e.inputs["Color"].default_value = {"hår": (1, 0, 0, 1), "hud": (0, 1, 0, 1), "annet": (0, 0, 0, 1)}[which]
        nt.links.new(e.outputs[0], nt.nodes.new("ShaderNodeOutputMaterial").inputs["Surface"])
        _mats[name] = m
    return _mats[name]


def masked(root):
    """Bytter til maskematerialene; gir de ekte tilbake"""
    old = []
    for o in root.children_recursive:
        if o.type != "MESH":
            continue
        m = o.data.materials[0]
        old.append((o, m))
        which = "hud" if m.name.startswith("hud") else "hår" if m.name.split("_")[0] in HAIRY else "annet"
        o.data.materials[0] = mask_mat(which)
    return old


def main():
    clear_scene()
    setup_scene()
    add_static()
    atlas = np.zeros((len(TYPES) * CELL, DIRS * FRAMES * CELL, 4), dtype=np.float32)
    masks = np.zeros_like(atlas)
    sc = bpy.context.scene
    for t, kind in enumerate(TYPES):
        root, legs, arms, tool = build_person(kind)
        for d in range(DIRS):
            if QUICK and d not in (0, 1, 6):
                continue
            root.rotation_euler = (0, 0, -math.radians(45 * d))
            for f in range(FRAMES):
                pose(legs, arms, tool, f)
                apply_tool_visibility(tool)
                path = os.path.join(TMP, f"{kind}_{d}_{f}.png")
                sc.render.filepath = path
                bpy.ops.render.render(write_still=True)
                cell = downscale(load_pixels(path), CELL)
                col = d * FRAMES + f
                atlas[t * CELL:(t + 1) * CELL, col * CELL:(col + 1) * CELL] = cell
                old = masked(root)
                sc.cycles.samples = 12
                ground = bpy.data.objects["skyggefanger"]
                ground.hide_render = True
                path = os.path.join(TMP, "maske.png")
                sc.render.filepath = path
                bpy.ops.render.render(write_still=True)
                for o, m in old:
                    o.data.materials[0] = m
                sc.cycles.samples = 48
                ground.hide_render = False
                cell = downscale(load_pixels(path), CELL)
                cell[..., :3] *= cell[..., 3:4]
                cell[..., 3] = 1.0
                masks[t * CELL:(t + 1) * CELL, col * CELL:(col + 1) * CELL] = cell
        print(f"FOLK: {kind} ferdig", flush=True)
        for o in [root] + list(root.children_recursive):
            bpy.data.objects.remove(o, do_unlink=True)
    os.makedirs(OUT, exist_ok=True)
    save_png(atlas, os.path.join(OUT, "people_atlas.png"))
    save_png(masks, os.path.join(OUT, "people_mask.png"))
    print("FOLK: skrev", os.path.join(OUT, "people_atlas.png"), atlas.shape, flush=True)


main()
