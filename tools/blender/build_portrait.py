"""M58: portrettets modeller – hodet med formnøkler, hår, bryn, vipper, klær og skjegg – som .glb til game/portrait/models.

    blender --background --factory-startup --python-exit-code 1 --python tools/blender/build_portrait.py -- [navn ...]

Hodet er MakeHumans grunnmodell (CC0) skåret av under skuldrene. Delene i art/portrait/assets bindes til den med
tools/portrait/mhclo.py og får de samme nøklene. Skjegget er den samme huden lagt i mange lag utenpå hverandre (skyves ut
i beard.gdshader), og skautet et skall over hodet; begge følger feltene i tools/portrait/wear.py. Farger og teksturer settes i Godot (portrait_rig.gd).
"""
from __future__ import annotations

import json
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, ROOT)

import bmesh                                                   # noqa: E402
import bpy                                                     # noqa: E402
from mathutils import Vector, bvhtree                          # noqa: E402

import numpy as np                                              # noqa: E402

from tools.portrait import braid as B, makehuman as M, mhclo, wear as W    # noqa: E402

OUT = os.path.join(ROOT, "game", "portrait", "models")
AO_RAYS, AO_REACH = 64, 0.035
EYE_RADIUS = 0.0157     # MakeHumans eget øyeeple er 0,016; litt mindre, så det ikke stikker gjennom lokkene
SKAUT_AT, SKAUT_SLOPE = 0.778, 0.6
KEY_EPS = 2e-4          # meter: nøkler som flytter en del mindre enn dette, tas ikke med
HAIR = ["short01", "short02", "short04", "long01", "ponytail01"]
BRAIDS = ["braids", "braid_crown", "braid_bun"]      # egne frisyrer, i tools/portrait/braid.py


def base_uvs():
    """Hudens UV per hjørne i grunnmodellens kroppsflater, i samme rekkefølge som makehuman.read_obj."""
    vt, out, group = [], [], ""
    with open(os.path.join(M.SOURCE, "base.obj"), encoding="utf-8", errors="replace") as fh:
        for line in fh:
            if line.startswith("vt "):
                vt.append(tuple(float(q) for q in line.split()[1:3]))
            elif line.startswith("g "):
                group = line.split()[1]
            elif line.startswith("f ") and group == "body":
                out.append([vt[int(p.split("/")[1]) - 1] for p in line.split()[1:]])
    return out


def new_object(name, verts, faces, keys, uvs, uv2=None, colours=None, materials=("cloth",), face_mat=None):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], faces)
    for m in materials:
        me.materials.append(bpy.data.materials.new(m))
    layer = me.uv_layers.new(name="uv")
    flat = [t for f in uvs for t in f]
    for k, t in enumerate(flat):
        layer.data[k].uv = t
    if uv2:
        second = me.uv_layers.new(name="uv2")
        for loop in me.loops:
            second.data[loop.index].uv = uv2[loop.vertex_index]
    if colours:
        col = me.color_attributes.new("masks", "FLOAT_COLOR", "POINT")
        for k, c in enumerate(colours):
            col.data[k].color = c
        me.color_attributes.active_color = col
    for k, p in enumerate(me.polygons):
        p.use_smooth = True
        if face_mat:
            p.material_index = face_mat[k]
    obj = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(obj)
    obj.shape_key_add(name="Basis")
    for key, pos in keys.items():
        if max(math.dist(a, b) for a, b in zip(pos, verts)) < KEY_EPS:
            continue
        sk = obj.shape_key_add(name=key)
        sk.data.foreach_set("co", [c for p in pos for c in p])
    return obj


def export(obj, path, normals):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_morph=True,
                              export_morph_normal=normals, export_apply=False, export_vertex_color="ACTIVE")
    print(f"EXPORTED {obj.name} punkter={len(obj.data.vertices)} nøkler={len(obj.data.shape_keys.key_blocks) - 1} "
          f"{os.path.getsize(path) // 1024} kB")


# -- hodet --------------------------------------------------------------------------------

def ambient(verts, faces):
    bm = bmesh.new()
    vs = [bm.verts.new(v) for v in verts]
    for f in faces:
        bm.faces.new([vs[i] for i in f])
    bm.normal_update()
    tree = bvhtree.BVHTree.FromBMesh(bm)
    rays = []
    for k in range(AO_RAYS):
        r, a = math.sqrt((k + 0.5) / AO_RAYS), k * math.pi * (3 - math.sqrt(5))
        rays.append(Vector((r * math.cos(a), r * math.sin(a), math.sqrt(max(0.0, 1 - r * r)))))
    out = []
    for v in vs:
        n = v.normal if v.normal.length > 0 else Vector((0, 0, 1))
        frame = n.to_track_quat("Z", "Y").to_matrix()
        shade = 0.0
        for d in rays:
            hit = tree.ray_cast(v.co + n * 2e-4, frame @ d, AO_REACH)
            if hit[0] is not None:
                shade += 1 - hit[3] / AO_REACH
        out.append(1 - shade / len(rays))
    bm.free()
    return out


def build_head(b):
    """COLOR = (bakt skygge, rødme, overkroppen, skjeggstubb), UV = hudteksturen, UV2 = (lepper, fregner).
    Øyeeplene har UV = forsiden (høyre, opp) delt på radien."""
    base = M.read_obj()
    index = {old: n for n, old in enumerate(b.used)}
    uvs = [uv for f, uv in zip(base.faces, base_uvs()) if all(i in index for i in f)]
    verts, faces = [Vector(v) for v in b.verts], [tuple(f) for f in b.faces]
    uvs = uvs[:len(faces)]
    assert len(uvs) == len(faces)
    first, side_of, face_mat = len(verts), [], [0] * len(faces)
    with open(os.path.join(ROOT, "game", "portrait", "studio.json"), encoding="utf-8") as fh:
        camera = Vector(json.load(fh)["camera"]["at"])
    for side, eye in enumerate(b.eyes):
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=32, v_segments=24, radius=EYE_RADIUS)
        c = Vector(eye)
        ahead = (camera - c).normalized()
        right = Vector((0, 0, 1)).cross(ahead).normalized()
        up = ahead.cross(right).normalized()
        start = len(verts)
        front = []
        for v in bm.verts:
            p = v.co / EYE_RADIUS
            x, z = p.dot(right), p.dot(up)
            r = math.hypot(x, z)
            s = 1.0 if p.dot(ahead) > 0 or r == 0 else (2 - r) / r
            front.append((x * s, z * s))
            verts.append(v.co + c)
            side_of.append(side)
        for f in bm.faces:
            faces.append(tuple(start + v.index for v in f.verts))
            uvs.append([front[v.index] for v in f.verts])
            face_mat.append(1)
        bm.free()
    keys = {}
    for key, pos in b.keys.items():
        moved = [tuple(p) for p in pos]
        for k, side in enumerate(side_of):
            c, scale = b.eye_keys[key][side]
            moved.append(tuple(Vector(c) + (verts[first + k] - Vector(b.eyes[side])) * scale))
        keys[key] = moved
    ao = ambient(verts, faces)
    m = b.masks
    colours, uv2 = [], []
    for i in range(len(verts)):
        if i < first:
            z = verts[i].z
            torso = W._smooth((0.70 - z) / 0.03)
            stub = W.stubble(tuple(verts[i]), b.marks) if z > 0.69 else 0.0
            colours.append((ao[i], m["ruddy"][i], torso, stub))
            uv2.append((m["lips"][i], m["freckle"][i]))
        else:
            colours.append((ao[i], 0, 0, 1))
            uv2.append((0, 0))
    return new_object("Head", verts, faces, keys, uvs, uv2, colours, ("skin", "eye"), face_mat)


# -- delene fra MakeHuman -----------------------------------------------------------------

def build_piece(name, b):
    c = mhclo.read(name)
    verts = [M.to_blender(v) for v in mhclo.fit(c, b.body)]
    low = b.marks.crown_z - M.BUST_DEPTH_DM * 0.1 + (0.06 if name not in ("tunic", "shift") else -0.16)     # småbarna viser mer
    faces = [f for f in c.faces if any(verts[i][2] > low for i, _ in f)]
    used = sorted({i for f in faces for i, _ in f})
    new = {old: n for n, old in enumerate(used)}
    keys = {}
    for key, body in b.bodies.items():
        p = mhclo.fit(c, body)
        keys[key] = [M.to_blender(p[i]) for i in used]
    pts = [verts[i] for i in used]
    colours = None
    if name in HAIR:            # hårfestet: hvor langt håret viker før det er borte her
        colours = [(W._clamp(W.recede_pattern(p, b.marks)[0]), 0.0, 0.0, 1.0) for p in pts]
    return new_object(name, pts, [tuple(new[i] for i, _ in f) for f in faces], keys,
                      [[c.uvs[t] for _, t in f] for f in faces], None, colours)


def build_braided(name, b):
    """Hårkappa fra ponytail01 uten halen, med to fletter over skuldrene, en flettekrans eller en knute av ei flette.
    COLOR = (hårfestet, skygge mellom strengene, 1 på fletta)."""
    c = mhclo.read("ponytail01")
    fit = np.array([M.to_blender(v) for v in mhclo.fit(c, b.body)])
    group = list(range(len(fit)))

    def root(i):
        while group[i] != i:
            group[i] = group[group[i]]
            i = group[i]
        return i
    for f in c.faces:
        for i, _ in f[1:]:
            group[root(i)] = root(f[0][0])
    low = {}
    for i, v in enumerate(fit):
        low[root(i)] = min(low.get(root(i), 9.0), v[2])
    cap = [f for f in c.faces if low[root(f[0][0])] > 0.7]
    used = sorted({i for f in cap for i, _ in f})
    new = {old: n for n, old in enumerate(used)}
    verts = [tuple(fit[i]) for i in used]
    faces = [tuple(new[i] for i, _ in f) for f in cap]
    uvs = [[c.uvs[t] for _, t in f] for f in cap]
    colours = [(W._clamp(W.recede_pattern(p, b.marks)[0]), 0.0, 0.0, 1.0) for p in verts]
    keys = {key: [M.to_blender(p) for i, p in enumerate(mhclo.fit(c, body)) if i in new] for key, body in b.bodies.items()}
    body_at = np.array(b.verts)
    skull = body_at[:, 2] > b.marks.ear[2] + 0.02

    def add(path, out, on_skull, **kw):
        v, f, uv, shade, owner = B.braid(path, out, **kw)
        first = len(verts)
        verts.extend(tuple(p) for p in v)
        faces.extend(tuple(first + i for i in q) for q in f)
        uvs.extend(uv)
        colours.extend((1.0, s, 1.0, 1.0) for s in shade)
        v = np.array(v)
        near = None
        if not on_skull:           # følger huden nærmest banen
            d = np.linalg.norm(body_at[None] - path[:, None], axis=2)
            near = np.argsort(d, axis=1)[:, :60]
        for key, pos in b.keys.items():
            pos = np.array(pos)
            if on_skull:
                m = B.skull_fit(body_at[skull], pos[skull])
                moved = v * m[:, 0] + m[:, 1]
            else:
                shift = (pos - body_at)[near].mean(1)
                for _ in range(300):
                    shift[1:-1] = 0.25 * shift[:-2] + 0.5 * shift[1:-1] + 0.25 * shift[2:]
                size = float(B.skull_fit(body_at[skull], pos[skull])[:, 0].mean())      # tynnere fletter på små hoder
                moved = path[owner] + shift[owner] + (v - path[owner]) * size
            keys[key].extend(tuple(p) for p in moved)

    if name == "braids":
        for x in (-1, 1):
            path = B.spline([(x * 0.056, 0.022, 0.806), (x * 0.066, 0.016, 0.782), (x * 0.066, 0.006, 0.745), (x * 0.069, -0.024, 0.712), (x * 0.07, -0.068, 0.675),
                             (x * 0.068, -0.108, 0.625), (x * 0.067, -0.137, 0.56), (x * 0.067, -0.16, 0.49)])
            out = np.array([(x * 0.6, -0.8, 0.45)] * len(path))
            t = np.linspace(0, 1, len(path))[:, None]
            out = np.array([(x, 0.0, 0.1)]) * np.clip(1 - 3 * t, 0, 1) + out * np.clip(3 * t, 0, 1)
            add(path, out, False, width=0.0105, pitch=0.05, taper=0.12)
    else:
        bm = bmesh.new()
        vs = [bm.verts.new(v) for v in verts]
        for f in faces:
            bm.faces.new([vs[i] for i in f])
        tree = bvhtree.BVHTree.FromBMesh(bm)
        bm.free()

        def onto(origin, way):
            """Ytterst på hårkappa i retningen way fra origin"""
            hit = tree.ray_cast(origin + way * 0.3, -way, 0.3)
            return hit[0] if hit[0] is not None else origin + way * 0.08
        if name == "braid_crown":
            origin, path, out = Vector((0, -0.052, 0.845)), [], []
            for k in range(97):
                a = 2 * math.pi * k / 96
                lift = 0.90 + 0.07 * math.cos(a)                # høyere foran enn bak
                way = Vector((math.sin(a) * math.cos(lift), -math.cos(a) * math.cos(lift), math.sin(lift))).normalized()
                path.append(onto(origin, way) - way * 0.0025)
                out.append(way)
            for _ in range(6):
                path = [(path[(k - 1) % 96] + path[k % 96] * 2 + path[(k + 1) % 96]) / 4 for k in range(97)]
            path, out = np.array(path), np.array(out)
            fine = B.resample(path)
            pick = np.linspace(0, 96, len(fine))
            out = np.stack([np.interp(pick, range(97), out[:, k]) for k in range(3)], 1)
            length = float(np.linalg.norm(np.diff(fine, axis=0), axis=1).sum())
            add(fine, out, True, width=0.0088, pitch=length / round(length / 0.042))
        else:
            way = Vector((0, 0.5, 0.87)).normalized()
            base = onto(Vector((0, -0.035, 0.85)), way)
            right = Vector((1, 0, 0))
            up = way.cross(right)
            raw = []
            for k in range(161):                                # spiral inn og opp
                t = k / 160
                a, r = 2 * math.pi * 2.35 * t, 0.031 * (1 - 0.72 * t)
                raw.append(base + (right * math.cos(a) + up * math.sin(a)) * r + way * (0.004 + 0.021 * t))
            path = B.resample(np.array(raw))
            centre = np.array(base)
            out = np.array(way)[None] * 0.8 + (path - centre) / 0.031 * 0.6
            add(path, out, True, width=0.0105, pitch=0.05, taper=0.1)
    return new_object(name, verts, faces, keys, uvs, None, colours)


def build_hat(b):
    """Rund filthatt rundt skallen; følger skallens form"""
    at = np.array(b.verts)
    z0 = 0.884
    ring = at[abs(at[:, 2] - z0) < 0.008]
    lo, hi = ring.min(0), ring.max(0)
    verts, faces = B.hat(((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2 + 0.004), ((hi[0] - lo[0]) / 2 + 0.006, (hi[1] - lo[1]) / 2 + 0.004), z0)
    skull, v = at[:, 2] > b.marks.ear[2] + 0.02, np.array(verts)
    keys = {}
    for key, pos in b.keys.items():
        m = B.skull_fit(at[skull], np.array(pos)[skull])
        keys[key] = [tuple(p) for p in v * m[:, 0] + m[:, 1]]
    return new_object("hat", verts, faces, keys, [[(0, 0)] * len(f) for f in faces])


# -- skjegg og skaut: skall over huden --------------------------------------------------------

def region(b, field, margin):
    """Flatene der feltet når over -margin: (punktenes indeks, flatene, normalene)."""
    bm = bmesh.new()
    vs = [bm.verts.new(v) for v in b.verts]
    for f in b.faces:
        bm.faces.new([vs[i] for i in f])
    bm.normal_update()
    normals = [v.normal.copy() for v in vs]
    bm.free()
    faces = [f for f in b.faces if max(field(b.verts[i], b.marks) for i in f) > -margin]
    used = sorted({i for f in faces for i in f})
    new = {old: n for n, old in enumerate(used)}
    return used, [tuple(new[i] for i in f) for f in faces], normals


def build_beard(b):
    """Huden der skjegget gror; Godot tegner den i mange lag. COLOR = feltene (kjeve, overleppe, kinnskjegg), 0,5 ved
    kanten og 0,04 m over hele spennet."""
    L = b.marks
    fields = [lambda v, m, f=f: min(f(v, m), W._ear_clear(v, m, 0.001)) for f in (W._jaw_beard, W._moustache, W._sideburns)]
    used, faces, normals = region(b, lambda v, m: max(f(v, m) for f in fields), 0.004)
    verts = [Vector(b.verts[i]) for i in used]
    colours = [(*(W._clamp(0.5 + f(b.verts[i], L) / 0.04) for f in fields), 1.0) for i in used]
    keys = {key: [tuple(pos[i]) for i in used] for key, pos in b.keys.items()}
    obj = new_object("beard", verts, faces, keys, [[(0, 0)] * len(f) for f in faces], None, colours)
    obj.data.normals_split_custom_set_from_vertices([normals[i] for i in used])
    return obj


def build_fringe(b):
    """Kransen av kortklipt hår som er igjen på en skallet mann, på huden som skjegget (samme shader, feltet i COLOR.r).
    Den ligger der vikene (recede_pattern) lar håret stå og der ponytail01-kappa dekker hodet."""
    c = mhclo.read("short04")
    hair = bvhtree.BVHTree.FromPolygons([Vector(M.to_blender(v)) for v in mhclo.fit(c, b.body)], [tuple(i for i, _ in f) for f in c.faces])

    def field(v, m):
        near = hair.find_nearest(Vector(v), 0.05)
        covered = 0.012 - (near[3] if near[0] is not None else 0.05)
        return min(0.03 * (W.recede_pattern(v, m)[0] - 0.8), covered, W._ear_clear(v, m, 0.002))
    used, faces, normals = region(b, field, 0.004)
    verts = [Vector(b.verts[i]) for i in used]
    colours = [(W._clamp(0.5 + field(b.verts[i], b.marks) / 0.04), 0.0, 0.0, 1.0) for i in used]
    keys = {key: [tuple(pos[i]) for i in used] for key, pos in b.keys.items()}
    obj = new_object("fringe", verts, faces, keys, [[(0, 0)] * len(f) for f in faces], None, colours)
    obj.data.normals_split_custom_set_from_vertices([normals[i] for i in used])
    return obj


def build_skaut(b):
    """Et skaut knyttet i nakken: hodet løftet og glattet, så ørene og håret blir borte under det. COLOR.r er feltet
    (0,5 ved kanten); shaderen klipper der, så kanten blir en jevn linje."""
    L = b.marks

    # Kanten ligger i et plan fra øverst i panna, over øret og til nakken; de samme tallene står i rig.json ("cover")
    def field(v, m):
        return (v[2] + SKAUT_SLOPE * v[1] - SKAUT_AT) / math.hypot(1, SKAUT_SLOPE)
    used, faces, normals = region(b, field, 0.02)
    bm = bmesh.new()
    layers = {key: bm.verts.layers.float_vector.new(key) for key in b.keys}
    vs = [bm.verts.new(Vector(b.verts[i])) for i in used]
    for f in faces:
        bm.faces.new([vs[i] for i in f])
    for key, lay in layers.items():
        for v, i in zip(vs, used):
            v[lay] = Vector(b.keys[key][i])
    bmesh.ops.subdivide_edges(bm, edges=bm.edges, cuts=1, use_grid_fill=True, smooth=0.0)
    bm.verts.ensure_lookup_table()
    rest = [v.co.copy() for v in bm.verts]

    def drape(at):
        """Glatt, så skautet spenner over ørene, og så ut fra hodet"""
        p = [Vector(q) for q in at]
        near = [[e.other_vert(v).index for e in v.link_edges] for v in bm.verts]
        edge = [v.is_boundary for v in bm.verts]
        for _ in range(60):
            q = [p[i] if edge[i] else p[i] * 0.4 + sum((p[j] for j in near[i]), Vector()) * (0.6 / len(near[i]))
                 for i in range(len(p))]
            p = q
        # Ikke innenfor hodet: det som ble glattet inn, skyves ut igjen
        n = [Vector() for _ in p]
        for f in bm.faces:
            idx = [v.index for v in f.verts]
            a = (p[idx[1]] - p[idx[0]]).cross(p[idx[2]] - p[idx[0]])
            for i in idx:
                n[i] += a
        out = []
        for i, q in enumerate(p):
            m = n[i].normalized() if n[i].length else Vector((0, 0, 1))
            inside = max(0.0, (Vector(at[i]) - q).dot(m))
            low = W._smooth((L.eye_z - 0.01 - rest[i].z) / 0.06)
            out.append(tuple(q + m * (min(inside, 0.006) + 0.009 + 0.004 * low)))
        return out
    bm.verts.index_update()
    verts = drape(rest)
    keys = {key: drape([v[lay].copy() for v in bm.verts]) for key, lay in layers.items()}
    faces = [tuple(v.index for v in f.verts) for f in bm.faces]
    colours = [(W._clamp(0.5 + field(tuple(p), L) / 0.04), 0.0, 0.0, 1.0) for p in rest]
    bm.free()
    return new_object("skaut", verts, faces, keys, [[(0, 0)] * len(f) for f in faces], None, colours)


def main():
    only = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    b = M.bust()
    names = ["head"] + sorted(d for d in os.listdir(mhclo.ASSETS) if os.path.isdir(os.path.join(mhclo.ASSETS, d))) + ["beard", "fringe", "skaut", "hat"] + BRAIDS
    for name in names:
        if only and name not in only:
            continue
        for o in list(bpy.data.objects):
            bpy.data.objects.remove(o, do_unlink=True)
        for m in list(bpy.data.materials):
            bpy.data.materials.remove(m)
        if name == "head":
            export(build_head(b), os.path.join(OUT, "head.glb"), True)
        else:
            own = {"beard": build_beard, "fringe": build_fringe, "skaut": build_skaut, "hat": build_hat}
            obj = own[name](b) if name in own else build_braided(name, b) if name in BRAIDS else build_piece(name, b)
            export(obj, os.path.join(OUT, "wear", name + ".glb"), False)


if __name__ == "__main__":
    main()
