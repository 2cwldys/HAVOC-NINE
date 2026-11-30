import os, sys
# usage: map_gen.py [outdir]   (default: ./map; expects yardhouse.wad there)
OUT=os.path.abspath(sys.argv[1] if len(sys.argv)>1 else "map"); os.makedirs(OUT, exist_ok=True)
WAD=os.path.join(OUT,"yardhouse.wad")

def sub(a,b): return (a[0]-b[0],a[1]-b[1],a[2]-b[2])
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def dot(a,b): return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
def centroid(vs): n=len(vs); return (sum(v[0] for v in vs)/n,sum(v[1] for v in vs)/n,sum(v[2] for v in vs)/n)

def order_face(p0,p1,p2,cen):
    n=cross(sub(p0,p1),sub(p2,p1))
    if dot(n,sub(cen,p1))>0: p0,p2=p2,p0   # make normal point away from centroid (outward)
    return p0,p1,p2

def tex_axes(n):
    ax,ay,az=abs(n[0]),abs(n[1]),abs(n[2])
    if az>=ax and az>=ay: return (1,0,0),(0,-1,0)
    if ax>=ay:            return (0,1,0),(0,0,-1)
    return (1,0,0),(0,0,-1)

def P(p): return f"( {p[0]:.0f} {p[1]:.0f} {p[2]:.0f} )"
def faceline(p0,p1,p2,tex,scale=1.0):
    n=cross(sub(p0,p1),sub(p2,p1)); u,v=tex_axes(n)
    return (f"{P(p0)} {P(p1)} {P(p2)} {tex} "
            f"[ {u[0]} {u[1]} {u[2]} 0 ] [ {v[0]} {v[1]} {v[2]} 0 ] 0 {scale} {scale}")

def box(mn,mx,tex,faces_tex=None,scale=1.0):
    x0,y0,z0=mn; x1,y1,z1=mx; c=((x0+x1)/2,(y0+y1)/2,(z0+z1)/2)
    F={'top':((x0,y0,z1),(x1,y0,z1),(x1,y1,z1)),
       'bottom':((x0,y0,z0),(x1,y0,z0),(x1,y1,z0)),
       '+x':((x1,y0,z0),(x1,y1,z0),(x1,y1,z1)),
       '-x':((x0,y0,z0),(x0,y1,z0),(x0,y1,z1)),
       '+y':((x0,y1,z0),(x1,y1,z0),(x1,y1,z1)),
       '-y':((x0,y0,z0),(x1,y0,z0),(x1,y0,z1))}
    out=["{"]
    for k,pts in F.items():
        t=(faces_tex or {}).get(k,tex)
        p0,p1,p2=order_face(pts[0],pts[1],pts[2],c)
        out.append(faceline(p0,p1,p2,t,scale))
    out.append("}")
    return "\n".join(out)

def wedge(tri_xz,y0,y1,tex_by_face,scale=1.0):
    # triangular prism extruded along Y. tri_xz: [(x,z)*3]
    (ax,az),(bx,bz),(cx,cz)=tri_xz
    A0=(ax,y0,az);B0=(bx,y0,bz);C0=(cx,y0,cz)
    A1=(ax,y1,az);B1=(bx,y1,bz);C1=(cx,y1,cz)
    c=centroid([A0,B0,C0,A1,B1,C1])
    faces=[('endA',(A0,B0,C0)),('endB',(A1,B1,C1)),
           ('AB',(A0,B0,B1)),('BC',(B0,C0,C1)),('CA',(C0,A0,A1))]
    out=["{"]
    for k,pts in faces:
        t=tex_by_face.get(k,"ROOF")
        p0,p1,p2=order_face(pts[0],pts[1],pts[2],c)
        out.append(faceline(p0,p1,p2,t,scale))
    out.append("}")
    return "\n".join(out)

brushes=[]
# ---- outer sealed shell (thickness 32). floor=grass, walls+ceiling=sky ----
brushes+=[
 box((-1056,-1056,-32),(1056,1056,0),   "GRASS", scale=4.0),  # ground
 box((-1056,-1056,768),(1056,1056,800), "sky"),              # ceiling
 box((-1056,-1056,-32),(-1024,1056,800), "sky"),              # -X
 box(( 1024,-1056,-32),(1056,1056,800), "sky"),              # +X
 box((-1056,-1056,-32),(1056,-1024,800), "sky"),              # -Y
 box((-1056, 1024,-32),(1056,1056,800), "sky"),              # +Y
]
# ---- house: footprint x[108,492] y[-192,192], walls 16 thick, z[0,160] ----
B="BRICK"
brushes.append(box((124,-176,0),(476,176,4),"WOOD"))                 # interior wood floor
brushes.append(box((476,-192,0),(492,192,160),B))                    # back wall (+X)
# front wall (-X) split for door y[-32,32] z[0,112]
brushes+=[ box((108,-192,0),(124,-32,160),B),
           box((108, 32,0),(124,192,160),B),
           box((108,-32,112),(124,32,160),B) ]
# side wall -Y y[-192,-176], window x[220,300] z[64,112]
brushes+=[ box((108,-192,0),(492,-176,64),B),
           box((108,-192,112),(492,-176,160),B),
           box((108,-192,64),(220,-176,112),B),
           box((300,-192,64),(492,-176,112),B),
           box((220,-191,64),(300,-177,112),"GLASS") ]
# side wall +Y y[176,192], window x[220,300] z[64,112]
brushes+=[ box((108,176,0),(492,192,64),B),
           box((108,176,112),(492,192,160),B),
           box((108,176,64),(220,192,112),B),
           box((300,176,64),(492,192,112),B),
           box((220,177,64),(300,191,112),"GLASS") ]
# gabled roof: ridge x=300 z=224, eave z=160, over x[108,492], y[-192,192]
rooftex={'CA':"ROOF",'AB':"ROOF",'BC':"ROOF",'endA':B,'endB':B}
brushes.append(wedge([(108,160),(300,160),(300,224)],-192,192,rooftex,scale=2.0)) # west half
brushes.append(wedge([(492,160),(300,160),(300,224)],-192,192,rooftex,scale=2.0)) # east half
# ---- yard detail ----
brushes.append(box((-120,-40,0),(108,40,2),"STONE",scale=2.0))      # path to door
# bushes flank the door OUTSIDE the front wall (front wall face is x=108; the
# old x[150,186] placement put them inside the house footprint)
brushes.append(box((64,-92,0),(100,-56,42),"GRASS"))               # bush
brushes.append(box((64, 56,0),(100, 92,42),"GRASS"))               # bush

# ---- build the .map text ----
parts=[]
ws=['{','"classname" "worldspawn"','"mapversion" "220"',
    f'"wad" "{WAD}"','"skyname" "yardsky"','"MaxRange" "4096"']
ws+=brushes
ws.append('}')
parts.append("\n".join(ws))

def ent(d):
    s=['{']
    for k,v in d.items(): s.append(f'"{k}" "{v}"')
    s.append('}'); return "\n".join(s)

parts.append(ent({"classname":"info_player_start","origin":"-400 0 40","angles":"0 0 0"}))
parts.append(ent({"classname":"light_environment","origin":"0 0 500",
                  "_light":"255 248 224 250","angles":"0 315 0","pitch":"-50"}))
parts.append(ent({"classname":"light","origin":"300 0 120","_light":"255 228 196 220"}))
parts.append(ent({"classname":"light","origin":"-200 0 200","_light":"235 240 255 120"}))
parts.append(ent({"classname":"info_target","targetname":"camtgt","origin":"300 0 96"}))
parts.append(ent({"classname":"trigger_camera","origin":"-260 -470 340","target":"camtgt"}))

open(os.path.join(OUT,"yardhouse.map"),"w").write("\n".join(parts)+"\n")
print("wrote yardhouse.map  |  worldspawn brushes:",len(brushes))
