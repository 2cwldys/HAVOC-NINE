# Blender's pictures of the tank: the exported .obj with the very 8-bit BMPs SMAK made for the game (../source).
#
#   blender --background --factory-startup --python tank_render.py -- [--previews <folder>] [--engine eevee|workbench|cycles]
#
#   blender_front34_<skin>.png   the front three-quarter in each skin (neutral, msr, ins, burnt)
#   blender_side.png, blender_back.png, blender_top.png    the neutral skin from the side (left), the back three-quarter, above
# Lit by a sun and a grey sky on a concrete-grey ground, at the game's scale (the camera's numbers are in units).
import bpy, math, os, sys
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
def opt(name, default):
    return args[args.index(name) + 1] if name in args else default
SRC = os.path.abspath(os.path.join(HERE, "..", "source"))
OUT = os.path.abspath(opt("--previews", os.path.join(HERE, "..", "work", "previews")))
ENGINE = opt("--engine", "eevee")
os.makedirs(OUT, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
bpy.ops.wm.obj_import(filepath=os.path.join(SRC, "st_tank.obj"), forward_axis="Y", up_axis="Z")
tank = [o for o in scene.objects if o.type == "MESH"]

# ---- materials: the BMP as the colour, rough paint; images swapped per skin
def image(name):
    img = bpy.data.images.get(name) or bpy.data.images.load(os.path.join(SRC, name))
    img.name = name
    return img
def material(name, img):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    tex.interpolation = "Linear"
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.82
    for key in ("Specular IOR Level", "Specular"):
        if key in bsdf.inputs:
            bsdf.inputs[key].default_value = 0.25
    return m, tex
body_mat, body_tex = material("tank_body", image("st_tank.bmp"))
track_mat, track_tex = material("tank_track", image("st_tank_track.bmp"))
for o in tank:
    is_track = any(s.material and "track" in s.material.name for s in o.material_slots)
    o.data.materials.clear()
    o.data.materials.append(track_mat if is_track else body_mat)

# ---- the ground, the sun, the sky
bpy.ops.mesh.primitive_plane_add(size=4000, location=(0, 0, 0))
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

if ENGINE == "workbench":
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.color_type = "TEXTURE"
    scene.display.shading.light = "STUDIO"
elif ENGINE == "cycles":
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 48
    scene.cycles.device = "CPU"
else:
    scene.render.engine = "BLENDER_EEVEE"
    try:
        scene.eevee.taa_render_samples = 32
        scene.eevee.use_shadows = True
    except AttributeError:
        pass
scene.view_settings.view_transform = "Standard"
scene.render.resolution_x, scene.render.resolution_y = 1600, 1000
scene.render.film_transparent = False

cam_data = bpy.data.cameras.new("cam")
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
cam_data.clip_start, cam_data.clip_end = 10, 20000

def look(at, frm):
    d = Vector(at) - Vector(frm)
    cam.location = frm
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()

def shot(name, view):
    target = (20, 0, 50)
    if view == "front34":
        cam_data.type = "PERSP"; cam_data.lens = 50
        a, e, dist = math.radians(35), math.radians(17), 860
        look(target, (target[0] + dist * math.cos(e) * math.cos(a), dist * math.cos(e) * math.sin(a), target[2] + dist * math.sin(e)))
    elif view == "back":
        cam_data.type = "PERSP"; cam_data.lens = 50
        a, e, dist = math.radians(215), math.radians(18), 860
        look(target, (target[0] + dist * math.cos(e) * math.cos(a), dist * math.cos(e) * math.sin(a), target[2] + dist * math.sin(e)))
    elif view == "side":
        cam_data.type = "ORTHO"; cam_data.ortho_scale = 450
        cam.location = (25, 2000, 70); cam.rotation_euler = (math.radians(90), 0, math.radians(180))
    elif view == "top":
        cam_data.type = "ORTHO"; cam_data.ortho_scale = 450
        cam.location = (25, 0, 2000); cam.rotation_euler = (0, 0, math.radians(90))
    scene.render.filepath = os.path.join(OUT, name)
    bpy.ops.render.render(write_still=True)
    print("wrote", scene.render.filepath)

for skin in ("neutral", "msr", "ins", "burnt"):
    body_tex.image = image("st_tank.bmp" if skin == "neutral" else f"st_tank_{skin}.bmp")
    track_tex.image = image("st_tank_trackb.bmp" if skin == "burnt" else "st_tank_track.bmp")
    shot(f"blender_front34_{skin}.png", "front34")
body_tex.image = image("st_tank.bmp"); track_tex.image = image("st_tank_track.bmp")
for view in ("side", "back", "top"):
    shot(f"blender_{view}.png", view)
