# Smart Link floor model: the generated GLB (not in git, 5 MB) decimated to 420 triangles with a 256x256 diffuse bake, then
#   blender -b -P smartlink_bake.py ; smak import smartlink_lo.obj -o w_smartlink.mdl --fit 8 --origin base --texture bake.png
# (paths inside are the work folder C:/tmp/SW4)
import bpy, bmesh, sys
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath="C:/tmp/SWART/smartlink.glb")
hi = [o for o in bpy.data.objects if o.type=='MESH'][0]
bpy.context.view_layer.objects.active = hi
lo = hi.copy(); lo.data = hi.data.copy(); lo.name="lo"
bpy.context.collection.objects.link(lo)
lo.data.materials.clear()
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active = lo; lo.select_set(True)
# weld, then decimate
bm = bmesh.new(); bm.from_mesh(lo.data)
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5); bm.to_mesh(lo.data); bm.free()
mod = lo.modifiers.new("d","DECIMATE"); mod.ratio = 420/len(lo.data.polygons)
bpy.ops.object.modifier_apply(modifier="d")
tm = lo.modifiers.new("t","TRIANGULATE"); bpy.ops.object.modifier_apply(modifier="t")
print("tris", len(lo.data.polygons))
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=1.1, island_margin=0.01); bpy.ops.object.mode_set(mode='OBJECT')
img = bpy.data.images.new("bake", 256, 256)
mat = bpy.data.materials.new("m"); mat.use_nodes=True
n = mat.node_tree.nodes.new("ShaderNodeTexImage"); n.image = img; mat.node_tree.nodes.active = n
lo.data.materials.append(mat)
sc = bpy.context.scene; sc.render.engine='CYCLES'; sc.cycles.samples=1; sc.cycles.device='CPU'
sc.render.bake.use_pass_direct=False; sc.render.bake.use_pass_indirect=False; sc.render.bake.margin=6
sc.render.bake.use_selected_to_active=True; sc.render.bake.cage_extrusion=0.05
bpy.ops.object.select_all(action='DESELECT'); hi.select_set(True); lo.select_set(True); bpy.context.view_layer.objects.active = lo
bpy.ops.object.bake(type='DIFFUSE')
img.filepath_raw="C:/tmp/SW4/model/bake.png"; img.file_format='PNG'; img.save()
bpy.ops.object.select_all(action='DESELECT'); lo.select_set(True)
bpy.ops.wm.obj_export(filepath="C:/tmp/SW4/model/smartlink_lo.obj", export_selected_objects=True, export_materials=False)
