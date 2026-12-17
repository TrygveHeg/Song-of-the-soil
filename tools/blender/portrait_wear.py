"""Build the portrait's hair, beards, clothes and headwear and export each as
its own glTF (Rumours PORTRAIT.md 5.3, 5.5; phase 1c).

    "$BLENDER" --background --factory-startup --python-exit-code 1 \\
        --python tools/blender/portrait_wear.py -- --out game/portrait/models/wear

The pieces are described in tools/portrait/wear.py. A shell is the skin
where its field is above 0, its edge pulled onto the field's 0 line so it is
smooth, lifted off the skin and shifted; extras are lumps (a braid, a knot), a
ring (a ruff) and a hat (crown and brim). Every point follows the head's
shape keys with the skin under it (or the nearest skin, for an extra).
Hair carries a colour of (front, crown, 0, 1) for the hair shader's receding
line (wear.recede_pattern); a beard (2, 2, 0, 1), never lost.
"""
from __future__ import annotations

import argparse
import math
import os
import sys

_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

import bmesh                                                   # noqa: E402
import bpy                                                     # noqa: E402
from mathutils import Vector, kdtree                           # noqa: E402

from tools.portrait import makehuman as M                      # noqa: E402
from tools.portrait import wear as W                           # noqa: E402

#: below this, a key does not move a piece and is left out of its file
KEY_EPS = 1e-5


def _normals(b) -> list[Vector]:
    me = bpy.data.meshes.new("_skin")
    me.from_pydata(b.verts, [], b.faces)
    me.update()
    out = [Vector(v.normal) for v in me.vertices]
    bpy.data.meshes.remove(me)
    return out


#: how far in from its edge (metres of field) hair is at its full thickness;
#: the hair shader blends it into the skin over this band
EDGE_BAND = 0.008


def _flow(piece: W.Piece, p, n, L) -> Vector:
    """The strands' direction at p, laid onto the surface with normal n."""
    d = Vector(piece.flow(tuple(p), L)) if piece.flow else Vector((0.0, 0.0, -1.0))
    if n is not None:
        d = d - n * d.dot(n)
    return d.normalized() if d.length > 1e-9 else Vector((0.0, 0.0, -1.0))


#: hair is built on the skin split this many times (each face into four), so
#: its outline can wander and its locks show: the scalp's own points are
#: about 9 mm apart, the hair's 4.5 mm
REFINE = {"hair": 1, "beard": 1}


def _region(piece: W.Piece, b, normals, margin: float = 0.012):
    """The skin under a piece and a little round it, split REFINE times:
    (points, normals, weights over the skin's points, faces)."""
    L = b.marks
    f = [piece.field(v, L) for v in b.verts]
    faces = [fc for fc in b.faces if any(f[i] > -margin for i in fc)]
    local: dict[int, int] = {}
    P, N, Wt = [], [], []
    for fc in faces:
        for i in fc:
            if i not in local:
                local[i] = len(P)
                P.append(Vector(b.verts[i]))
                N.append(normals[i])
                Wt.append({i: 1.0})
    F = [tuple(local[i] for i in fc) for fc in faces]

    def mean(ids):
        w: dict[int, float] = {}
        for k in ids:
            for i, x in Wt[k].items():
                w[i] = w.get(i, 0.0) + x / len(ids)
        P.append(sum((P[k] for k in ids), Vector()) / len(ids))
        N.append(sum((N[k] for k in ids), Vector()).normalized())
        Wt.append(w)
        return len(P) - 1

    for _ in range(REFINE.get(piece.part, 0)):
        mids: dict[tuple[int, int], int] = {}

        def mid(a, c):
            key = (min(a, c), max(a, c))
            if key not in mids:
                mids[key] = mean([a, c])
            return mids[key]

        out = []
        for fc in F:
            m = [mid(fc[k], fc[(k + 1) % len(fc)]) for k in range(len(fc))]
            if len(fc) == 4:
                c = mean(list(fc))
                out += [(fc[k], m[k], c, m[k - 1]) for k in range(4)]
            else:
                out += [(fc[0], m[0], m[2]), (m[0], fc[1], m[1]), (m[2], m[1], fc[2]), (m[0], m[1], m[2])]
        F = out
    return P, N, [list(w.items()) for w in Wt], F


def _shell(piece: W.Piece, b, normals):
    """(points, faces, under, edge, flow, lift): under is per point [(skin
    index, weight)], edge 0 on the outline to 1 a band inside, flow the
    strands' way, lift how far the point stands off the skin."""
    L = b.marks
    P, N, Wt, F = _region(piece, b, normals)
    f = [piece.field(tuple(v), L) for v in P]
    faces = [fc for fc in F if any(f[i] > 0 for i in fc)]
    if not faces:
        return [], [], [], [], [], []
    near: dict[int, set[int]] = {}
    for fc in faces:
        for i in fc:
            near.setdefault(i, set()).update(fc)
    # a narrow piece (a moustache) is "inside" sooner: never all edge
    band = min(EDGE_BAND, 0.5 * max(f[i] for i in near))
    index, pts, under, edge, flow, lifts = {}, [], [], [], [], []
    for i in sorted(near):
        v, n = P[i], N[i]
        if f[i] > 0:
            p, w, inside = v, Wt[i], f[i]
        else:                    # onto the 0 line, between it and the inside
            acc, nacc, w = Vector(), Vector(), []
            ins = [j for j in near[i] if f[j] > 0]
            for j in ins:
                t = f[j] / (f[j] - f[i])
                acc += P[j].lerp(v, t)
                nacc += N[j].lerp(n, t)
                w += [(k, x * (1 - t) / len(ins)) for k, x in Wt[j]]
                w += [(k, x * t / len(ins)) for k, x in Wt[i]]
            p, n, inside = acc / len(ins), nacc.normalized(), 0.0
        keep = piece.edge_lift + (1 - piece.edge_lift) * W._smooth(inside / 0.01)
        up = piece.lift(tuple(p), L) * keep
        q = p + n * up
        if piece.shift:
            q += Vector(piece.shift(tuple(p), L))
        index[i] = len(pts)
        pts.append(q)
        under.append(w)
        edge.append(min(1.0, inside / band))
        flow.append(_flow(piece, p, n, L))
        lifts.append(up)
    return pts, [tuple(index[i] for i in fc) for fc in faces], under, edge, flow, lifts


def _lumps(params):
    """Balls along a path, a little to each side by turns: a braid, a knot."""
    path = [Vector(p) for p in params["path"]]
    lengths = [(path[k + 1] - path[k]).length for k in range(len(path) - 1)]
    total = sum(lengths)
    bm = bmesh.new()
    s, k, along, n = 0.0, 0, 0.0, 0
    while s <= total + 1e-9:
        while k < len(lengths) - 1 and along > lengths[k]:
            along -= lengths[k]
            k += 1
        t = min(1.0, along / lengths[k]) if lengths[k] else 0.0
        c = path[k].lerp(path[k + 1], t)
        r = params["radius"] * (1 - (1 - params["taper"]) * s / total)
        d = (path[k + 1] - path[k]).normalized()
        side = d.cross(Vector((0, 1, 0))).normalized() if abs(d.y) < 0.9 else Vector((1, 0, 0))
        twist = params.get("twist", 0.28)
        c = c + side * (twist * r if n % 2 else -twist * r)
        made = bmesh.ops.create_uvsphere(bm, u_segments=10, v_segments=7, radius=r)
        bmesh.ops.scale(bm, vec=(1.0, 1.0, 1.15), verts=made["verts"])
        bmesh.ops.translate(bm, vec=c, verts=made["verts"])
        s += params["step"]
        along += params["step"]
        n += 1
    return bm


def _ring(params):
    """A pleated ring round the neck: the priest's ruff."""
    cx, cy, cz = params["centre"]
    rx, ry = params["radii"]
    tube, pleats = params["tube"], params["pleats"]
    seg, around = 96, 10
    bm = bmesh.new()
    rows = []
    for a in range(seg):
        th = 2 * math.pi * a / seg
        out = Vector((math.cos(th), math.sin(th), 0))
        c = Vector((cx + rx * math.cos(th), cy + ry * math.sin(th), cz))
        r = tube * (1 + 0.22 * math.sin(pleats * th))
        row = []
        for k in range(around):
            ph = 2 * math.pi * k / around
            row.append(bm.verts.new(c + out * (r * math.cos(ph)) + Vector((0, 0, 0.75 * r * math.sin(ph)))))
        rows.append(row)
    for a in range(seg):
        for k in range(around):
            r0, r1 = rows[a], rows[(a + 1) % seg]
            bm.faces.new((r0[k], r1[k], r1[(k + 1) % around], r0[(k + 1) % around]))
    return bm


def _hat(params, b):
    """A crown and a brim round the head at `at` over the eyes: the head's
    outline there, `gap` out from it; the brim `brim` wide at the front and
    the back, drooping `droop` at the back."""
    L = b.marks
    h = L.eye_z + params["at"]
    ring = [v for v in b.verts if abs(v[2] - h) < 0.008 and v[1] < L.back_y + 0.01]
    cx = sum(v[0] for v in ring) / len(ring)
    cy = sum(v[1] for v in ring) / len(ring)
    seg = 48
    radius = []
    for a in range(seg):
        th = 2 * math.pi * a / seg
        best = 0.0
        for x, y, _ in ring:
            ang = math.atan2(y - cy, x - cx) % (2 * math.pi)
            if abs((ang - th + math.pi) % (2 * math.pi) - math.pi) < math.pi / seg * 1.5:
                best = max(best, math.hypot(x - cx, y - cy))
        radius.append(best)
    radius = [r or max(radius) for r in radius]
    bm = bmesh.new()
    gap, front, back = params["gap"], params["brim"][0], params["brim"][1]

    def at(a, r_add, dz, scale=1.0):
        th = 2 * math.pi * a / seg
        back_ness = (1 + math.sin(th)) / 2          # +y is the back
        r = (radius[a] + gap) * scale + r_add
        return Vector((cx + r * math.cos(th), cy + r * math.sin(th), h + dz)), back_ness

    def loop(r_add_fn, dz_fn, scale=1.0):
        out = []
        for a in range(seg):
            p, bn = at(a, 0.0, 0.0, scale)
            th = 2 * math.pi * a / seg
            r = r_add_fn(bn)
            out.append(bm.verts.new(p + Vector((r * math.cos(th), r * math.sin(th), dz_fn(bn)))))
        return out

    def bridge(l0, l1):
        for a in range(seg):
            bm.faces.new((l0[a], l0[(a + 1) % seg], l1[(a + 1) % seg], l1[a]))

    droop = params.get("droop", 0.0)
    width = lambda bn: front + (back - front) * bn                 # noqa: E731
    thick = 0.004
    inner_top = loop(lambda bn: 0.0, lambda bn: 0.0)
    outer_top = loop(width, lambda bn: -droop * bn * bn)
    outer_bot = loop(width, lambda bn: -droop * bn * bn - thick)
    inner_bot = loop(lambda bn: 0.0, lambda bn: -thick)
    bridge(outer_top, inner_top)        # the brim's top, facing up
    bridge(outer_bot, outer_top)        # its edge
    bridge(inner_bot, outer_bot)        # its underside
    if params["crown"] > 0:
        top = loop(lambda bn: 0.0, lambda bn: params["crown"], params["taper"])
        bridge(inner_top, top)
        c = bm.verts.new(Vector((cx, cy, h + params["crown"] + 0.004)))
        for a in range(seg):
            bm.faces.new((top[a], top[(a + 1) % seg], c))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def build(b=None) -> dict[str, bpy.types.Object]:
    """Every piece of wear.PIECES as an object with the head's keys."""
    b = b or M.bust()
    normals = _normals(b)
    tree = kdtree.KDTree(len(b.verts))
    for i, v in enumerate(b.verts):
        tree.insert(v, i)
    tree.balance()
    out = {}
    for name, piece in W.PIECES.items():
        pts, faces, under, edge, flow, lifts = _shell(piece, b, normals)
        bm = bmesh.new()
        made = [bm.verts.new(p) for p in pts]
        for fc in faces:
            if len(set(fc)) >= 3:
                try:
                    bm.faces.new([made[i] for i in fc])
                except ValueError:
                    pass
        for kind, params in piece.extras:
            extra = {"lumps": _lumps, "ring": _ring}.get(kind)
            part = extra(params) if extra else _hat(params, b)
            lookup = {}
            for v in part.verts:
                lookup[v] = bm.verts.new(v.co)
                under.append([(tree.find(v.co)[1], 1.0)])
                edge.append(1.0)
                flow.append(_flow(piece, v.co, None, b.marks))
                lifts.append(0.0)
            for f in part.faces:
                bm.faces.new([lookup[v] for v in f.verts])
            part.free()
        me = bpy.data.meshes.new(name)
        bm.to_mesh(me)
        bm.free()
        me.uv_layers.new(name="uv")      # Godot wants UVs for its tangents
        mat = bpy.data.materials.get(piece.material) or bpy.data.materials.new(piece.material)
        me.materials.append(mat)
        for poly in me.polygons:
            poly.use_smooth = True
        obj = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(obj)
        if piece.material == "hair":     # a beard and an extra never recede
            col = me.color_attributes.new("masks", "FLOAT_COLOR", "POINT")
            for i, v in enumerate(me.vertices):
                scalp = piece.part == "hair" and i < len(pts)
                front, crown = W.recede_pattern(tuple(v.co), b.marks) if scalp else (2.0, 2.0)
                col.data[i].color = (front, crown, edge[i], 1.0)
            # the strands' way: uv = (x, y), flow = (z, lift), Blender's axes;
            # the lift lets the shader make the hair fuller or thinner
            uv, uv2 = me.uv_layers["uv"], me.uv_layers.new(name="flow")
            for loop in me.loops:
                d = flow[loop.vertex_index]
                uv.data[loop.index].uv = (d.x, d.y)
                uv2.data[loop.index].uv = (d.z, lifts[loop.vertex_index])
        obj.shape_key_add(name="Basis")
        for key, positions in b.keys.items():
            deltas = [sum(((Vector(positions[i]) - Vector(b.verts[i])) * w for i, w in ws), Vector())
                      for ws in under]
            if max((d.length for d in deltas), default=0.0) < KEY_EPS:
                continue
            sk = obj.shape_key_add(name=key)
            for i, d in enumerate(deltas):
                sk.data[i].co = me.vertices[i].co + d
        out[name] = obj
    return out


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser(prog="portrait_wear")
    ap.add_argument("--out", required=True)
    args = ap.parse_args(argv)
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)
    pieces = build()
    os.makedirs(os.path.abspath(args.out), exist_ok=True)
    for name, obj in pieces.items():
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        path = os.path.join(os.path.abspath(args.out), f"{name}.glb")
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True,
                                  export_morph=True, export_morph_normal=True, export_apply=False,
                                  export_vertex_color="ACTIVE")
        keys = obj.data.shape_keys
        print(f"EXPORTED {name} verts={len(obj.data.vertices)} "
              f"keys={len(keys.key_blocks) - 1 if keys else 0}")


if __name__ == "__main__":
    main()
