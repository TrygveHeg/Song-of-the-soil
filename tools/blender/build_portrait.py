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

from tools.portrait import makehuman as M, mhclo, wear as W    # noqa: E402

OUT = os.path.join(ROOT, "game", "portrait", "models")
AO_RAYS, AO_REACH = 64, 0.035
EYE_RADIUS = 0.0157     # MakeHumans eget øyeeple er 0,016; litt mindre, så det ikke stikker gjennom lokkene
SKAUT_AT, SKAUT_SLOPE = 0.778, 0.6
KEY_EPS = 2e-4          # meter: nøkler som flytter en del mindre enn dette, tas ikke med
HAIR = ["short01", "short02", "short04", "long01", "ponytail01", "curled"]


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
    names = ["head"] + sorted(d for d in os.listdir(mhclo.ASSETS) if os.path.isdir(os.path.join(mhclo.ASSETS, d))) + ["beard", "skaut"]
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
            obj = {"beard": build_beard, "skaut": build_skaut}[name](b) if name in ("beard", "skaut") else build_piece(name, b)
            export(obj, os.path.join(OUT, "wear", name + ".glb"), False)


if __name__ == "__main__":
    main()
