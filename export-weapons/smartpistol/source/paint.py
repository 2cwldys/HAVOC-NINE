# Pixel paint for the smart guns, run inside Blender (numpy): every face of the given parts is painted into its UV
# place with its class's colour, the light baked in (a key light from above, front and the player's side, so the
# shading is in the colour as in GoldSrc's own guns), a darker foot and lighter head on each face, light edges
# where a hard edge turns outwards (worn: the polymer shows grey, the metal bright steel), dark lines where it
# turns inwards, and the details a function of the place on the gun (decals(...) below, per gun). Then the
# islands are grown a few pixels so that no seam shows, and the picture is saved as a PNG (SMAK cuts it to 256
# colours when the model is built). Deterministic: no random state but a hash of the pixel's place.
#   exec(open(".../paint.py").read()); paint(objects, 512, "out.png", decals=fn, uv="UVMap")
import bpy
import bmesh
import numpy as np
from mathutils import Vector

BASE = {
    0: (62, 68, 50),     # polymer, dark olive
    1: (78, 82, 88),     # gunmetal
    2: (30, 31, 30),     # rubber
    3: (52, 55, 60),     # housing
    4: (40, 235, 215),   # glow teal
    5: (255, 40, 25),    # glow red
    6: (10, 10, 10),     # bore
}
WORN = {0: (120, 122, 108), 1: (150, 155, 160), 2: (70, 70, 68), 3: (115, 120, 128), 4: (200, 255, 250), 5: (255, 190, 170), 6: (30, 30, 30)}
GLOW = (4, 5)
LIGHT = Vector((0.35, 0.45, 0.82)).normalized()


def _hash(ix, iy, iz):
    h = (ix * 73856093) ^ (iy * 19349663) ^ (iz * 83492791)
    h = (h ^ (h >> 13)) * 1274126177
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def _vnoise(p, scale):
    """Blocky value noise of a 3D place (no interpolation: patches of paint, not a smooth cloud)."""
    q = np.floor(p / scale).astype(np.int64)
    h = (q[:, 0] * 73856093) ^ (q[:, 1] * 19349663) ^ (q[:, 2] * 83492791)
    h = (h ^ (h >> 13)) * 1274126177
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def paint(objects, size, out, decals=None, uv="UVMap", glow=False, height=None):
    W = size
    H = height or size
    img = np.zeros((H, W, 3), np.float32)
    filled = np.zeros((H, W), bool)
    for ob in objects:
        bm = bmesh.new()
        bm.from_mesh(ob.data)
        bm.transform(ob.matrix_world)
        bm.normal_update()
        lay = bm.loops.layers.uv[uv]
        for f in bm.faces:
            cls = f.material_index
            if (cls in GLOW) != glow:
                continue
            n = f.normal
            uvs = [l[lay].uv for l in f.loops]
            px = np.array([[u.x * W, (1 - u.y) * H] for u in uvs])
            P3 = np.array([l.vert.co[:] for l in f.loops])
            # edge kinds: +1 outward hard edge, -1 inward, 0 soft
            kinds = []
            for l in f.loops:
                e = l.edge
                k = 0
                if len(e.link_faces) == 2:
                    ang = e.calc_face_angle(0)
                    if ang > 0.35:
                        k = 1 if e.is_convex else -1
                else:
                    k = 1
                kinds.append(k)
            x0, y0 = np.floor(px.min(0)).astype(int) - 1
            x1, y1 = np.ceil(px.max(0)).astype(int) + 1
            x0, y0 = max(x0, 0), max(y0, 0)
            x1, y1 = min(x1, W - 1), min(y1, H - 1)
            if x1 < x0 or y1 < y0:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            pts = np.stack([gx.ravel(), gy.ravel()], 1)
            # inside: the polygon's fan triangles, barycentric (gives the 3D place too)
            inside = np.zeros(len(pts), bool)
            P = np.zeros((len(pts), 3))
            for i in range(1, len(px) - 1):
                a, b, c = px[0], px[i], px[i + 1]
                v0, v1 = b - a, c - a
                d = v0[0] * v1[1] - v0[1] * v1[0]
                if abs(d) < 1e-9:
                    continue
                r = pts - a
                s = (r[:, 0] * v1[1] - r[:, 1] * v1[0]) / d
                t = (v0[0] * r[:, 1] - v0[1] * r[:, 0]) / d
                m = (s >= -0.02) & (t >= -0.02) & (s + t <= 1.02) & ~inside
                inside |= m
                P[m] = P3[0] + np.outer(s[m], P3[i] - P3[0]) + np.outer(t[m], P3[i + 1] - P3[0])
            if not inside.any():
                continue
            pts, P = pts[inside], P[inside]
            # distance to each edge in pixels, and the kind of the nearest
            dist = np.full(len(pts), 1e9)
            kind = np.zeros(len(pts), int)
            for i in range(len(px)):
                a, b = px[i], px[(i + 1) % len(px)]
                ab = b - a
                L2 = max(ab @ ab, 1e-9)
                t = np.clip(((pts - a) @ ab) / L2, 0, 1)
                dd = np.linalg.norm(pts - (a + np.outer(t, ab)), axis=1)
                better = dd < dist
                dist[better] = dd[better]
                kind[better] = kinds[i]
            base = np.array(BASE[cls], np.float32)
            worn = np.array(WORN[cls], np.float32)
            if glow:
                col = np.tile(base, (len(pts), 1))
                col[dist < 1.0] *= 0.75
            else:
                lam = max(0.0, n.dot(LIGHT))
                shade = 0.50 + 0.62 * lam + (0.10 if n.z > 0.5 else 0) - (0.12 if n.z < -0.5 else 0)
                # a painted gradient: lighter at the face's top, darker at its foot
                zs = P3[:, 2]
                zr = max(zs.max() - zs.min(), 0.3)
                grad = 1.0 + 0.16 * ((P[:, 2] - zs.mean()) / zr)
                blot = 1.0 + 0.035 * (np.floor(_vnoise(P, 0.9) * 3) - 1)
                col = base[None, :] * (shade * grad * blot)[:, None]
                # edges: outward hard edges catch the light (a clean line, brighter where the face looks up or to
                # the light), worn through in a few chunky places; inward ones go dark with a short falloff
                out_e = (kind == 1) & (dist < 1.0)
                lit = 0.42 if (lam > 0.3 or n.z > 0.3) else 0.18
                col[out_e] = col[out_e] * (1 - lit) + worn * lit
                wear = out_e & (_vnoise(P + 3.1, 0.45) > 0.72) & (lam > 0.2)
                col[wear] = worn
                in_e = (kind == -1) & (dist < 3.0)
                col[in_e] *= (0.55 + 0.45 * np.clip(dist[in_e] / 3.0, 0, 1))[:, None]
            if decals:
                col = decals(P, n, cls, col, dist)
            iy = np.floor(pts[:, 1]).astype(int)
            ix = np.floor(pts[:, 0]).astype(int)
            img[iy, ix] = col
            filled[iy, ix] = True
        bm.free()
    # grow the islands so that no seam shows
    for _ in range(6):
        grow = np.zeros_like(img)
        cnt = np.zeros(filled.shape, np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            sh = np.roll(np.roll(filled, dy, 0), dx, 1)
            shi = np.roll(np.roll(img, dy, 0), dx, 1)
            add = sh & ~filled
            grow[add] += shi[add]
            cnt[add] += 1
        new = cnt > 0
        img[new] = grow[new] / cnt[new][:, None]
        filled |= new
    img[~filled] = (40, 40, 40)
    img = np.clip(img, 0, 255)
    name = out.replace("\\", "/").split("/")[-1]
    old = bpy.data.images.get(name)
    if old is not None:
        bpy.data.images.remove(old)
    im = bpy.data.images.new(name, W, H)
    rgba = np.ones((H, W, 4), np.float32)
    rgba[:, :, :3] = img[::-1] / 255.0
    im.colorspace_settings.name = "sRGB"
    im.pixels.foreach_set(rgba.ravel())
    im.filepath_raw = out
    im.file_format = "PNG"
    im.save()
    return im


def apply_texture(prefix, im, classes):
    """Shows the painted picture on the parts in Blender (the class materials keep their slots)."""
    for c in classes:
        m = bpy.data.materials[prefix + "_" + c]
        nt = m.node_tree
        tex = next((n for n in nt.nodes if n.type == "TEX_IMAGE"), None) or nt.nodes.new("ShaderNodeTexImage")
        tex.image = im
        tex.interpolation = "Closest"
        bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
