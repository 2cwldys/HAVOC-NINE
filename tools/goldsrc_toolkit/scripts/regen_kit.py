import numpy as np, os
OUT="/mnt/user-data/outputs"
d=np.load("/home/claude/out/_geo.npz")
verts=d["verts"]; norms=d["norms"]; uvs=d["uvs"]; tris=d["tris"]; eul=d["eul"]
TEXNAME="sky_panorama.bmp"

# ---- reference mesh SMD (outward winding+normals already baked in tris/norms) ----
ref=["version 1","nodes",'0 "root" -1',"end","skeleton","time 0",
     "0 0.000000 0.000000 0.000000 0.000000 0.000000 0.000000","end","triangles"]
for (a,b,c) in tris:
    ref.append(TEXNAME)
    for vi in (a,b,c):
        x,y,z=verts[vi]; nx,ny,nz=norms[vi]; u,v=uvs[vi]
        ref.append(f"0 {x:.6f} {y:.6f} {z:.6f} {nx:.6f} {ny:.6f} {nz:.6f} {u:.6f} {v:.6f}")
ref.append("end")
open(os.path.join(OUT,"sky_sphere_ref.smd"),"w").write("\n".join(ref)+"\n")

# ---- animated idle SMD: root bone rotates (per-frame euler = eul[f]) ----
idle=["version 1","nodes",'0 "root" -1',"end","skeleton"]
for f in range(len(eul)):
    r,p,y=eul[f]
    idle.append(f"time {f}")
    idle.append(f"0 0.000000 0.000000 0.000000 {r:.6f} {p:.6f} {y:.6f}")
idle.append("end")
open(os.path.join(OUT,"sky_sphere_idle.smd"),"w").write("\n".join(idle)+"\n")

# ---- QC ----
qc=f'''/*
  sky_sphere.mdl  -  cloud sphere for GoldSrc / Half-Life (Sven Co-op compatible)
  radius 2027.52 units (4055-unit diameter, = 99% of the previous 4096 sphere), z-up.
  {len(verts)} verts / {len(tris)} tris. Faces OUTWARD (visible from outside).
  UVs use CUBE projection (inflated cube); one copy of the texture per cube face (6 total).
  The texture is made seamlessly tileable, so the repeats have no edge seams.
  Idle = slow full rotation about a fixed random axis ({len(eul)} frames), looped.

  Recompile with a MODERN studiomdl (Sven Co-op / Xash). The .mdl is authoritative;
  if a recompile shows the texture V-flipped, invert the V column in the ref SMD.
*/
$modelname "sky_sphere.mdl"
$cd "."
$cdtexture "."
$scale 1.0
$cliptotextures
$texrendermode "{TEXNAME}" flatshade
$body body "sky_sphere_ref"
$sequence idle "sky_sphere_idle" fps 4 loop
'''
open(os.path.join(OUT,"sky_sphere.qc"),"w").write(qc)
print("regenerated ref SMD, idle SMD ("+str(len(eul))+" frames), QC")
print("ref tris:",len(tris)," idle frames:",len(eul))
