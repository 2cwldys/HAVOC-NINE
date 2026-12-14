# Blender helpers for the smart guns: chamfered blocks in game units (1 Blender unit = 1 game unit), each face
# tagged with a paint class (the material index) that paint.py reads. Run inside Blender:
#   exec(open(".../blocks.py").read())
# Paint classes (material slots, in this order on every part):
#   0 polymer (dark olive)   1 gunmetal   2 rubber (black grip)   3 housing (dark gunmetal, the sight)
#   4 glow teal (fullbright texture)   5 glow red (fullbright texture)   6 bore (near black)
import bpy
import bmesh
from mathutils import Vector

CLASSES = ["polymer", "gunmetal", "rubber", "housing", "glow_teal", "glow_red", "bore"]
VIEW_COLOURS = [
    (0.20, 0.23, 0.16, 1), (0.28, 0.30, 0.33, 1), (0.06, 0.06, 0.06, 1), (0.16, 0.17, 0.19, 1),
    (0.1, 0.9, 0.85, 1), (1.0, 0.1, 0.05, 1), (0.02, 0.02, 0.02, 1),
]


def class_materials(prefix="SG"):
    mats = []
    for name, col in zip(CLASSES, VIEW_COLOURS):
        m = bpy.data.materials.get(prefix + "_" + name) or bpy.data.materials.new(prefix + "_" + name)
        m.diffuse_color = col
        m.use_nodes = True
        bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        bsdf.inputs["Base Color"].default_value = col
        mats.append(m)
    return mats


def block(bm, lo, hi, cls=0, bevel=0.0, top_scale=None, shear_top=(0.0, 0.0), shear_axis="z", taper=None):
    """A box from lo to hi (x, y, z). bevel chamfers every edge (one segment). shear_top moves the top (max z)
    face by (dx, dy); taper=(sx, sy) scales the top face about its centre. Returns the new faces."""
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    pts = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    out = []
    for i, (x, y, z) in enumerate(pts):
        if i >= 4:
            if taper:
                x = cx + (x - cx) * taper[0]
                y = cy + (y - cy) * taper[1]
            x += shear_top[0]
            y += shear_top[1]
        out.append(bm.verts.new((x, y, z)))
    idx = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    faces = [bm.faces.new([out[i] for i in f]) for f in idx]
    for f in faces:
        f.material_index = cls
    if bevel > 0:
        edges = list({e for f in faces for e in f.edges})
        res = bmesh.ops.bevel(bm, geom=edges + out, offset=bevel, segments=1, affect="EDGES", profile=0.5)
        faces = faces + list(res.get("faces", []))
        for f in res.get("faces", []):
            f.material_index = cls
    return faces


def prism(bm, outline_xz, y0, y1, cls=0, bevel=0.0):
    """An extrusion along y of a convex outline [(x, z), ...] given counter-clockwise seen from +y."""
    n = len(outline_xz)
    a = [bm.verts.new((x, y0, z)) for x, z in outline_xz]
    b = [bm.verts.new((x, y1, z)) for x, z in outline_xz]
    faces = [bm.faces.new(list(reversed(a))), bm.faces.new(b)]
    for i in range(n):
        j = (i + 1) % n
        faces.append(bm.faces.new([a[i], a[j], b[j], b[i]]))
    for f in faces:
        f.material_index = cls
    bm.normal_update()
    if bevel > 0:
        edges = list({e for f in faces for e in f.edges})
        res = bmesh.ops.bevel(bm, geom=edges + a + b, offset=bevel, segments=1, affect="EDGES", profile=0.5)
        for f in res.get("faces", []):
            f.material_index = cls
    return faces


def part(name, bone, build, collection, mats):
    """A mesh object made by build(bm); custom property 'bone' names the donor bone it rides on."""
    old = bpy.data.objects.get(name)
    if old:
        bpy.data.objects.remove(old, do_unlink=True)
    bm = bmesh.new()
    build(bm)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for m in mats:
        me.materials.append(m)
    ob = bpy.data.objects.new(name, me)
    ob["bone"] = bone
    collection.objects.link(ob)
    return ob


def tris_of(ob):
    return sum(len(p.vertices) - 2 for p in ob.data.polygons)
