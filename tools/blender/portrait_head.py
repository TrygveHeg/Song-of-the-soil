"""Build the portrait's head and export it as glTF (Rumours PORTRAIT.md 5, 5.5; phase 0).

    "$BLENDER" --background --factory-startup --python-exit-code 1 \\
        --python tools/blender/portrait_head.py -- --out game/portrait/models/head.glb

The bust and its shape keys come from tools/portrait/makehuman.py (MakeHuman's
CC0 base mesh and targets). The eyes are added here. Hair, beards, clothes
and headwear are pieces of their own (portrait_wear.py), each its own .glb.
Materials are named, not coloured for good: Godot colours them from the look
(rig.json).
"""
from __future__ import annotations

import argparse
import json
import math
import os
import sys

_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if _ROOT not in sys.path:
    sys.path.insert(0, _ROOT)

import bmesh                                                   # noqa: E402
import bpy                                                     # noqa: E402
from mathutils import Vector, bvhtree                         # noqa: E402

from tools.portrait import makehuman as M                      # noqa: E402
from tools.portrait import wear as W                           # noqa: E402

#: material name -> a neutral colour for Blender's own look at the file
MATERIALS = {"skin": (0.80, 0.66, 0.56), "eye": (0.85, 0.83, 0.80)}
#: the baked soft shade (5.4): rays per point, how far they look, metres
AO_RAYS, AO_REACH = 48, 0.035
#: the point attributes the shaders read (5.4): a colour of (ao, ruddy,
#: brow, stubble) and a UV of (lips, freckle) on the skin, of the eye's front
#: (x, z over its radius) on an eyeball
COLOUR, UV = "masks", "mask_uv"
STUDIO = os.path.join(_ROOT, "game", "portrait", "studio.json")
#: the eyeball sits a little behind its socket's centre
EYE_BACK = Vector((0, 0.004, 0))
#: wider than round across, so the ball fills the lids' outer corner, which a
#: three-quarter view looks into (else the socket shows there, near black)
EYE_WIDE = 1.1


def _material(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*MATERIALS[name], 1)
    m.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.7
    return m


def _clear():
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)


def build(b: "M.Bust | None" = None) -> bpy.types.Object:
    """The head: the bust's skin and the eyes. Hair, beards, clothes and
    headwear are pieces of their own (portrait_wear.py)."""
    _clear()
    b = b or M.bust()
    mats = {n: _material(n) for n in MATERIALS}
    mesh = bpy.data.meshes.new("head")
    mesh.from_pydata(b.verts, [], b.faces)
    for m in MATERIALS:
        mesh.materials.append(mats[m])
    for poly in mesh.polygons:
        poly.material_index = 0
        poly.use_smooth = True
    head = bpy.data.objects.new("Head", mesh)
    bpy.context.scene.collection.objects.link(head)

    extra = []
    for side, eye in enumerate(b.eyes):
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=16, v_segments=12, radius=b.eye_radius)
        bmesh.ops.scale(bm, vec=(EYE_WIDE, 1.0, 1.0), verts=bm.verts)
        bmesh.ops.translate(bm, vec=Vector(eye) + EYE_BACK, verts=bm.verts)
        extra.append(("eye", bm, side))

    # join the extras into the head's mesh, after its own points
    first = len(mesh.vertices)
    # per extra point: ("eye", side), the eyeball it belongs to
    under: list = []
    whole = bmesh.new()
    whole.from_mesh(mesh)
    for name, bm, side in extra:
        index = list(MATERIALS).index(name)
        lookup = {}
        for v in bm.verts:
            lookup[v] = whole.verts.new(v.co)
            under.append(("eye", side))
        for f in bm.faces:
            nf = whole.faces.new([lookup[v] for v in f.verts])
            nf.material_index = index
            nf.smooth = True
        bm.free()
    whole.to_mesh(mesh)
    whole.free()

    # shape keys: the head's from the targets; an eyeball moves and grows
    # with its socket, so a closing lid does not push it in
    _paint_masks(mesh, b, first, under)
    head.shape_key_add(name="Basis")
    for key, positions in b.keys.items():
        sk = head.shape_key_add(name=key)
        for i, p in enumerate(positions):
            sk.data[i].co = p
        for j, (_, side) in enumerate(under):
            i = first + j
            c0 = Vector(b.eyes[side])
            c, scale = b.eye_keys[key][side]
            sk.data[i].co = Vector(c) + (mesh.vertices[i].co - c0) * scale
    return head


def _directions(n: int) -> list[Vector]:
    """n fixed directions over the upper half of a sphere, cosine-weighted
    (a Fibonacci spiral): the same rays every build."""
    out = []
    for k in range(n):
        r = math.sqrt((k + 0.5) / n)
        a = k * math.pi * (3.0 - math.sqrt(5.0))
        out.append(Vector((r * math.cos(a), r * math.sin(a), math.sqrt(max(0.0, 1.0 - r * r)))))
    return out


def _ao(mesh) -> list[float]:
    """The soft shade in folds and corners (5.4), per point: the share of
    rays over its surface that run free for AO_REACH, the near hits counted
    most. Baked for the neutral face, hair and eyes in place."""
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bm.verts.ensure_lookup_table()
    bm.normal_update()
    tree = bvhtree.BVHTree.FromBMesh(bm)
    rays = _directions(AO_RAYS)
    out = []
    for v in bm.verts:
        n = v.normal if v.normal.length > 0 else Vector((0, 0, 1))
        frame = n.to_track_quat("Z", "Y").to_matrix()
        start = v.co + n * 2e-4
        shade = 0.0
        for d in rays:
            hit = tree.ray_cast(start, frame @ d, AO_REACH)
            if hit[0] is not None:
                shade += 1.0 - hit[3] / AO_REACH
        out.append(1.0 - shade / len(rays))
    bm.free()
    return out


def _paint_masks(mesh, b, first: int, under: list) -> None:
    """The colour (ao, ruddy, brow, 1) and UV (lips, freckle) of the skin; an
    eyeball's UV is its front, so the shader draws a round iris (5.4)."""
    ao = _ao(mesh)
    col = mesh.color_attributes.new(COLOUR, "FLOAT_COLOR", "POINT")
    uv = mesh.uv_layers.new(name=UV)
    m = b.masks
    covered = {i for f, s in zip(b.faces, b.shirt) if s for i in f}
    beard = [0.0 if i in covered else W.stubble(v, b.marks) for i, v in enumerate(b.verts)]
    with open(STUDIO, encoding="utf-8") as fh:
        camera = Vector(json.load(fh)["camera"]["at"])
    gaze = []
    for eye in b.eyes:                   # the eyes look into the camera
        ahead = (camera - (Vector(eye) + EYE_BACK)).normalized()
        right = Vector((0, 0, 1)).cross(ahead).normalized()
        gaze.append((ahead, right, ahead.cross(right).normalized()))
    for i in range(len(mesh.vertices)):
        if i < first:
            col.data[i].color = (ao[i], m["ruddy"][i], m["brow"][i], beard[i])
        else:
            col.data[i].color = (ao[i], 0.0, 0.0, 1.0)
    for loop in mesh.loops:
        i = loop.vertex_index
        if i < first:
            uv.data[loop.index].uv = (m["lips"][i], m["freckle"][i])
        elif isinstance(under[i - first], tuple):
            c = Vector(b.eyes[under[i - first][1]]) + EYE_BACK
            ahead, right, up = gaze[under[i - first][1]]
            p = (mesh.vertices[i].co - c) / b.eye_radius
            # the half towards the camera by its across and up; the back
            # mirrored out past 1, white
            x, z = p.dot(right), p.dot(up)
            r = math.hypot(x, z)
            s = 1.0 if p.dot(ahead) > 0 or r == 0 else (2.0 - r) / r
            uv.data[loop.index].uv = (x * s, z * s)
        else:
            uv.data[loop.index].uv = (0.0, 0.0)
    mesh.color_attributes.active_color = col


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(prog="portrait_head")
    parser.add_argument("--out", required=True)
    args = parser.parse_args(argv)
    head = build()
    bpy.ops.object.select_all(action="DESELECT")
    head.select_set(True)
    bpy.context.view_layer.objects.active = head
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=os.path.abspath(args.out), export_format="GLB",
                              use_selection=True, export_morph=True, export_morph_normal=True,
                              export_apply=False, export_vertex_color="ACTIVE")
    print(f"EXPORTED {args.out} verts={len(head.data.vertices)} "
          f"keys={len(head.data.shape_keys.key_blocks) - 1}")


if __name__ == "__main__":
    main()
