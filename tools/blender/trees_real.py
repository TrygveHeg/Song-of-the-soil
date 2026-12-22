"""Mer realistiske trær til tittelbildet: hengebjørk (Betula pendula) om høsten og gran (Picea abies).

Trærne vokser fra et greinskjelett (stamme → greiner → kvister → hengekvister), slik de gjør i naturen, i stedet for
å settes sammen av kjegler og kuler. Stamme og greiner blir rør med ekte never (hvit med svarte lenticeller og mørk,
sprukken fot); bladene er små kort med bladform i alfakanalen og egen farge per blad; grana får nålekvister som kort.
Alt er prosedyrisk og deterministisk (seed per tre). Brukes av build_title.py.

1 enhet = 1 meter. Treet står med foten i (0, 0, 0) og vokser langs +z; plasseringen gjøres av den som kaller.
"""
import math
import os

import bpy
import numpy as np

TMP = os.path.join(os.environ.get("TEMP", "/tmp"), "sots_title")
os.makedirs(TMP, exist_ok=True)


def lin(c):
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


# ---------------------------------------------------------------- geometri: rør, kort og samling


class Geo:
    """Samler punkter, flater, UV og punktfarger for én mesh (ett materiale)."""

    def __init__(self):
        self.v, self.f, self.uv, self.col = [], [], [], []
        self.n = 0

    def add(self, verts, faces, uvs, cols):
        self.v.append(verts)
        self.f.append(faces + self.n)
        self.uv.append(uvs)
        self.col.append(cols)
        self.n += len(verts)

    def mesh(self, name):
        me = bpy.data.meshes.new(name)
        if not self.v:
            return me
        v = np.concatenate(self.v).astype(np.float32)
        f = np.concatenate(self.f).astype(np.int32)
        uv = np.concatenate(self.uv).astype(np.float32)
        col = np.concatenate(self.col).astype(np.float32)
        k = f.shape[1]
        me.vertices.add(len(v))
        me.vertices.foreach_set("co", v.ravel())
        me.loops.add(len(f) * k)
        me.loops.foreach_set("vertex_index", f.ravel())
        me.polygons.add(len(f))
        me.polygons.foreach_set("loop_start", np.arange(0, len(f) * k, k, dtype=np.int32))
        me.update(calc_edges=True)
        uvl = me.uv_layers.new(name="UVMap")
        uvl.data.foreach_set("uv", uv[f.ravel()].ravel())
        ca = me.color_attributes.new("farge", "FLOAT_COLOR", "POINT")
        rgba = np.ones((len(v), 4), dtype=np.float32)
        rgba[:, :col.shape[1]] = col
        ca.data.foreach_set("color", rgba.ravel())
        me.polygons.foreach_set("use_smooth", np.ones(len(f), dtype=bool))
        return me


def frames(p):
    """Parallelltransport: tangent og to normaler langs en polylinje."""
    t = np.gradient(p, axis=0)
    t /= np.linalg.norm(t, axis=1, keepdims=True) + 1e-9
    n = np.zeros_like(p)
    a = np.array([0.0, 0.0, 1.0]) if abs(t[0, 2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    n[0] = np.cross(t[0], a)
    n[0] /= np.linalg.norm(n[0])
    for i in range(1, len(p)):
        v = n[i - 1] - np.dot(n[i - 1], t[i]) * t[i]
        ln = np.linalg.norm(v)
        n[i] = v / ln if ln > 1e-9 else n[i - 1]
    b = np.cross(t, n)
    return t, n, b


def tube(geo, p, r, sides, col_fn, uv_scale=1.0):
    """Rør langs polylinjen p (n×3) med radius r (n). col_fn(rel) gir punktfarge (andel 0–1 langs røret)."""
    t, n, b = frames(p)
    m = len(p)
    ang = np.linspace(0, 2 * np.pi, sides, endpoint=False)
    ring = np.cos(ang)[None, :, None] * n[:, None, :] + np.sin(ang)[None, :, None] * b[:, None, :]
    verts = (p[:, None, :] + ring * r[:, None, None]).reshape(-1, 3)
    i = np.arange(m - 1)[:, None] * sides + np.arange(sides)[None, :]
    j = np.arange(m - 1)[:, None] * sides + (np.arange(sides)[None, :] + 1) % sides
    faces = np.stack([i, j, j + sides, i + sides], -1).reshape(-1, 4)
    ds = np.linalg.norm(np.diff(p, axis=0), axis=1)
    seg = np.r_[0.0, np.cumsum(ds)]
    # v måles i lokale omkretser, så teksturen ikke strekkes der røret smalner
    circ = 2 * np.pi * np.maximum(0.5 * (r[1:] + r[:-1]), 1e-3)
    u = np.tile(np.arange(sides) / sides, m)
    v = np.repeat(np.r_[0.0, np.cumsum(ds / circ)] * uv_scale, sides)
    rel = np.repeat(seg / max(seg[-1], 1e-6), sides)
    geo.add(verts, faces, np.stack([u, v], -1), col_fn(rel))


def card(geo, centre, axis, side, length, width, col, uv_rect=(0, 0, 1, 1)):
    """Et rektangulært kort fra `centre` langs `axis` (lengde) og `side` (bredde)."""
    a = axis / (np.linalg.norm(axis) + 1e-9)
    s = side / (np.linalg.norm(side) + 1e-9) * width * 0.5
    p0 = centre - s
    p1 = centre + s
    p2 = centre + s + a * length
    p3 = centre - s + a * length
    u0, v0, u1, v1 = uv_rect
    geo.add(np.array([p0, p1, p2, p3]), np.array([[0, 1, 2, 3]]),
            np.array([[u0, v0], [u1, v0], [u1, v1], [u0, v1]]), np.tile(col, (4, 1)))


def cards(geo, centres, axes, sides, lengths, widths, cols):
    """Mange kort på én gang (vektorisert)."""
    a = axes / (np.linalg.norm(axes, axis=1, keepdims=True) + 1e-9)
    s = sides / (np.linalg.norm(sides, axis=1, keepdims=True) + 1e-9) * (widths[:, None] * 0.5)
    L = a * lengths[:, None]
    q = np.stack([centres - s, centres + s, centres + s + L, centres - s + L], 1).reshape(-1, 3)
    k = len(centres)
    f = (np.arange(k)[:, None] * 4 + np.arange(4)[None, :])
    uv = np.tile(np.array([[0, 0], [1, 0], [1, 1], [0, 1]], float), (k, 1))
    geo.add(q, f, uv, np.repeat(cols, 4, axis=0))


def smooth_noise(rng, n, scale):
    """Glatt 1D-støy (n punkter), brukes til å bøye greiner."""
    k = max(2, int(n / scale) + 2)
    pts = rng.normal(0, 1, k)
    x = np.linspace(0, k - 1, n)
    return np.interp(x, np.arange(k), pts)


def grow(start, direction, length, seg, rng, gravity, wobble, up_bias=0.0, end_up=0.0):
    """En grein som en polylinje: starter i `direction`, bøyes av tyngde (negativ = henger), slingrer litt."""
    n = max(3, int(length / seg) + 1)
    d = np.array(direction, float)
    d /= np.linalg.norm(d)
    p = [np.array(start, float)]
    wx = smooth_noise(rng, n, 4.0) * wobble
    wy = smooth_noise(rng, n, 4.0) * wobble
    for i in range(1, n):
        rel = i / (n - 1)
        d = d + np.array([wx[i], wy[i], 0.0]) * seg
        d[2] += (-gravity * rel + up_bias + end_up * rel * rel) * seg
        d /= np.linalg.norm(d)
        p.append(p[-1] + d * length / (n - 1))
    return np.array(p)


def ortho(d):
    a = np.array([0.0, 0.0, 1.0]) if abs(d[2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    o = np.cross(d, a)
    return o / np.linalg.norm(o)


def rotate(v, axis, ang):
    axis = axis / np.linalg.norm(axis)
    return (v * math.cos(ang) + np.cross(axis, v) * math.sin(ang) + axis * np.dot(axis, v) * (1 - math.cos(ang)))


# ---------------------------------------------------------------- teksturer (numpy → PNG)


def _save_png(path, rgba):
    h, w = rgba.shape[:2]
    img = bpy.data.images.new(os.path.basename(path), w, h, alpha=True)
    img.pixels.foreach_set(np.ascontiguousarray(rgba[::-1]).astype(np.float32).ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    return img


def birch_leaf_texture(size=128):
    """Bjørkeblad: trekantet-eggformet med spiss og sagtakket kant; nerver litt mørkere. Hvit farge – tones per blad."""
    path = os.path.join(TMP, "bjorkeblad.png")
    if path in [i.filepath_raw for i in bpy.data.images]:
        return [i for i in bpy.data.images if i.filepath_raw == path][0]
    y, x = np.mgrid[0:size, 0:size] / (size - 1.0)
    # bladet går fra stilken (v = 0) til spissen (v = 1); bredest ved v ≈ 0.3
    v = y
    u = (x - 0.5) * 2.0
    half = 0.92 * np.clip(np.sin(np.pi * np.clip(v, 0, 1) ** 0.75), 0, 1) * (1.0 - 0.55 * v)
    teeth = 0.05 * np.abs(np.sin(v * 46.0))
    inside = np.abs(u) < (half - teeth) * np.where(v < 0.06, 0.0, 1.0)
    stem = (np.abs(u) < 0.05) & (v < 0.1)
    a = (inside | stem).astype(float)
    vein = 1.0 - 0.25 * np.exp(-(u / 0.035) ** 2) - 0.12 * np.exp(-((np.abs(u) - (v - 0.15) * 0.9) / 0.03) ** 2) * (v > 0.15)
    tone = 0.88 + 0.12 * np.clip(1 - np.abs(u) / np.maximum(half, 1e-3), 0, 1)
    c = np.clip(vein * tone, 0, 1)
    rgba = np.dstack([c, c, c, a])
    return _save_png(path, rgba)


def birch_cluster_texture(size=256, seed=4):
    """Et knippe bjørkeblad på en hengende kvist (kortet henger fra v = 0): 7–11 blad med litt ulik tone,
    slik at ett kort ser ut som et utsnitt av krona. Hvit grunnfarge – fargen gis per kort."""
    path = os.path.join(TMP, "bjorkeknippe.png")
    found = [i for i in bpy.data.images if i.filepath_raw == path]
    if found:
        return found[0]
    rng = np.random.default_rng(seed)
    acc = np.zeros((size, size, 4))
    yy, xx = np.mgrid[0:size, 0:size] / (size - 1.0)
    # kvisten: fra toppen (v = 0) ned midt i kortet, litt bøyd
    def stem_x(v):
        return 0.5 + 0.06 * np.sin(v * 3.0)
    on = (np.abs(xx - stem_x(yy)) < 0.006) & (yy < 0.92)
    acc[on] = [0.35, 0.25, 0.2, 1.0]
    for k in range(rng.integers(8, 12)):
        v0 = rng.uniform(0.08, 0.9)
        x0 = stem_x(v0)
        side = rng.choice([-1, 1])
        ang = math.radians(rng.uniform(10, 60)) * side         # bladet henger skrått ned fra kvisten
        L = rng.uniform(0.16, 0.24)
        W = L * rng.uniform(0.62, 0.75)
        ca, sa = math.cos(ang), math.sin(ang)
        # bladets eget koordinatsystem: a langs bladet (fra stilken), b på tvers
        dx, dy = xx - x0, yy - v0
        a = (dx * sa + dy * ca) / L
        b = (dx * ca - dy * sa) / (W * 0.5)
        half = np.clip(np.sin(np.pi * np.clip(a, 0, 1) ** 0.75), 0, 1) * (1.0 - 0.55 * np.clip(a, 0, 1))
        teeth = 0.06 * np.abs(np.sin(a * 40.0))
        inside = (a > 0.04) & (a < 1.0) & (np.abs(b) < half - teeth)
        tone = rng.uniform(0.72, 1.0)
        shade = tone * (0.86 + 0.14 * np.clip(1 - np.abs(b), 0, 1)) * (1 - 0.18 * np.exp(-(b / 0.06) ** 2))
        newer = inside & (rng.random() < 2)               # senere blad ligger over tidligere
        acc[newer, 0] = shade[newer]
        acc[newer, 1] = shade[newer]
        acc[newer, 2] = shade[newer]
        acc[newer, 3] = 1.0
    return _save_png(path, acc[::-1].astype(np.float32))     # v = 0 der kvisten henger fra


def spruce_twig_texture(w=128, h=256, seed=3):
    """Grankvist sett fra siden: en stilk med tette nåler skrått fremover; mørkere mot midten."""
    path = os.path.join(TMP, "grankvist.png")
    found = [i for i in bpy.data.images if i.filepath_raw == path]
    if found:
        return found[0]
    rng = np.random.default_rng(seed)
    a = np.zeros((h, w))
    shade = np.zeros((h, w))
    yy, xx = np.mgrid[0:h, 0:w]
    cx = w / 2
    # stilken
    a[np.abs(xx - cx) < 1.5] = 1.0
    # nåler: korte streker fra stilken, skrått mot spissen (oppover i bildet = +v)
    for k in range(900):
        t = rng.uniform(0.02, 0.98)
        y0 = t * h
        side = rng.choice([-1, 1])
        length = rng.uniform(10, 20) * (1.0 - 0.45 * t)
        ang = math.radians(rng.uniform(35, 70))
        x1 = cx + side * math.sin(ang) * length
        y1 = y0 + math.cos(ang) * length
        n = int(length * 1.5) + 2
        for s in np.linspace(0, 1, n):
            px = int(round(cx + (x1 - cx) * s))
            py = int(round(y0 + (y1 - y0) * s))
            if 0 <= px < w and 0 <= py < h:
                a[py, px] = 1.0
                shade[py, px] = max(shade[py, px], s)
    # litt tykkere nåler
    a = np.maximum(a, np.roll(a, 1, 1))
    c = 0.75 + 0.35 * shade
    rgba = np.dstack([c, c, c, a])[::-1]          # v = 0 nederst (stilkens feste)
    return _save_png(path, rgba)


# ---------------------------------------------------------------- materialer


def birch_bark_texture(size=512, seed=21):
    """Never som på ekte bjørk: kremhvit med grå skjær, tette korte, liggende lenticeller (mørke streker), og større
    svarte, uregelmessige flekker – breie på tvers og smale på langs, gjerne flere i et bånd. Sømløs begge veier
    (u går rundt stammen, v langs den; én rute = én omkrets)."""
    path = os.path.join(TMP, "never.png")
    found = [i for i in bpy.data.images if i.filepath_raw == path]
    if found:
        return found[0]
    rng = np.random.default_rng(seed)
    n = size
    yy, xx = np.mgrid[0:n, 0:n].astype(float)

    def wrap_d(a, b):
        d = np.abs(a - b)
        return np.minimum(d, n - d)

    # grunnfarge: varm hvit med svake grå og rosa skjær i bånd på tvers
    base = np.ones((n, n, 3)) * np.array([0.90, 0.89, 0.85])
    k = np.fft.fftfreq(n)
    def smooth(sigma):
        g = rng.normal(0, 1, (n, n))
        f = np.exp(-(k[:, None] ** 2 + k[None, :] ** 2) * (n / sigma) ** 2)
        r = np.real(np.fft.ifft2(np.fft.fft2(g) * f))
        return r / (r.std() + 1e-9)
    tone = smooth(40)
    base *= (1.0 - 0.06 * np.clip(tone, -2, 2))[..., None]
    base[..., 0] *= 1.0 + 0.02 * smooth(25)
    dark = np.zeros((n, n))
    # lenticeller: mange korte, tynne, liggende streker, noen lyse og noen nesten svarte
    for _ in range(1100):
        cx, cy = rng.uniform(0, n, 2)
        L = rng.uniform(4, 22)
        Hh = rng.uniform(0.6, 1.6)
        m = np.exp(-(wrap_d(xx, cx) / L) ** 4 - (wrap_d(yy, cy) / Hh) ** 2)
        dark = np.maximum(dark, m * rng.uniform(0.35, 0.95))
    # svarte, fillete flekker og bånd på tvers: kanten er revet opp av fin støy, og innsiden har sprekker
    rag = smooth(3.0)
    rag2 = smooth(12.0)
    for _ in range(24):
        cx, cy = rng.uniform(0, n, 2)
        W = rng.uniform(30, 170)
        Hh = rng.uniform(3.5, 13)
        dx, dy = wrap_d(xx, cx), wrap_d(yy, cy)
        shape = (dx / W) ** 2 + (dy / Hh) ** 2 + 0.55 * rag + 0.35 * rag2
        dark = np.maximum(dark, np.clip((0.9 - shape) * 4.0, 0, 1))
        # ofte en tynnere stripe eller to like over eller under (bjørka sprekker i bånd)
        for _k in range(rng.integers(0, 3)):
            oy = cy + rng.choice([-1, 1]) * rng.uniform(Hh * 1.8, Hh * 4)
            dy2 = wrap_d(yy, oy)
            s2 = (dx / (W * rng.uniform(0.4, 0.9))) ** 2 + (dy2 / (Hh * 0.45)) ** 2 + 0.6 * rag
            dark = np.maximum(dark, np.clip((0.9 - s2) * 4.0, 0, 1) * 0.9)
    dark = np.clip(dark, 0, 1)
    # sprekkene i de mørke feltene er grå, ikke helt svarte
    cracks = np.clip(0.5 + 0.5 * smooth(2.0), 0, 1)
    black = (np.array([0.06, 0.055, 0.05]) + np.array([0.20, 0.19, 0.18]) * (cracks ** 3)[..., None])
    rgb = base * (1 - dark[..., None]) + black * dark[..., None]
    rgba = np.dstack([np.clip(rgb, 0, 1), np.ones((n, n))])
    # høyde til relieff: de mørke flekkene ligger litt lavere og er grovere
    return _save_png(path, rgba.astype(np.float32))


def bark_material(name, fog_fn=None, band_scale=1.0):
    """Never fra teksturen (birch_bark_texture); punktfargen sier hvor mørkt det skal være
    (r = mørk sprukken fot, g = kvist (rødbrun)). band_scale > 1 gjør de mørke båndene høyere, så de overlever
    malefilteret når stammen bare er noen titalls piksler bred."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bs = nt.nodes["Principled BSDF"]
    bs.inputs["Roughness"].default_value = 0.7
    uv = nt.nodes.new("ShaderNodeUVMap")
    im = nt.nodes.new("ShaderNodeTexImage")
    im.image = birch_bark_texture()
    im.interpolation = "Cubic"
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1.0, 1.0 / band_scale, 1.0)
    nt.links.new(uv.outputs["UV"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], im.inputs["Vector"])
    vc = nt.nodes.new("ShaderNodeVertexColor")
    vc.layer_name = "farge"
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(vc.outputs["Color"], sep.inputs["Color"])
    dark = nt.nodes.new("ShaderNodeMix")
    dark.data_type = "RGBA"
    dark.inputs["B"].default_value = (*lin((0.16, 0.14, 0.13)), 1)
    nt.links.new(sep.outputs["Red"], dark.inputs["Factor"])
    nt.links.new(im.outputs["Color"], dark.inputs["A"])
    twig = nt.nodes.new("ShaderNodeMix")
    twig.data_type = "RGBA"
    twig.inputs["B"].default_value = (*lin((0.26, 0.15, 0.11)), 1)
    nt.links.new(sep.outputs["Green"], twig.inputs["Factor"])
    nt.links.new(dark.outputs["Result"], twig.inputs["A"])
    nt.links.new(twig.outputs["Result"], bs.inputs["Base Color"])
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.35
    nt.links.new(im.outputs["Color"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bs.inputs["Normal"])
    if fog_fn:
        fog_fn(m, bs.outputs[0])
    return m

def plain_bark_material(name, colour, fog_fn=None):
    """Grå-brun bark (gran): enkel farge med litt støy."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bs = nt.nodes["Principled BSDF"]
    bs.inputs["Base Color"].default_value = (*lin(colour), 1)
    bs.inputs["Roughness"].default_value = 0.9
    if fog_fn:
        fog_fn(m, bs.outputs[0])
    return m


def leaf_material(name, tex, translucent=0.45, fog_fn=None, rough=0.55):
    """Blad og nåler: farge per blad fra punktfargen × teksturens tone; alfa fra teksturen; lys gjennom bladet."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    out = nt.nodes["Material Output"]
    bs = nt.nodes["Principled BSDF"]
    bs.inputs["Roughness"].default_value = rough
    bs.inputs["Specular IOR Level"].default_value = 0.3
    im = nt.nodes.new("ShaderNodeTexImage")
    im.image = tex
    im.interpolation = "Linear"
    vc = nt.nodes.new("ShaderNodeVertexColor")
    vc.layer_name = "farge"
    mul = nt.nodes.new("ShaderNodeMix")
    mul.data_type = "RGBA"
    mul.blend_type = "MULTIPLY"
    mul.inputs["Factor"].default_value = 1.0
    nt.links.new(vc.outputs["Color"], mul.inputs["A"])
    nt.links.new(im.outputs["Color"], mul.inputs["B"])
    nt.links.new(mul.outputs["Result"], bs.inputs["Base Color"])
    tr = nt.nodes.new("ShaderNodeBsdfTranslucent")
    nt.links.new(mul.outputs["Result"], tr.inputs["Color"])
    mix = nt.nodes.new("ShaderNodeMixShader")
    mix.inputs[0].default_value = translucent   # andel lys gjennom bladet
    nt.links.new(bs.outputs[0], mix.inputs[1])
    nt.links.new(tr.outputs[0], mix.inputs[2])
    surf = mix.outputs[0]
    if fog_fn:
        fog_fn(m, surf)
        surf = out.inputs["Surface"].links[0].from_socket
    tsp = nt.nodes.new("ShaderNodeBsdfTransparent")
    am = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(im.outputs["Alpha"], am.inputs[0])
    nt.links.new(tsp.outputs[0], am.inputs[1])
    nt.links.new(surf, am.inputs[2])
    nt.links.new(am.outputs[0], out.inputs["Surface"])
    m.blend_method = "HASHED" if hasattr(m, "blend_method") else None
    return m


# ---------------------------------------------------------------- hengebjørk


AUTUMN = [lin(c) for c in [(1.0, 0.78, 0.18), (0.98, 0.70, 0.10), (0.92, 0.80, 0.25), (0.72, 0.74, 0.22),
                           (0.95, 0.58, 0.10), (1.0, 0.86, 0.36)]]


def birch(seed, height=16.0, detail=1.0, leaves=1.0, split=False):
    """Hengebjørk. detail < 1 gir færre greiner og kvister (til trær langt unna). Returnerer (bark, blad) som Geo.
    split: returnerer (stamme, greiner, blad), så stammen kan stå stille mens greinene svaier.
    Bøyeligheten (0 = fast, 1 = ytterst på en lang hengekvist) ligger i blått på barken og i alfa på bladene."""
    rng = np.random.default_rng(seed)
    bark, leaf = Geo(), Geo()
    stem = Geo() if split else bark
    H = height
    # stammen: slank, litt bøyd, ofte svakt skrå
    lean = rng.normal(0, 0.06, 2)
    n = int(H / 0.25) + 1
    z = np.linspace(0, H, n)
    bend = np.stack([smooth_noise(rng, n, 10) * 0.25 + lean[0] * z, smooth_noise(rng, n, 10) * 0.25 + lean[1] * z, z], 1)
    trunk_r = H * 0.014 * (1.0 - 0.85 * (z / H) ** 0.9) + 0.015
    trunk_r[:3] *= np.array([1.25, 1.12, 1.05])

    def trunk_col(rel):
        foot = np.clip((0.09 - rel) / 0.07, 0, 1)                      # mørk, sprukken fot
        top = np.clip((rel - 0.85) / 0.15, 0, 1) * 0.6                   # rødbrun topp
        return np.stack([foot, top, np.zeros_like(rel)], 1)

    tube(stem, bend, trunk_r, 12 if detail >= 1 else 7, trunk_col)

    def trunk_at(h):
        i = min(int(h / H * (n - 1)), n - 1)
        return bend[i], trunk_r[i]

    n_main = int((40 + rng.integers(0, 14)) * (0.6 + 0.4 * detail))
    golden = math.radians(137.5)
    leaf_pos, leaf_dir, leaf_side, leaf_size, leaf_col = [], [], [], [], []
    for k in range(n_main):
        rel = 0.32 + 0.66 * (k + rng.uniform(-0.3, 0.3)) / n_main
        rel = min(max(rel, 0.3), 0.98)
        base, rb = trunk_at(rel * H)
        az = k * golden + rng.normal(0, 0.3)
        out = np.array([math.cos(az), math.sin(az), 0.0])
        up = math.radians(rng.uniform(30, 55) + 25 * rel)
        d = out * math.cos(up) + np.array([0, 0, 1.0]) * math.sin(up)
        L = H * (0.20 + 0.30 * (1 - rel) ** 0.8) * rng.uniform(0.75, 1.15)
        pts = grow(base, d, L, 0.25, rng, gravity=1.1 + 0.6 * rel, wobble=0.25, up_bias=0.15)
        r0 = rb * rng.uniform(0.24, 0.36)

        def limb_flex(q, w=0.28 * min(L / 8.0, 1.0)):
            return w * np.asarray(q) ** 1.6

        rr = r0 * (1 - 0.85 * np.linspace(0, 1, len(pts))) + 0.004
        tube(bark, pts, rr, 6 if detail >= 1 else 4,
             lambda rel_: np.stack([np.zeros_like(rel_), np.clip(rel_ * 2.2 + 0.15, 0, 1), limb_flex(rel_)], 1))
        # hengekvister: fra greina, først litt ut og så rett ned (bjørkas «gardiner»)
        seg = np.linalg.norm(np.diff(pts, axis=0), axis=1)
        cum = np.r_[0, np.cumsum(seg)]
        spacing = 0.26 / max(detail, 0.35)
        s = 0.25 * L
        while s < cum[-1]:
            i = int(np.searchsorted(cum, s))
            i = min(max(i, 1), len(pts) - 1)
            p0 = pts[i]
            dirb = pts[i] - pts[i - 1]
            dirb /= np.linalg.norm(dirb)
            side = ortho(dirb)
            sd = rotate(side, dirb, rng.uniform(0, 2 * math.pi))
            sd = 0.6 * sd + 0.4 * dirb
            sd[2] = -abs(sd[2]) * 0.3
            hang = rng.uniform(1.2, 3.2) * (0.6 + 0.4 * (1 - rel)) * (H / 16)
            tw = grow(p0, sd, hang, 0.12, rng, gravity=6.0, wobble=0.6)
            flex0 = float(limb_flex(cum[i] / cum[-1]))

            def twig_flex(q, a=flex0, w=0.72 * min(hang / 4.0, 1.0)):
                return np.clip(a + w * np.asarray(q) ** 1.4, 0, 1)

            tube(bark, tw, np.linspace(0.008, 0.003, len(tw)) * (H / 16), 3,
                 lambda rel_: np.stack([np.zeros_like(rel_), np.ones_like(rel_), twig_flex(rel_)], 1))
            # bladknipper langs hengekvisten, tettest ytterst; høsten har tynnet krona litt
            tl = np.r_[0, np.cumsum(np.linalg.norm(np.diff(tw, axis=0), axis=1))]
            nl = int(tl[-1] / 0.06 * leaves * rng.uniform(0.6, 1.0))
            if nl > 0:
                ts = np.sort(rng.uniform(0.1, 1.0, nl) ** 0.7) * tl[-1]
                idx = np.clip(np.searchsorted(tl, ts), 1, len(tw) - 1)
                f = (ts - tl[idx - 1]) / np.maximum(tl[idx] - tl[idx - 1], 1e-6)
                pos = tw[idx - 1] + (tw[idx] - tw[idx - 1]) * f[:, None]
                # knippet henger fra kvisten: mest nedover, litt ut, vridd tilfeldig rundt seg selv
                dirs = np.stack([rng.normal(0, 0.45, nl), rng.normal(0, 0.45, nl), -np.abs(rng.normal(1.0, 0.25, nl))], 1)
                sides = np.cross(dirs, rng.normal(0, 1, (nl, 3)))
                leaf_pos.append(pos)
                leaf_dir.append(dirs)
                leaf_side.append(sides)
                leaf_size.append(rng.uniform(0.22, 0.34, nl) * (H / 16) ** 0.5)
                ci = rng.integers(0, len(AUTUMN), nl)
                cv = np.array(AUTUMN)[ci] * rng.uniform(0.85, 1.1, (nl, 1))
                leaf_col.append(np.column_stack([cv, twig_flex(ts / tl[-1])]))
            s += spacing * rng.uniform(0.6, 1.4)
    if leaf_pos:
        P = np.concatenate(leaf_pos)
        sz = np.concatenate(leaf_size)
        cards(leaf, P, np.concatenate(leaf_dir), np.concatenate(leaf_side), sz * 1.2, sz, np.concatenate(leaf_col))
    return (stem, bark, leaf) if split else (bark, leaf)


# ---------------------------------------------------------------- gran


def spruce(seed, height=18.0, detail=1.0):
    """Gran: rett stamme, kranser av greiner som går ut og litt ned med spissen opp, og nålekvister som henger
    ned fra greinene (kamgran). Returnerer (bark, nåler)."""
    rng = np.random.default_rng(seed)
    bark, needles = Geo(), Geo()
    H = height
    n = int(H / 0.3) + 1
    z = np.linspace(0, H, n)
    stem = np.stack([smooth_noise(rng, n, 12) * 0.05, smooth_noise(rng, n, 12) * 0.05, z], 1)
    r = H * 0.012 * (1 - 0.95 * z / H) + 0.01
    tube(bark, stem, r, 8 if detail >= 1 else 5,
         lambda rel_: np.stack([np.full_like(rel_, 0.85), np.zeros_like(rel_), np.zeros_like(rel_)], 1))
    green = [lin(c) for c in [(0.13, 0.22, 0.11), (0.11, 0.19, 0.10), (0.16, 0.25, 0.13), (0.12, 0.20, 0.13)]]
    cpos, cdir, cside, clen, cwid, ccol = [], [], [], [], [], []
    h = H * rng.uniform(0.06, 0.12)
    step = 0.42 * (H / 18) ** 0.5
    while h < H - 0.3:
        rel = h / H
        L = (1.0 - rel) ** 0.95 * H * 0.27 * rng.uniform(0.85, 1.12) + 0.25
        k = rng.integers(4, 7)
        az0 = rng.uniform(0, 2 * math.pi)
        for j in range(k):
            az = az0 + j * 2 * math.pi / k + rng.normal(0, 0.25)
            out = np.array([math.cos(az), math.sin(az), 0.0])
            down = math.radians(-rng.uniform(10, 30) * (1 - rel) + 15 * rel)
            d = out * math.cos(down) + np.array([0, 0, 1.0]) * math.sin(down)
            i = min(int(rel * (n - 1)), n - 1)
            pts = grow(stem[i], d, L, 0.2, rng, gravity=0.5 * (1 - rel), wobble=0.12, end_up=1.4)
            if detail >= 0.6:
                tube(bark, pts, np.linspace(r[i] * 0.35, 0.006, len(pts)), 4,
                     lambda rel_: np.stack([np.full_like(rel_, 0.85), np.zeros_like(rel_), np.zeros_like(rel_)], 1))
            # nålekvister langs greina: kort på begge sider og hengende ned; tettere ytterst
            seg = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]
            nt = int(seg[-1] / (0.055 / detail)) + 2
            ts = np.sort(rng.uniform(0.0, 1.0, nt)) * seg[-1]
            idx = np.clip(np.searchsorted(seg, ts), 1, len(pts) - 1)
            f = (ts - seg[idx - 1]) / np.maximum(seg[idx] - seg[idx - 1], 1e-6)
            pos = pts[idx - 1] + (pts[idx] - pts[idx - 1]) * f[:, None]
            tdir = pts[idx] - pts[idx - 1]
            tdir /= np.linalg.norm(tdir, axis=1, keepdims=True)
            side = np.cross(tdir, np.array([0, 0, 1.0]))
            side /= np.linalg.norm(side, axis=1, keepdims=True) + 1e-9
            sgn = rng.choice([-1.0, 1.0], nt)[:, None]
            hangk = rng.uniform(0.2, 0.9, nt)[:, None] * (1 - 0.6 * rel)
            axis = tdir * 0.55 + side * sgn * 0.6 - np.array([0, 0, 1.0]) * hangk
            plane = np.cross(axis, side) + rng.normal(0, 0.3, (nt, 3))
            outer = ts / seg[-1]
            lens = (0.4 + 0.4 * rng.uniform(0, 1, nt)) * (0.55 + 0.45 * np.sin(np.pi * np.clip(outer, 0.05, 0.95)))
            cpos.append(pos)
            cdir.append(axis)
            cside.append(plane)
            clen.append(lens * (H / 18) ** 0.4)
            cwid.append(lens * 0.8 * (H / 18) ** 0.4)
            gi = rng.integers(0, len(green), nt)
            ccol.append(np.array(green)[gi] * rng.uniform(0.85, 1.2, (nt, 1)))
            # selve greinspissen
            cpos.append(pts[-1:] - d * 0.05)
            cdir.append(d[None, :] + np.array([[0, 0, 0.3]]))
            cside.append(np.array([[0, 0, 1.0]]))
            clen.append(np.array([0.4]))
            cwid.append(np.array([0.22]))
            ccol.append(np.array([green[0]]))
        h += step * rng.uniform(0.85, 1.2)
    # toppskuddet
    tip = stem[-1]
    for j in range(3):
        cpos.append(tip[None, :] - np.array([[0, 0, 0.5]]))
        cdir.append(np.array([[0, 0, 1.0]]))
        cside.append(np.array([[math.cos(j), math.sin(j), 0]]))
        clen.append(np.array([0.9]))
        cwid.append(np.array([0.35]))
        ccol.append(np.array([green[2]]))
    cards(needles, np.concatenate(cpos), np.concatenate(cdir), np.concatenate(cside), np.concatenate(clen),
          np.concatenate(cwid), np.concatenate(ccol))
    return bark, needles


def make_object(name, geo, mat, collection):
    me = geo.mesh(name)
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    collection.objects.link(ob)
    return ob


# ---------------------------------------------------------------- mange trær: instanser med Geometry Nodes


def scatter_instances(name, points, variant, rot_z, scale, variants_coll, collection):
    """Ett punktobjekt med Geometry Nodes som setter en variant fra `variants_coll` på hvert punkt."""
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(points))
    me.vertices.foreach_set("co", np.asarray(points, np.float32).ravel())
    me.update()
    for nm, vals, typ in (("variant", variant, "INT"), ("rot", rot_z, "FLOAT"), ("skala", scale, "FLOAT")):
        a = me.attributes.new(nm, typ, "POINT")
        a.data.foreach_set("value", np.asarray(vals).astype(np.int32 if typ == "INT" else np.float32))
    ob = bpy.data.objects.new(name, me)
    collection.objects.link(ob)
    ng = bpy.data.node_groups.new(name + "_gn", "GeometryNodeTree")
    ng.interface.new_socket("Geometry", in_out="INPUT", socket_type="NodeSocketGeometry")
    ng.interface.new_socket("Geometry", in_out="OUTPUT", socket_type="NodeSocketGeometry")
    nodes, links = ng.nodes, ng.links
    gi = nodes.new("NodeGroupInput")
    go = nodes.new("NodeGroupOutput")
    inst = nodes.new("GeometryNodeInstanceOnPoints")
    ci = nodes.new("GeometryNodeCollectionInfo")
    ci.inputs["Collection"].default_value = variants_coll
    ci.inputs["Separate Children"].default_value = True
    ci.inputs["Reset Children"].default_value = True
    ci.transform_space = "ORIGINAL"
    inst.inputs["Pick Instance"].default_value = True
    va = nodes.new("GeometryNodeInputNamedAttribute")
    va.data_type = "INT"
    va.inputs["Name"].default_value = "variant"
    ra = nodes.new("GeometryNodeInputNamedAttribute")
    ra.data_type = "FLOAT"
    ra.inputs["Name"].default_value = "rot"
    sa = nodes.new("GeometryNodeInputNamedAttribute")
    sa.data_type = "FLOAT"
    sa.inputs["Name"].default_value = "skala"
    comb = nodes.new("ShaderNodeCombineXYZ")
    links.new(ra.outputs["Attribute"], comb.inputs["Z"])
    links.new(gi.outputs["Geometry"], inst.inputs["Points"])
    links.new(ci.outputs["Instances"], inst.inputs["Instance"])
    links.new(va.outputs["Attribute"], inst.inputs["Instance Index"])
    links.new(comb.outputs["Vector"], inst.inputs["Rotation"])
    links.new(sa.outputs["Attribute"], inst.inputs["Scale"])
    links.new(inst.outputs["Instances"], go.inputs["Geometry"])
    mod = ob.modifiers.new("trær", "NODES")
    mod.node_group = ng
    return ob
