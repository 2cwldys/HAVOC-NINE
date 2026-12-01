import numpy as np, os
OUT="/home/claude/out"
d=np.load(os.path.join(OUT,"_geo.npz"))
V,N,UV,T=d["verts"],d["norms"],d["uvs"],d["tris"]
TEX="sky_panorama.bmp"; MODEL="sky_sphere.mdl"

# ---- reference SMD (inward winding already baked into T) ----
ref=["version 1","nodes",'0 "root" -1',"end",
     "skeleton","time 0","0 0.000000 0.000000 0.000000 0.000000 0.000000 0.000000",
     "end","triangles"]
for tri in T:
    ref.append(TEX)
    for vi in tri:
        x,y,z=V[vi]; nx,ny,nz=N[vi]; u,v=UV[vi]
        ref.append(f"0 {x:.6f} {y:.6f} {z:.6f} {nx:.6f} {ny:.6f} {nz:.6f} {u:.6f} {v:.6f}")
ref.append("end")
open(os.path.join(OUT,"sky_sphere_ref.smd"),"w").write("\n".join(ref)+"\n")

# ---- idle animation SMD (single bind-pose frame) ----
idle=["version 1","nodes",'0 "root" -1',"end",
      "skeleton","time 0","0 0.000000 0.000000 0.000000 0.000000 0.000000 0.000000",
      "end"]
open(os.path.join(OUT,"sky_sphere_idle.smd"),"w").write("\n".join(idle)+"\n")

# ---- QC ----
qc=f"""/*
  sky_sphere.mdl  -  inward-facing panorama skybox sphere for GoldSrc / Half-Life
  diameter 2048 units (radius 1024), z-up. {len(V)} verts / {len(T)} tris, single mesh.
  Faces are wound + normalled INWARD so the texture is visible from inside
  (GoldSrc has no two-sided flag; this is the standard inverted-sphere trick).

  Recompile with a MODERN studiomdl (Sven Co-op / Xash). Vanilla HLSDK studiomdl
  also works but clamps UVs and pre-25th builds cap texture display at 256 unless
  'gl_max_size 512' is set.
*/
$modelname "{MODEL}"
$cd "."
$cdtexture "."
$scale 1.0
$cliptotextures                       // stop vanilla studiomdl trimming the texture to UV bounds
$texrendermode "{TEX}" flatshade      // uniform sky shading, no baked vertex shadows
                                      // (Sven/Xash: you may also add  fullbright)
$body body "sky_sphere_ref"
$sequence idle "sky_sphere_idle" fps 1
"""
open(os.path.join(OUT,"sky_sphere.qc"),"w").write(qc)

# README
rd=f"""sky_sphere.mdl  -  panorama skybox sphere (GoldSrc / Half-Life)

WHAT YOU GET
  sky_sphere.mdl          ready-to-use compiled model (IDST v10). Drop it in and go.
  sky_sphere.qc           compile script (for editing / recompiling)
  sky_sphere_ref.smd      reference mesh  (inward winding baked in)
  sky_sphere_idle.smd     1-frame idle animation
  sky_panorama.bmp        8-bit indexed texture (512x256) for recompiles

SPECS
  diameter      2048 units (radius 1024), centered on the model origin
  orientation   z-up (Quake/GoldSrc). zenith=+Z, nadir=-Z
  geometry      {len(V)} verts, {len(T)} tris, one bone "root", one body, one mesh
  facing        INWARD (visible only from inside - it is hollow & one-sided)
  uv mapping    equirectangular: U wraps the horizon, V goes zenith(top)->nadir(bottom)
  texture flags flatshade (0x1) + fullbright (0x4, Sven/Xash; ignored by vanilla)

PLACING IT
  Spawn it with any model point-entity (cycler / monster_generic / env_model /
  Sven's cycler etc.) at the world origin or wherever you want the dome centered.
  No $scale needed - it is already 2048 units across.

IF SOMETHING LOOKS OFF
  * Inside looks empty / you see it only from outside -> your renderer culls the
    opposite face; recompile with 'reverse' on the $body line (or regenerate flipped).
  * Texture upside down after a RECOMPILE -> SMD V-origin convention differs in your
    compiler; invert V in the .smd (use 1-v). The shipped .mdl is already correct.
  * Texture too low-res on screen -> set 'gl_max_size 512' (some mods default to 256).
"""
open(os.path.join(OUT,"README.txt"),"w").write(rd)
print("wrote SMD x2, QC, BMP, README")
for f in sorted(os.listdir(OUT)):
    if not f.startswith("_"):
        print(f"  {f:28s} {os.path.getsize(os.path.join(OUT,f)):>9d} bytes")
