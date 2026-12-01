import os, struct
import numpy as np

OUT="/home/claude/map/gfx/env"; os.makedirs(OUT, exist_ok=True)
SKYNAME="yardsky"; SZ=256
SEED=2025

# ---- 3D value-noise fBm (same family as the cloud filter) ----
def _hash(ix,iy,iz,s):
    h=(ix*374761393+iy*668265263+iz*1610612741+s*2147483647).astype(np.uint64)
    h=(h^(h>>np.uint64(13)))*np.uint64(1274126177); h=h^(h>>np.uint64(16))
    return (h&np.uint64(0xFFFFFF)).astype(np.float64)/float(0xFFFFFF)
def vnoise(p,s):
    pi=np.floor(p); pf=p-pi
    ix=pi[...,0].astype(np.int64);iy=pi[...,1].astype(np.int64);iz=pi[...,2].astype(np.int64)
    w=pf*pf*pf*(pf*(pf*6-15)+10); H=lambda dx,dy,dz:_hash(ix+dx,iy+dy,iz+dz,s)
    c000,c100,c010,c110=H(0,0,0),H(1,0,0),H(0,1,0),H(1,1,0)
    c001,c101,c011,c111=H(0,0,1),H(1,0,1),H(0,1,1),H(1,1,1)
    wx,wy,wz=w[...,0],w[...,1],w[...,2]
    x00=c000+(c100-c000)*wx;x10=c010+(c110-c010)*wx;x01=c001+(c101-c001)*wx;x11=c011+(c111-c011)*wx
    return (x00+(x10-x00)*wy)+((x01+(x11-x01)*wy)-(x00+(x10-x00)*wy))*wz
def fbm(p,s,oct=6):
    f=1.0;a=0.5;acc=0.0;nrm=0.0
    for o in range(oct): acc+=a*vnoise(p*f,s+o*131); nrm+=a; f*=2.0; a*=0.5
    return acc/nrm

def sky(d):
    x,y,z=d[...,0],d[...,1],d[...,2]; elev=z
    horizon=np.array([198,210,224])/255.0; zenith=np.array([52,96,168])/255.0
    tg=np.clip(elev/0.7,0,1); tg=tg*tg*(3-2*tg)
    col=horizon*(1-tg[...,None])+zenith*tg[...,None]
    p=d*2.2
    wx=fbm(p+np.array([4.2,1.3,7.7]),SEED+11,4)
    wy=fbm(p+np.array([9.1,2.8,1.3]),SEED+23,4)
    wz=fbm(p+np.array([3.3,8.8,5.1]),SEED+37,4)
    dd=fbm(p+0.6*(np.stack([wx,wy,wz],-1)-0.5),SEED,6)
    cloud=np.clip((dd-0.46)/0.32,0,1); cloud=cloud*cloud*(3-2*cloud)
    cloud*=np.clip((elev+0.02)/0.16,0,1)
    cc=np.array([246,249,252])/255.0
    col=col*(1-cloud[...,None])+cc*cloud[...,None]
    haze=np.clip(1-np.abs(elev)/0.10,0,1)*0.18
    col=col*(1-haze[...,None])+(np.array([228,234,240])/255.0)*haze[...,None]
    below=np.clip(-elev/0.5,0,1)
    col=col*(1-below[...,None])+(np.array([86,92,98])/255.0)*below[...,None]
    sd=np.array([-0.55,0.45,0.45]); sd/=np.linalg.norm(sd)
    ca=np.clip(x*sd[0]+y*sd[1]+z*sd[2],-1,1)
    glow=np.clip((ca-0.86)/0.14,0,1)**2; disk=np.clip((ca-0.994)/0.006,0,1)
    col=col+glow[...,None]*(np.array([70,62,44])/255.0)+disk[...,None]*(np.array([255,250,232])/255.0)
    return np.clip(col,0,1)

# engine tables (from xash3d-fwgs ref/gl/gl_warp.c)
st_to_vec=[[3,-1,2],[-3,1,2],[1,3,2],[-1,-3,2],[-2,-1,3],[2,-1,-3]]
SUF_AXIS={'rt':0,'lf':1,'bk':2,'ft':3,'up':4,'dn':5}   # texorder-resolved

def face_dirs(axis):
    u=np.linspace(0,1,SZ); v=np.linspace(0,1,SZ); uu,vv=np.meshgrid(u,v)
    s=2*uu-1; t=1-2*vv; b=np.stack([s,t,np.ones_like(s)],-1)
    out=np.zeros_like(b); stv=st_to_vec[axis]
    for j in range(3):
        k=stv[j]; out[...,j]= -b[...,-k-1] if k<0 else b[...,k-1]
    n=np.linalg.norm(out,axis=-1,keepdims=True); n[n==0]=1
    return out/n

def write_tga(path,rgb):  # 24-bit uncompressed, top-left origin, BGR
    H,W,_=rgb.shape
    hdr=struct.pack("<BBBHHBHHHHBB",0,0,2,0,0,0,0,0,W,H,24,0x20)
    bgr=rgb[...,::-1].tobytes()
    open(path,"wb").write(hdr+bgr)

faces={}
for suf,ax in SUF_AXIS.items():
    rgb=np.clip(np.round(sky(face_dirs(ax))*255),0,255).astype(np.uint8)
    faces[suf]=rgb
    write_tga(os.path.join(OUT,f"{SKYNAME}{suf}.tga"),rgb)
print("wrote skybox:",", ".join(f"{SKYNAME}{s}.tga" for s in SUF_AXIS),"in",OUT)

# preview cross (lf ft rt bk / up / dn)
from PIL import Image
def cell(s): return Image.fromarray(faces[s],"RGB")
cross=Image.new("RGB",(SZ*4,SZ*3),(20,20,24))
cross.paste(cell('up'),(SZ*1,0))
cross.paste(cell('lf'),(0,SZ)); cross.paste(cell('ft'),(SZ,SZ)); cross.paste(cell('rt'),(SZ*2,SZ)); cross.paste(cell('bk'),(SZ*3,SZ))
cross.paste(cell('dn'),(SZ*1,SZ*2))
cross.save("/home/claude/map/skybox_preview.png")
print("preview -> skybox_preview.png")
