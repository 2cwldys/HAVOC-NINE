import numpy as np, struct, pickle
from PIL import Image
MAP="/home/claude/map"
faces=pickle.load(open(f"{MAP}/faces.pkl","rb"))

def wad_avg(path):
    d=open(path,'rb').read(); _,n,off=struct.unpack_from('<4sii',d,0); cols={}
    for i in range(n):
        o=off+i*32; fp=struct.unpack_from('<i',d,o)[0]
        nm=d[o+16:o+32].split(b'\x00')[0].decode('ascii','replace')
        w,h=struct.unpack_from('<II',d,fp+16); m0=struct.unpack_from('<I',d,fp+24)[0]
        idx=np.frombuffer(d,np.uint8,w*h,fp+m0)
        paloff=fp+m0+w*h+(w//2)*(h//2)+(w//4)*(h//4)+(w//8)*(h//8)+2
        pal=np.frombuffer(d,np.uint8,768,paloff).reshape(256,3)
        cols[nm.lower()]=pal[idx].mean(0)
    return cols
COL=wad_avg(f"{MAP}/yardhouse.wad"); COL['sky']=np.array([140,172,214.])

W,H=1000,640; aspect=W/H
eye=np.array([-540.,-500.,260.]); target=np.array([275.,5.,90.]); up=np.array([0,0,1.])
fwd=target-eye; fwd/=np.linalg.norm(fwd)
right=np.cross(fwd,up); right/=np.linalg.norm(right); tup=np.cross(right,fwd)
fov=np.radians(60); tanf=np.tan(fov/2); near=4.0
sun=np.array([np.cos(np.radians(50))*np.cos(np.radians(-40)),
              np.sin(np.radians(50))*np.cos(np.radians(-40)),
              np.sin(np.radians(-40))]); sun/=np.linalg.norm(sun)

img=np.zeros((H,W,3),np.float32)
for y in range(H):
    t=y/H; img[y,:]=np.array([150,182,220])*(1-t)+np.array([205,216,230])*t
zbuf=np.full((H,W),1e18,np.float32)

def to_cam(P):
    rel=P-eye; return np.array([rel@right, rel@tup, rel@fwd])
def clip_near(poly):
    out=[]; n=len(poly)
    for i in range(n):
        a=poly[i]; b=poly[(i+1)%n]; ina=a[2]>=near; inb=b[2]>=near
        if ina: out.append(a)
        if ina!=inb:
            t=(near-a[2])/(b[2]-a[2]); out.append(a+(b-a)*t)
    return out
def proj(c):
    return ((c[0]/(c[2]*tanf*aspect)*0.5+0.5)*W, (0.5-c[1]/(c[2]*tanf)*0.5)*H, c[2])
def tri(s0,s1,s2,col):
    (x0,y0,z0),(x1,y1,z1),(x2,y2,z2)=s0,s1,s2
    minx=max(int(min(x0,x1,x2)),0); maxx=min(int(max(x0,x1,x2))+1,W)
    miny=max(int(min(y0,y1,y2)),0); maxy=min(int(max(y0,y1,y2))+1,H)
    if minx>=maxx or miny>=maxy: return
    den=(y1-y2)*(x0-x2)+(x2-x1)*(y0-y2)
    if abs(den)<1e-9: return
    ys,xs=np.mgrid[miny:maxy,minx:maxx]; xs=xs+0.5; ys=ys+0.5
    a=((y1-y2)*(xs-x2)+(x2-x1)*(ys-y2))/den
    b=((y2-y0)*(xs-x2)+(x0-x2)*(ys-y2))/den; c=1-a-b
    m=(a>=0)&(b>=0)&(c>=0)
    if not m.any(): return
    z=a*z0+b*z1+c*z2; sub=zbuf[miny:maxy,minx:maxx]
    cl=m&(z<sub); sub[cl]=z[cl]; img[miny:maxy,minx:maxx][cl]=col

draw=[]
for poly,tex,cen,us,vs in faces:
    P=np.array(poly); cen=np.array(cen)
    nrm=np.cross(P[1]-P[0],P[2]-P[0])
    if np.dot(nrm,cen-P[0])>0: nrm=-nrm
    L=np.linalg.norm(nrm)
    if L<1e-6: continue
    nrm/=L
    if np.dot(nrm,P.mean(0)-eye)>0: continue
    base=COL.get(tex.lower(),np.array([180,180,180.]))
    if tex.lower()=='sky': col=base
    else: col=np.clip(base*(0.30+0.70*max(0.0,np.dot(nrm,-sun))),0,255)
    draw.append((np.dot(P.mean(0)-eye,fwd),P,col))

for dep,P,col in sorted(draw,key=lambda t:-t[0]):
    cam=[to_cam(p) for p in P]; cc=clip_near(cam)
    if len(cc)<3: continue
    s=[proj(c) for c in cc]
    for k in range(1,len(s)-1): tri(s[0],s[k],s[k+1],col)

Image.fromarray(np.clip(img,0,255).astype(np.uint8),"RGB").save(f"{MAP}/preview.png")
print("rendered preview.png  (grass avg:",COL.get('grass'),")")
