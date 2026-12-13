"""Tak sett rett ovenfra (grafikk 3): sømløse taktekstuer til game/assets/roofs/.

Kjør:
  "E:/Program Files/Blender Foundation/Blender 5.2/blender.exe" --background --python tools/blender/build_roofs.py -- [utmappe]

Hvert bilde er SIZE×SIZE piksler. Langs mønet dekker det 4 ruter og gjentar seg sømløst (all støy er periodisk:
koordinaten langs mønet går rundt en sirkel, og mønsteret av spon og heller har en bredde som går opp i 4 ruter).
På tvers dekker det hele taket fra takfot til takfot og strekkes til byggets dybde i spillet.
To bilder per tak: <navn>_ew.png (mønet øst–vest, lys på nordsiden) og <navn>_ns.png (mønet nord–sør, lys på
vestsiden). Lys fra nordvest som for alt annet. Blender: X øst, Y nord, Z opp; én rute = 1 enhet.
"""
import math
import os
import sys

import bpy

SIZE = 256
PERIOD = 4.0       # ruter langs mønet per bilde
DEPTH = 4.0        # ruter fra takfot til takfot i bildet
RISE = 1.3         # mønehøyde (bare for lys og skygge)
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.join(ROOT, "game", "assets", "roofs")
os.makedirs(OUT, exist_ok=True)


def lin(c):
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


def setup():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 32
    sc.cycles.use_denoising = False
    sc.render.resolution_x = SIZE
    sc.render.resolution_y = SIZE
    sc.render.film_transparent = False
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGB"
    sc.view_settings.view_transform = "Standard"
    if not sc.world:
        sc.world = bpy.data.worlds.new("himmel")
    sc.world.use_nodes = True
    bg = sc.world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (*lin((0.7, 0.74, 0.82)), 1.0)
    bg.inputs["Strength"].default_value = 0.55
    cd = bpy.data.cameras.new("kamera")
    cd.type = "ORTHO"
    cd.ortho_scale = PERIOD
    cam = bpy.data.objects.new("kamera", cd)
    cam.location = (0, 0, 10)
    sc.collection.objects.link(cam)
    sc.camera = cam
    sd = bpy.data.lights.new("sol", "SUN")
    sd.energy = 2.6
    sd.angle = math.radians(2)
    sun = bpy.data.objects.new("sol", sd)
    from mathutils import Vector
    elev, az = math.radians(45), math.radians(135)
    d = Vector((math.cos(elev) * math.cos(az), math.cos(elev) * math.sin(az), math.sin(elev)))
    sun.rotation_euler = d.to_track_quat("Z", "Y").to_euler()
    sc.collection.objects.link(sun)


def roof_mesh():
    """Saltak med mønet langs X (lengre enn bildet, så kantene ikke synes)"""
    L = PERIOD * 3
    h = DEPTH / 2
    verts = [(-L, -h, 0), (L, -h, 0), (L, 0, RISE), (-L, 0, RISE), (-L, h, 0), (L, h, 0)]
    faces = [(0, 1, 2, 3), (3, 2, 5, 4)]
    me = bpy.data.meshes.new("tak")
    me.from_pydata(verts, [], faces)
    me.update()
    o = bpy.data.objects.new("tak", me)
    bpy.context.scene.collection.objects.link(o)
    sub = o.modifiers.new("del", "SUBSURF")
    sub.subdivision_type = "SIMPLE"
    sub.levels = sub.render_levels = 6
    return o


class N:
    def __init__(self, mat):
        self.nt = mat.node_tree
        self.n = self.nt.nodes
        self.link = self.nt.links.new
        self.bsdf = self.n["Principled BSDF"]
        self.bsdf.inputs["Roughness"].default_value = 0.9
        tc = self.n.new("ShaderNodeTexCoord")
        sep = self.n.new("ShaderNodeSeparateXYZ")
        self.link(tc.outputs["Object"], sep.inputs[0])
        self.x, self.y = sep.outputs[0], sep.outputs[1]
        # Periodisk langs mønet: (cos, sin) av x · 2π / PERIOD
        ang = self.math("MULTIPLY", self.x, 2 * math.pi / PERIOD)
        c = self.math("COSINE", ang)
        s = self.math("SINE", ang)
        self.ay = self.math("ABSOLUTE", self.y)   # avstand fra mønet
        self.c, self.s = c, s

    def math(self, op, a, b=None):
        m = self.n.new("ShaderNodeMath")
        m.operation = op
        for i, v in enumerate([a, b]):
            if v is None:
                continue
            if isinstance(v, (int, float)):
                m.inputs[i].default_value = v
            else:
                self.link(v, m.inputs[i])
        return m.outputs[0]

    def noise(self, radius, yscale, detail=6.0, rough=0.55):
        """Periodisk 3D-støy: (R cos, R sin, y · yscale)"""
        comb = self.n.new("ShaderNodeCombineXYZ")
        self.link(self.math("MULTIPLY", self.c, radius), comb.inputs[0])
        self.link(self.math("MULTIPLY", self.s, radius), comb.inputs[1])
        self.link(self.math("MULTIPLY", self.y, yscale), comb.inputs[2])
        t = self.n.new("ShaderNodeTexNoise")
        t.inputs["Scale"].default_value = 1.0
        t.inputs["Detail"].default_value = detail
        t.inputs["Roughness"].default_value = rough
        self.link(comb.outputs[0], t.inputs["Vector"])
        return t.outputs["Fac"]

    def ramp(self, fac, stops):
        r = self.n.new("ShaderNodeValToRGB")
        els = r.color_ramp.elements
        while len(els) < len(stops):
            els.new(0.5)
        for e, (pos, col) in zip(els, stops):
            e.position = pos
            e.color = (*lin(col), 1.0)
        self.link(fac, r.inputs["Fac"])
        return r.outputs["Color"]

    def mix(self, fac, a, b, mode="MIX"):
        m = self.n.new("ShaderNodeMix")
        m.data_type = "RGBA"
        m.blend_type = mode
        self.link(fac, m.inputs[0]) if not isinstance(fac, (int, float)) else None
        if isinstance(fac, (int, float)):
            m.inputs[0].default_value = fac
        self.link(a, m.inputs[6])
        self.link(b, m.inputs[7])
        return m.outputs[2]

    def bump(self, h, strength, dist=0.05):
        b = self.n.new("ShaderNodeBump")
        b.inputs["Strength"].default_value = strength
        b.inputs["Distance"].default_value = dist
        self.link(h, b.inputs["Height"])
        self.link(b.outputs["Normal"], self.bsdf.inputs["Normal"])

    def rows(self, width, height):
        """Rader av spon/heller: (radfuge, plankefuge) som 0..1, forskjøvet annenhver rad. width går opp i PERIOD."""
        row = self.math("FLOOR", self.math("DIVIDE", self.ay, height))
        fy = self.math("FRACT", self.math("DIVIDE", self.ay, height))
        shift = self.math("MULTIPLY", self.math("MODULO", row, 2.0), 0.5)
        u = self.math("ADD", self.math("DIVIDE", self.x, width), shift)
        fx = self.math("FRACT", u)
        return fx, fy


def turf(m):
    g = N(m)
    big = g.noise(1.6, 2.5, 4.0)        # samme skala begge veier: 2π·1,6/4 ≈ 2,5 per rute
    fine = g.noise(9.0, 14.0, 8.0, 0.6)
    col = g.ramp(big, [(0.25, (0.31, 0.37, 0.17)), (0.75, (0.38, 0.44, 0.21))])   # svak storskala: unngår ruter
    tufts = g.ramp(fine, [(0.45, (0.20, 0.25, 0.11)), (0.7, (0.52, 0.58, 0.30))])
    c = g.mix(0.6, col, tufts)
    # Litt visnet gras nær takfoten
    edge = g.math("GREATER_THAN", g.ay, DEPTH / 2 - 0.18)
    dry = g.ramp(fine, [(0.3, (0.42, 0.38, 0.22)), (0.8, (0.55, 0.50, 0.30))])
    c = g.mix(g.math("MULTIPLY", edge, 0.7), c, dry)
    g.link(c, g.bsdf.inputs["Base Color"])
    g.bump(g.math("ADD", g.math("MULTIPLY", big, 0.3), fine), 0.8, 0.06)


def tiled(m, width, height, dark, light, groove, var_radius):
    g = N(m)
    fx, fy = g.rows(width, height)
    # Fuger: mørk stripe nederst i hver rad (overlappen) og smal stripe mellom flisene
    gy = g.math("LESS_THAN", fy, 0.16)
    gx = g.math("LESS_THAN", g.math("ABSOLUTE", g.math("SUBTRACT", fx, 0.5)), 0.03)
    seam = g.math("MAXIMUM", gy, gx)
    tone = g.noise(var_radius, 3.0, 5.0)
    col = g.ramp(tone, [(0.3, dark), (0.7, light)])
    c = g.mix(g.math("MULTIPLY", seam, 0.75), col, g.ramp(tone, [(0.0, groove), (1.0, groove)]))
    g.link(c, g.bsdf.inputs["Base Color"])
    # Hver flis heller litt: lavest ved fugen, høyest øverst
    h = g.math("SUBTRACT", g.math("MULTIPLY", fy, 0.6), g.math("MULTIPLY", seam, 0.5))
    g.bump(g.math("ADD", h, g.math("MULTIPLY", tone, 0.3)), 0.7, 0.04)


ROOFS = {
    "torv": turf,
    "spon": lambda m: tiled(m, PERIOD / 16, 0.16, (0.30, 0.25, 0.20), (0.44, 0.37, 0.29), (0.14, 0.11, 0.09), 7.0),
    "skifer": lambda m: tiled(m, PERIOD / 10, 0.24, (0.27, 0.29, 0.32), (0.42, 0.44, 0.47), (0.12, 0.13, 0.14), 6.0),
}


def main():
    setup()
    roof = roof_mesh()
    for name, make in ROOFS.items():
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        make(m)
        roof.data.materials.clear()
        roof.data.materials.append(m)
        for tag, rot in [("ew", 0.0), ("ns", math.pi / 2)]:
            roof.rotation_euler = (0, 0, rot)
            bpy.context.scene.render.filepath = os.path.join(OUT, "%s_%s.png" % (name, tag))
            bpy.ops.render.render(write_still=True)
            print("skrev", name, tag, flush=True)


main()
