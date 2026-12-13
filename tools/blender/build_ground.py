"""Bakketeksturer for dalkartet (grafikk 2): sømløse bilder sett rett ovenfra til game/assets/ground/.

Kjør:
  "E:/Program Files/Blender Foundation/Blender 5.2/blender.exe" --background --python tools/blender/build_ground.py -- [utmappe]

Hvert bilde er SIZE×SIZE piksler og dekker 4×4 ruter (12 m) i dalen. Sømløst fordi all støy er 4D-støy på en
torus: (cos u, sin u, cos v, sin v) · R, slik at venstre/høyre og topp/bunn møtes. Relieff (bump) regnes av høyden
fra den samme støyen, så lyset også blir sømløst. Koordinatene er objektkoordinater med periode 2 (bildets bredde). Lys fra nordvest som for folk og rammer.
Rekkefølgen i TEXTURES er lagindeksen i game/shaders/terrain.gdshader.
"""
import math
import os
import sys

import bpy

SIZE = 256
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.join(ROOT, "game", "assets", "ground")
ONLY = argv[1].split(",") if len(argv) > 1 else None


def lin(c):
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


def setup():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 24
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
    cd.ortho_scale = 2.0
    cam = bpy.data.objects.new("kamera", cd)
    cam.location = (0, 0, 5)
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
    bpy.ops.mesh.primitive_plane_add(size=2.4, location=(0, 0, 0))
    return bpy.context.active_object


class G:
    """Hjelper for nodetreet: sømløse støyfunksjoner på torus-koordinater"""

    def __init__(self, mat):
        self.nt = mat.node_tree
        self.nodes = self.nt.nodes
        self.link = self.nt.links.new
        self.bsdf = self.nodes["Principled BSDF"]
        self.bsdf.inputs["Roughness"].default_value = 0.9
        tc = self.nodes.new("ShaderNodeTexCoord")
        sep = self.nodes.new("ShaderNodeSeparateXYZ")
        # Objektkoordinater: bildet dekker x, y i [-1, 1], så perioden er 2 (flaten er større enn bildet,
        # slik at kantpikslene ikke fanger opp himmelen)
        self.link(tc.outputs["Object"], sep.inputs["Vector"])
        tau = math.pi
        parts = []
        for comp, fn in (("X", "COSINE"), ("X", "SINE"), ("Y", "COSINE"), ("Y", "SINE")):
            m = self.nodes.new("ShaderNodeMath")
            m.operation = "MULTIPLY"
            m.inputs[1].default_value = tau
            self.link(sep.outputs[comp], m.inputs[0])
            f = self.nodes.new("ShaderNodeMath")
            f.operation = fn
            self.link(m.outputs[0], f.inputs[0])
            parts.append(f)
        comb = self.nodes.new("ShaderNodeCombineXYZ")
        for i in range(3):
            self.link(parts[i].outputs[0], comb.inputs[i])
        self.vec = comb.outputs["Vector"]
        self.w = parts[3].outputs[0]
        self.seed = 0

    def _offset(self):
        """Ulik forskyvning per kall, så lagene ikke blir like"""
        self.seed += 1
        add = self.nodes.new("ShaderNodeVectorMath")
        add.operation = "ADD"
        add.inputs[1].default_value = (self.seed * 7.31, self.seed * 3.17, self.seed * 5.71)
        self.link(self.vec, add.inputs[0])
        return add.outputs["Vector"]

    def noise(self, scale, detail=4.0, rough=0.55, distortion=0.0):
        n = self.nodes.new("ShaderNodeTexNoise")
        n.noise_dimensions = "4D"
        n.inputs["Scale"].default_value = scale
        n.inputs["Detail"].default_value = detail
        n.inputs["Roughness"].default_value = rough
        n.inputs["Distortion"].default_value = distortion
        self.link(self._offset(), n.inputs["Vector"])
        self.link(self.w, n.inputs["W"])
        return n.outputs["Fac"]

    def voronoi(self, scale, feature="F1", out="Distance", rand=1.0):
        v = self.nodes.new("ShaderNodeTexVoronoi")
        v.voronoi_dimensions = "4D"
        v.feature = feature
        v.inputs["Scale"].default_value = scale
        v.inputs["Randomness"].default_value = rand
        self.link(self._offset(), v.inputs["Vector"])
        self.link(self.w, v.inputs["W"])
        return v.outputs[out]

    def ramp(self, fac, stops):
        """stops: [(pos, (r, g, b))] i sRGB"""
        r = self.nodes.new("ShaderNodeValToRGB")
        els = r.color_ramp.elements
        while len(els) < len(stops):
            els.new(0.5)
        for e, (p, c) in zip(els, stops):
            e.position = p
            e.color = (*lin(c), 1.0)
        self.link(fac, r.inputs["Fac"])
        return r.outputs["Color"]

    def math(self, op, a, b=None, clamp=False):
        m = self.nodes.new("ShaderNodeMath")
        m.operation = op
        m.use_clamp = clamp
        for i, x in enumerate((a, b)):
            if x is None:
                continue
            if isinstance(x, (int, float)):
                m.inputs[i].default_value = x
            else:
                self.link(x, m.inputs[i])
        return m.outputs[0]

    def step(self, fac, lo, hi):
        """0 under lo, 1 over hi, glatt mellom"""
        m = self.nodes.new("ShaderNodeMapRange")
        m.interpolation_type = "SMOOTHSTEP"
        m.inputs["From Min"].default_value = lo
        m.inputs["From Max"].default_value = hi
        self.link(fac, m.inputs["Value"])
        return m.outputs["Result"]

    def mix(self, fac, a, b):
        m = self.nodes.new("ShaderNodeMix")
        m.data_type = "RGBA"
        for i, x in ((0, fac), (6, a), (7, b)):
            if isinstance(x, (int, float)):
                m.inputs[i].default_value = x
            elif isinstance(x, tuple):
                m.inputs[i].default_value = (*lin(x), 1.0)
            else:
                self.link(x, m.inputs[i])
        return m.outputs[2]

    def color(self, c):
        self.link(c, self.bsdf.inputs["Base Color"])

    def bump(self, height, strength=0.5, distance=0.02):
        b = self.nodes.new("ShaderNodeBump")
        b.inputs["Strength"].default_value = strength
        b.inputs["Distance"].default_value = distance
        self.link(height, b.inputs["Height"])
        self.link(b.outputs["Normal"], self.bsdf.inputs["Normal"])

    def rough(self, v):
        if isinstance(v, (int, float)):
            self.bsdf.inputs["Roughness"].default_value = v
        else:
            self.link(v, self.bsdf.inputs["Roughness"])


# ---- oppskrifter -----------------------------------------------------------------------------------
# Skala: torusradius 1 → Scale s gir omtrent s/1,6 mønstre over bildet (12 m).
def eng(g):
    base = g.ramp(g.noise(3.0, 6), [(0.3, (0.30, 0.43, 0.18)), (0.7, (0.44, 0.55, 0.24))])
    blades = g.noise(90.0, 3, 0.7, 2.0)
    c = g.mix(g.math("MULTIPLY", g.step(blades, 0.45, 0.75), 0.35), base, (0.55, 0.62, 0.30))
    flowers = g.step(g.voronoi(28.0), 0.0, 0.06)
    flowers = g.math("MULTIPLY", g.math("SUBTRACT", 1.0, flowers), g.step(g.noise(6.0, 2), 0.55, 0.6))
    c = g.mix(g.math("MULTIPLY", flowers, 0.9), c, (0.92, 0.88, 0.55))
    g.color(c)
    g.bump(blades, 0.35)


def barskog(g):
    moss = g.ramp(g.noise(5.0, 6), [(0.3, (0.18, 0.27, 0.12)), (0.75, (0.30, 0.38, 0.17))])
    needles = g.step(g.noise(4.0, 4), 0.5, 0.6)
    litter = g.ramp(g.noise(60.0, 3, 0.6, 3.0), [(0.3, (0.30, 0.22, 0.13)), (0.7, (0.45, 0.33, 0.19))])
    c = g.mix(needles, moss, litter)
    h = g.noise(40.0, 5)
    g.color(c)
    g.bump(h, 0.5)


def lovskog(g):
    leaves = g.voronoi(45.0, "F1", "Color")
    sep = g.nodes.new("ShaderNodeSeparateColor")
    g.link(leaves, sep.inputs["Color"])
    c = g.ramp(sep.outputs[0], [(0.0, (0.34, 0.27, 0.15)), (0.5, (0.45, 0.36, 0.20)), (1.0, (0.50, 0.42, 0.22))])
    # Sommerlig løvskogbunn: mest urter og gress, visne løv i flekker
    herbs = g.ramp(g.noise(30.0, 4, 0.6, 1.0), [(0.3, (0.27, 0.38, 0.16)), (0.7, (0.38, 0.48, 0.21))])
    grass = g.step(g.noise(4.0, 4), 0.38, 0.5)
    c = g.mix(grass, c, herbs)
    h = g.voronoi(45.0, "DISTANCE_TO_EDGE")
    g.color(c)
    g.bump(g.step(h, 0.0, 0.08), 0.4)


def berg(g):
    big = g.noise(2.5, 8, 0.6)
    c = g.ramp(big, [(0.3, (0.40, 0.40, 0.39)), (0.7, (0.58, 0.57, 0.54))])
    cracks = g.step(g.voronoi(6.0, "DISTANCE_TO_EDGE"), 0.0, 0.03)
    c = g.mix(g.math("SUBTRACT", 1.0, cracks), c, (0.20, 0.20, 0.20))
    lichen = g.step(g.noise(12.0, 4), 0.62, 0.66)
    c = g.mix(g.math("MULTIPLY", lichen, 0.8), c, (0.66, 0.68, 0.48))
    g.color(c)
    g.bump(g.math("ADD", big, g.math("MULTIPLY", cracks, 0.3)), 0.8)
    g.rough(0.7)


def lynghei(g):
    c = g.ramp(g.noise(30.0, 5, 0.65, 1.5), [(0.3, (0.30, 0.22, 0.24)), (0.55, (0.44, 0.33, 0.35)), (0.8, (0.40, 0.42, 0.24))])
    patch = g.step(g.noise(3.5, 3), 0.55, 0.65)
    c = g.mix(g.math("MULTIPLY", patch, 0.6), c, (0.48, 0.32, 0.42))
    g.color(c)
    g.bump(g.noise(70.0, 3), 0.45)


def myr(g):
    moss = g.ramp(g.noise(6.0, 6), [(0.3, (0.46, 0.42, 0.22)), (0.6, (0.56, 0.50, 0.26)), (0.85, (0.55, 0.32, 0.22))])
    wet = g.noise(3.0, 5)
    pool = g.step(wet, 0.38, 0.34)   # lave steder = vann
    c = g.mix(pool, moss, (0.14, 0.16, 0.14))
    cotton = g.math("SUBTRACT", 1.0, g.step(g.voronoi(35.0), 0.0, 0.05))
    cotton = g.math("MULTIPLY", cotton, g.step(g.noise(5.0, 2), 0.6, 0.62))
    c = g.mix(cotton, c, (0.95, 0.95, 0.92))
    g.color(c)
    g.bump(g.math("ADD", wet, g.math("MULTIPLY", g.noise(60.0, 3), 0.2)), 0.4)
    g.rough(g.math("ADD", g.math("MULTIPLY", pool, -0.7), 0.9))


def strand(g):
    c = g.ramp(g.noise(8.0, 5), [(0.3, (0.70, 0.64, 0.48)), (0.7, (0.80, 0.74, 0.58))])
    peb = g.voronoi(40.0)
    pebbles = g.math("SUBTRACT", 1.0, g.step(peb, 0.12, 0.18))
    pebbles = g.math("MULTIPLY", pebbles, g.step(g.noise(5.0, 2), 0.5, 0.6))
    c = g.mix(pebbles, c, (0.52, 0.50, 0.47))
    g.color(c)
    g.bump(g.math("ADD", g.math("MULTIPLY", pebbles, 0.5), g.noise(120.0, 2)), 0.3)


def grus(g):
    stones = g.voronoi(30.0, "F1", "Color")
    sep = g.nodes.new("ShaderNodeSeparateColor")
    g.link(stones, sep.inputs["Color"])
    c = g.ramp(sep.outputs[1], [(0.0, (0.42, 0.40, 0.36)), (0.5, (0.55, 0.52, 0.47)), (1.0, (0.62, 0.58, 0.50))])
    grass = g.step(g.noise(5.0, 4), 0.5, 0.62)
    c = g.mix(grass, c, (0.36, 0.46, 0.22))
    g.color(c)
    g.bump(g.math("SUBTRACT", 1.0, g.voronoi(30.0)), 0.6)


def jord(g):
    c = g.ramp(g.noise(10.0, 6), [(0.3, (0.38, 0.29, 0.20)), (0.7, (0.50, 0.38, 0.26))])
    grass = g.step(g.noise(6.0, 4), 0.6, 0.7)
    c = g.mix(grass, c, (0.38, 0.47, 0.22))
    g.color(c)
    g.bump(g.noise(50.0, 4), 0.5)


def sno(g):
    c = g.ramp(g.noise(4.0, 5), [(0.3, (0.86, 0.89, 0.94)), (0.7, (0.96, 0.97, 0.99))])
    g.color(c)
    g.bump(g.noise(8.0, 4), 0.25)
    g.rough(0.6)


def vann(g):
    c = g.ramp(g.noise(10.0, 4, 0.5, 1.0), [(0.35, (0.22, 0.36, 0.44)), (0.65, (0.30, 0.46, 0.54))])
    g.color(c)
    g.bump(g.noise(25.0, 3, 0.5, 2.0), 0.2)
    g.rough(0.35)


TEXTURES = [("eng", eng), ("barskog", barskog), ("lovskog", lovskog), ("berg", berg), ("lynghei", lynghei),
            ("myr", myr), ("strand", strand), ("grus", grus), ("jord", jord), ("sno", sno), ("vann", vann)]


def main():
    os.makedirs(OUT, exist_ok=True)
    sc = bpy.context.scene
    for i, (name, recipe) in enumerate(TEXTURES):
        if ONLY and name not in ONLY:
            continue
        plane = setup()
        m = bpy.data.materials.new("bakke_" + name)
        m.use_nodes = True
        recipe(G(m))
        plane.data.materials.append(m)
        sc.render.filepath = os.path.join(OUT, f"{i:02d}_{name}.png")
        bpy.ops.render.render(write_still=True)
        print("BAKKE:", name, flush=True)


if __name__ == "__main__":
    main()
