# Blender's pictures of a vehicle: its exported .obj with the very 8-bit BMPs SMAK made for the game (<vehicle>/source); where a
# paint has holes (the damaged skins' torn plates, a masked texture in the game) its alpha comes from the 32-bit paint in work/.
#
#   blender --background --factory-startup --python-exit-code 1 --python render.py -- --vehicle <folder> --previews <folder>
#           --shots front34:neutral_0,side:neutral_0,top:msr_2,...
#
# A shot is view:paint. Views: front34 (the front three-quarter), back (the back three-quarter), side (the left, flat), top (flat, the
# front up). Paints: <colour>_<damage> (neutral, msr, ins; 0 whole, 1 damaged, 2 heavily damaged), burnt. Each writes
# blender_<view>_<paint>.png. Lit by a sun and a grey sky on a concrete-grey ground; the camera frames the model by its size.
import bpy, json, math, os, sys
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
def opt(name, default=None):
    return args[args.index(name) + 1] if name in args else default
DIR = os.path.abspath(opt("--vehicle"))
SRC, WORK = os.path.join(DIR, "source"), os.path.join(DIR, "work")
OUT = os.path.abspath(opt("--previews", os.path.join(WORK, "previews")))
SHOTS = [s.split(":") for s in opt("--shots", "front34:neutral_0").split(",")]
os.makedirs(OUT, exist_ok=True)
rig = json.load(open(os.path.join(SRC, "rig.json")))
NAME = rig["name"]
lo, hi = rig["size"]["min"], rig["size"]["max"]
mid = [(a + b) / 2 for a, b in zip(lo, hi)]
span = max(hi[0] - lo[0], hi[1] - lo[1])

def body_name(paint):
    if paint == "burnt": return f"{NAME}_burnt.bmp", "paint_burnt.png"
    colour, level = paint.split("_")
    png = f"paint_{colour}_{level}.png"
    if level == "0":
        return (f"{NAME}.bmp" if colour == "neutral" else f"{NAME}_{colour}.bmp"), png
    return f"{NAME}_{colour}_d{level}.bmp", png

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
bpy.ops.wm.obj_import(filepath=os.path.join(SRC, f"{NAME}.obj"), forward_axis="Y", up_axis="Z")
parts = [o for o in scene.objects if o.type == "MESH"]
# the wreck's own parts are not the vehicle's
for o in list(parts):
    if o.name in rig.get("wreck_only", []):
        bpy.data.objects.remove(o)
        parts.remove(o)

def image(path):
    name = os.path.basename(path)
    img = bpy.data.images.get(name) or bpy.data.images.load(path)
    return img
def material(name, colour_img):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = colour_img
    tex.interpolation = "Linear"
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    alpha = nt.nodes.new("ShaderNodeTexImage")       # the holes, from the 32-bit paint
    alpha.interpolation = "Closest"
    bsdf.inputs["Roughness"].default_value = 0.82
    for key in ("Specular IOR Level", "Specular"):
        if key in bsdf.inputs:
            bsdf.inputs[key].default_value = 0.25
    return m, tex, alpha, bsdf
body_mat, body_tex, body_alpha, body_bsdf = material("body", image(os.path.join(SRC, f"{NAME}.bmp")))
track_png = os.path.join(SRC, f"{NAME}_track.bmp")
track_mat, track_tex, _, _ = material("track", image(track_png) if os.path.exists(track_png) else image(os.path.join(SRC, f"{NAME}.bmp")))
for o in parts:
    is_track = any(s.material and s.material.name.endswith("_track") for s in o.material_slots)
    o.data.materials.clear()
    o.data.materials.append(track_mat if is_track else body_mat)

def set_paint(paint):
    bmp, png = body_name(paint)
    body_tex.image = image(os.path.join(SRC, bmp))
    nt = body_mat.node_tree
    for link in list(nt.links):
        if link.to_socket == body_bsdf.inputs["Alpha"]:
            nt.links.remove(link)
    if paint != "neutral_0" and not paint.endswith("_0"):
        body_alpha.image = image(os.path.join(WORK, png))
        body_alpha.image.colorspace_settings.name = "Non-Color"
        nt.links.new(body_alpha.outputs["Alpha"], body_bsdf.inputs["Alpha"])
    if os.path.exists(os.path.join(SRC, f"{NAME}_trackb.bmp")):
        track_tex.image = image(os.path.join(SRC, f"{NAME}_trackb.bmp" if paint == "burnt" else f"{NAME}_track.bmp"))

# ---- the ground, the sun, the sky
bpy.ops.mesh.primitive_plane_add(size=20000, location=(0, 0, 0))
ground = bpy.context.active_object
gm = bpy.data.materials.new("ground")
gm.use_nodes = True
gb = gm.node_tree.nodes.get("Principled BSDF")
gb.inputs["Base Color"].default_value = (0.20, 0.19, 0.17, 1)
gb.inputs["Roughness"].default_value = 0.95
ground.data.materials.append(gm)
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(50), math.radians(-12), math.radians(-35)))
sun = bpy.context.active_object
sun.data.energy = 3.2
sun.data.angle = math.radians(4)
world = bpy.data.worlds.new("sky")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
bg.inputs["Color"].default_value = (0.42, 0.45, 0.50, 1)
bg.inputs["Strength"].default_value = 0.9
scene.render.engine = "BLENDER_EEVEE"
try:
    scene.eevee.taa_render_samples = 32
except AttributeError:
    pass
scene.view_settings.view_transform = "Standard"
scene.render.resolution_x, scene.render.resolution_y = 1600, 1000

cam_data = bpy.data.cameras.new("cam")
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
cam_data.clip_start, cam_data.clip_end = 10, 40000

def look(at, frm):
    cam.location = frm
    cam.rotation_euler = (Vector(at) - Vector(frm)).to_track_quat("-Z", "Y").to_euler()

def shot(view, paint):
    set_paint(paint)
    target = (mid[0], mid[1], min(mid[2], 50))
    dist = span * 2.2
    if view in ("front34", "back"):
        cam_data.type = "PERSP"; cam_data.lens = 50
        a, e = math.radians(35 if view == "front34" else 215), math.radians(17)
        look(target, (target[0] + dist * math.cos(e) * math.cos(a), target[1] + dist * math.cos(e) * math.sin(a), target[2] + dist * math.sin(e)))
    elif view == "side":
        cam_data.type = "ORTHO"; cam_data.ortho_scale = span * 1.15
        cam.location = (mid[0], 4000, mid[2]); cam.rotation_euler = (math.radians(90), 0, math.radians(180))
    elif view == "top":
        cam_data.type = "ORTHO"; cam_data.ortho_scale = span * 1.15
        cam.location = (mid[0], mid[1], 4000); cam.rotation_euler = (0, 0, math.radians(90))
    scene.render.filepath = os.path.join(OUT, f"blender_{view}_{paint}.png")
    bpy.ops.render.render(write_still=True)
    print("wrote", scene.render.filepath)

for view, paint in SHOTS:
    shot(view, paint)
