import struct, math, sys
P="/home/claude/out/sky_sphere.mdl"
b=open(P,"rb").read()
def rd(fmt,off): return struct.unpack_from(fmt,b,off)
ok=True
def check(cond,msg):
    global ok
    print(("  OK  " if cond else " FAIL ")+msg); ok = ok and cond

ident,ver=rd("<2i",0)
name=b[8:72].split(b"\x00")[0].decode()
length=rd("<i",72)[0]
tag=struct.pack("<i",ident)
check(ident==0x54534449,"magic IDST present (tag=%r)"%tag)
check(ver==10,f"version == 10 (got {ver})")
check(length==len(b),f"header.length {length} == file size {len(b)}")
print(f"  ..  modelname='{name}'")

# header bbox
mn=rd("<3f",88); mx=rd("<3f",100); cmn=rd("<3f",112); cmx=rd("<3f",124)
print(f"  ..  hull min{tuple(mn)} max{tuple(mx)}")

numbones,boneidx=rd("<2i",140)
numseq,seqidx=rd("<2i",164)
numseqgrp,seqgrpidx=rd("<2i",172)
numtex,texidx,texdataidx=rd("<3i",180)
nskinref,nskinfam,skinidx=rd("<3i",192)
numbody,bodyidx=rd("<2i",204)
check(numbones==1,f"numbones==1 (got {numbones})")
check(numseq==1 and numtex==1 and numbody==1,
      f"counts seq/tex/body = {numseq}/{numtex}/{numbody}")

# ---- texture ----
tname=b[texidx:texidx+64].split(b"\x00")[0].decode()
tflags,tw,th,tdi=rd("<4i",texidx+64)
check(tw<=512 and th<=512,f"texture {tw}x{th} <= 512")
check((tw&(tw-1))==0 and (th&(th-1))==0,f"texture dims power-of-2 ({tw}x{th})")
check(tdi+tw*th+768<=len(b),"texture pixel+palette inside file bounds")
check(tflags & 0x1, f"FLATSHADE flag set (flags={tflags:#x})")
print(f"  ..  texture '{tname}' flags={tflags:#x}")

# ---- sequence -> anim ----
seqlabel=b[seqidx:seqidx+32].split(b"\x00")[0].decode()
numframes=rd("<i",seqidx+56)[0]
animidx=rd("<i",seqidx+124)[0]
check(numframes==1,f"sequence '{seqlabel}' numframes==1")
anim_off=rd("<6H",animidx)
check(all(o==0 for o in anim_off),"anim offsets all 0 (bind-pose, no anim data)")

# ---- bodypart -> model ----
nummodels,base,modelidx=rd("<3i",bodyidx+64)
check(nummodels==1,f"bodypart nummodels==1")
mtype,brad=rd("<if",modelidx+64)
nummesh,meshidx=rd("<2i",modelidx+72)
numverts,vinfoidx,vidx=rd("<3i",modelidx+80)
numnorms,ninfoidx,nidx=rd("<3i",modelidx+92)
check(nummesh==1,"model nummesh==1")
print(f"  ..  numverts={numverts} numnorms={numnorms} radius={brad}")

verts=[rd("<3f",vidx+12*i) for i in range(numverts)]
norms=[rd("<3f",nidx+12*i) for i in range(numnorms)]

# vertex radii
radii=[math.sqrt(x*x+y*y+z*z) for (x,y,z) in verts]
check(max(abs(r-1024.0) for r in radii)<1e-2,
      f"all verts on r=1024 (min {min(radii):.3f} max {max(radii):.3f})")

# per-vertex normals point inward (dot(normal, -p_hat) ~ 1)
worst=2.0
for (x,y,z),(nx,ny,nz) in zip(verts,norms):
    L=math.sqrt(x*x+y*y+z*z) or 1
    d = (nx*-x+ny*-y+nz*-z)/L          # dot(normal, inward unit)
    worst=min(worst,d)
check(worst>0.999,f"per-vertex normals inward (min dot={worst:.4f})")

# ---- mesh -> tricmds ----
numtris,triidx,skinref,mnn,mni=rd("<5i",meshidx)
check(skinref==0 and skinref<nskinref,"mesh.skinref valid")
# skin family table maps skinref col -> texture id
skin_tex=rd("<h",skinidx+2*skinref)[0]
check(0<=skin_tex<numtex,f"skin maps to texture {skin_tex}")

# walk tricmd stream, rebuild triangles, validate indices + winding
o=triidx; tri_count=0; bad_idx=0; bad_st=0; outward=0
def sub(a,c): return (a[0]-c[0],a[1]-c[1],a[2]-c[2])
def cross(a,c): return (a[1]*c[2]-a[2]*c[1],a[2]*c[0]-a[0]*c[2],a[0]*c[1]-a[1]*c[0])
def dot(a,c): return a[0]*c[0]+a[1]*c[1]+a[2]*c[2]
while True:
    n=rd("<h",o)[0]; o+=2
    if n==0: break
    fan = n<0; cnt=abs(n)
    strip=[]
    for k in range(cnt):
        vi,ni,s,t=rd("<4h",o); o+=8
        if not(0<=vi<numverts and 0<=ni<numnorms): bad_idx+=1
        if not(0<=s<=tw and 0<=t<=th): bad_st+=1
        strip.append((vi,ni))
    # expand strip/fan into triangles, check inward facing
    for k in range(cnt-2):
        if fan: a,c,d=strip[0],strip[k+1],strip[k+2]
        else:
            if k%2==0: a,c,d=strip[k],strip[k+1],strip[k+2]
            else:      a,c,d=strip[k+1],strip[k],strip[k+2]
        P,Q,Rr=verts[a[0]],verts[c[0]],verts[d[0]]
        N=cross(sub(Q,P),sub(Rr,P))
        cen=((P[0]+Q[0]+Rr[0])/3,(P[1]+Q[1]+Rr[1])/3,(P[2]+Q[2]+Rr[2])/3)
        if dot(N,(-cen[0],-cen[1],-cen[2]))<0: outward+=1
        tri_count+=1
check(tri_count==numtris,f"tricmd triangles {tri_count} == mesh.numtris {numtris}")
check(bad_idx==0,f"all tricmd vert/normal indices in range (bad={bad_idx})")
check(bad_st==0,f"all tricmd s/t in [0,texdim] (bad={bad_st})")
check(outward==0,f"ALL triangles face INWARD (outward-facing={outward})")

print("\n"+("ALL CHECKS PASSED" if ok else "*** VERIFICATION FAILED ***"))
sys.exit(0 if ok else 1)
