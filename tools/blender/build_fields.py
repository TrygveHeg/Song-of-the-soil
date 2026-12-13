"""Åker og eng sett ovenfra (grafikk 4): sømløse teksturer til game/assets/fields/.

Kjør:
  "E:/Program Files/Blender Foundation/Blender 5.2/blender.exe" --background --python tools/blender/build_fields.py -- [utmappe]

Samme oppsett som bakken (tools/blender/build_ground.py, som lånes herfra): 256 px = 4×4 ruter, periodisk støy, lys
fra nordvest. Fårene går øst–vest; antallet (FURROWS over bildet) er et heltall, så de møtes i skjøten.
"""
import math
import os
import sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_ground as bg  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.join(ROOT, "game", "assets", "fields")
FURROWS = 12   # tre fårer per rute


def furrow(g, n=FURROWS):
    """0 i bunnen av fåra, 1 på toppen av rygga (objektkoordinat y i [-1, 1] dekker bildet)"""
    tc = g.nodes.new("ShaderNodeTexCoord")
    sep = g.nodes.new("ShaderNodeSeparateXYZ")
    g.link(tc.outputs["Object"], sep.inputs["Vector"])
    # Litt bølgete fårer: y forskyves med periodisk støy
    wob = g.math("MULTIPLY", g.math("SUBTRACT", g.noise(2.0, 2), 0.5), 0.03)
    y = g.math("ADD", sep.outputs["Y"], wob)
    s = g.math("SINE", g.math("MULTIPLY", y, math.pi * n))
    return g.math("MULTIPLY", g.math("ADD", s, 1.0), 0.5)


def soil(g, f):
    c = g.ramp(g.noise(12.0, 6), [(0.3, (0.33, 0.24, 0.16)), (0.7, (0.45, 0.33, 0.22))])
    c = g.mix(g.math("MULTIPLY", g.math("SUBTRACT", 1.0, f), 0.55), c, (0.22, 0.16, 0.11))
    clods = g.noise(70.0, 3, 0.6)
    return c, g.math("ADD", g.math("MULTIPLY", f, 0.8), g.math("MULTIPLY", clods, 0.3))


def brakk(g):
    f = furrow(g)
    c, h = soil(g, f)
    g.color(c)
    g.bump(h, 0.7)


def sadd(g):
    f = furrow(g)
    c, h = soil(g, f)
    sprouts = g.step(g.noise(90.0, 2, 0.5), 0.6, 0.66)   # små grønne prikker langs ryggene
    sprouts = g.math("MULTIPLY", sprouts, g.step(f, 0.45, 0.7))
    c = g.mix(g.math("MULTIPLY", sprouts, 0.9), c, (0.42, 0.58, 0.22))
    g.color(c)
    g.bump(h, 0.7)


def gronn(g):
    f = furrow(g)
    c, h = soil(g, f)
    blades = g.noise(90.0, 3, 0.7, 2.0)
    green = g.ramp(blades, [(0.3, (0.27, 0.38, 0.15)), (0.7, (0.42, 0.52, 0.24))])
    rows = g.math("MULTIPLY", g.step(f, 0.05, 0.45), 0.92)
    c = g.mix(rows, c, green)
    g.color(c)
    g.bump(g.math("ADD", g.math("MULTIPLY", rows, 0.6), g.math("MULTIPLY", blades, 0.4)), 0.6)


def moden(g):
    f = furrow(g)
    ears = g.noise(110.0, 3, 0.7, 2.0)
    c = g.ramp(ears, [(0.3, (0.66, 0.52, 0.22)), (0.7, (0.86, 0.72, 0.36))])
    c = g.mix(g.math("MULTIPLY", g.math("SUBTRACT", 1.0, g.step(f, 0.0, 0.35)), 0.45), c, (0.48, 0.36, 0.16))
    patches = g.step(g.noise(3.0, 3), 0.45, 0.7)
    c = g.mix(g.math("MULTIPLY", patches, 0.25), c, (0.92, 0.80, 0.45))
    g.color(c)
    g.bump(g.math("ADD", ears, g.math("MULTIPLY", f, 0.4)), 0.6)


def eng_moden(g):
    base = g.ramp(g.noise(3.0, 6), [(0.3, (0.44, 0.52, 0.22)), (0.7, (0.58, 0.62, 0.30))])
    blades = g.noise(80.0, 3, 0.7, 3.0)
    c = g.mix(g.math("MULTIPLY", g.step(blades, 0.4, 0.75), 0.5), base, (0.70, 0.70, 0.40))
    flowers = g.math("SUBTRACT", 1.0, g.step(g.voronoi(30.0), 0.04, 0.12))
    flowers = g.math("MULTIPLY", flowers, g.step(g.noise(5.0, 2), 0.4, 0.45))
    c = g.mix(g.math("MULTIPLY", flowers, 0.85), c, (0.80, 0.55, 0.75))
    yellow = g.math("SUBTRACT", 1.0, g.step(g.voronoi(26.0), 0.04, 0.11))
    yellow = g.math("MULTIPLY", yellow, g.step(g.noise(4.0, 2), 0.5, 0.55))
    c = g.mix(g.math("MULTIPLY", yellow, 0.9), c, (0.95, 0.85, 0.35))
    g.color(c)
    g.bump(blades, 0.5)


def eng_slatt(g):
    stubble = g.ramp(g.noise(120.0, 3, 0.6), [(0.3, (0.52, 0.56, 0.30)), (0.7, (0.66, 0.66, 0.40))])
    # Slått gras ligger i rader (hver tredje fåre er en «skåre»)
    swath = g.step(furrow(g, 4), 0.72, 0.92)
    hay = g.ramp(g.noise(60.0, 3, 0.7, 2.0), [(0.3, (0.48, 0.52, 0.26)), (0.7, (0.62, 0.64, 0.34))])
    c = g.mix(swath, stubble, hay)
    g.color(c)
    g.bump(g.math("ADD", swath, g.math("MULTIPLY", g.noise(120.0, 3), 0.3)), 0.5)


FIELDS = [("brakk", brakk), ("sadd", sadd), ("gronn", gronn), ("moden", moden), ("eng_moden", eng_moden),
          ("eng_slatt", eng_slatt)]


def main():
    os.makedirs(OUT, exist_ok=True)
    sc = bpy.context.scene
    for name, recipe in FIELDS:
        plane = bg.setup()
        m = bpy.data.materials.new("aker_" + name)
        m.use_nodes = True
        recipe(bg.G(m))
        plane.data.materials.append(m)
        sc.render.filepath = os.path.join(OUT, name + ".png")
        bpy.ops.render.render(write_still=True)
        print("ÅKER:", name, flush=True)


main()
