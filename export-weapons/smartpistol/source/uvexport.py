# UV unwrap and export for the smart guns, run inside Blender.
#   unwrap(objects, margin)    one atlas over all the objects (Smart UV Project, multi-object, so one texel size)
#   export(objects, path, texture_of)   the triangles as JSON for build/models.mjs:
#     { parts: [{ name, bone, texture, tris: [[{ p: [x, y, z], uv: [u, v] } x3]] }], muzzle: [x, y, z] }
#   p in the donor model's space at idle frame 0 (game units); uv 0 to 1 with v down from the picture's top (SMAK's).
#   Triangles are counter-clockwise seen from outside (Blender's own winding).
import bpy
import bmesh
import json
import math


def unwrap(objects, margin=0.008, angle=55.0):
    bpy.ops.object.mode_set(mode="OBJECT") if bpy.context.object and bpy.context.object.mode != "OBJECT" else None
    bpy.ops.object.select_all(action="DESELECT")
    vl = bpy.context.view_layer
    for ob in objects:
        ob.hide_viewport = False
        for c in ob.users_collection:
            lc = vl.layer_collection.children.get(c.name)
            if lc:
                lc.hide_viewport = False
        ob.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=margin, area_weight=0.0, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    try:
        bpy.ops.uv.pack_islands(rotate=True, margin=margin)
    except (TypeError, RuntimeError) as e:
        print("pack_islands skipped (smart_project packed already):", e)
    bpy.ops.object.mode_set(mode="OBJECT")


def tris_of_object(ob):
    me = ob.data
    me.calc_loop_triangles()
    uvl = me.uv_layers.active.data
    mw = ob.matrix_world
    out = []
    for lt in me.loop_triangles:
        tri = []
        for li, vi in zip(lt.loops, lt.vertices):
            p = mw @ me.vertices[vi].co
            u, v = uvl[li].uv
            tri.append({"p": [round(p.x, 5), round(p.y, 5), round(p.z, 5)], "uv": [round(u, 6), round(1 - v, 6)]})
        out.append(tri)
    return out


def export(objects, path, texture_of, muzzle=None, extra=None):
    parts = []
    for ob in objects:
        parts.append({"name": ob.name, "bone": ob.get("bone", ""), "texture": texture_of(ob), "tris": tris_of_object(ob)})
    data = {"parts": parts}
    if muzzle is not None:
        data["muzzle"] = [round(v, 5) for v in muzzle]
    if extra:
        data.update(extra)
    with open(path, "w") as f:
        json.dump(data, f, separators=(",", ":"))
    return {p["name"]: len(p["tris"]) for p in parts}
