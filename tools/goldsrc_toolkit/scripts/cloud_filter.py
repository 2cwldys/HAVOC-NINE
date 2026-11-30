"""
cloud_filter.py  -  procedural seamless-cube cloud texture filter

The seam problem with cube-mapping a sphere is that a single flat 2D image, tiled
on 6 differently-oriented faces, never lines up at the edges. The fix here is to
not use a flat image at all: the cloud value is a function of 3D POSITION, sampled
from a domain-warped fractal-Brownian-motion (fBm) value-noise field at each
texel's real point on the sphere. Because the value depends only on position,
every shared face edge and corner gets identical values on both faces -> the
texture is continuous across all 6 sides with no seams, by construction.

generate_face_textures(...) returns 6 (H,W) uint8 index images + a shared palette.
Drop the same palette on all 6 so equal density -> equal colour at shared edges.
"""
import numpy as np

# ---- tunables ----
FREQ = 2.6     # cloud feature scale on the unit sphere
WARP = 0.55    # domain-warp strength (higher = wispier)
SEED = 1337

# 4 side faces share right=azimuth, up=+z so they wrap; caps are top/bottom.
FACES = [((0,1,0),(0,0,1),(1,0,0)), ((-1,0,0),(0,0,1),(0,1,0)),
         ((0,-1,0),(0,0,1),(-1,0,0)),((1,0,0),(0,0,1),(0,-1,0)),
         ((1,0,0),(0,1,0),(0,0,1)),  ((1,0,0),(0,-1,0),(0,0,-1))]

def _hash(ix, iy, iz, seed):
    h = (ix*374761393 + iy*668265263 + iz*1610612741 + seed*2147483647).astype(np.uint64)
    h = (h ^ (h >> np.uint64(13))) * np.uint64(1274126177)
    h = (h ^ (h >> np.uint64(16)))
    return (h & np.uint64(0xFFFFFF)).astype(np.float64) / float(0xFFFFFF)

def _vnoise(p, seed):                       # 3D value noise, smootherstep interp -> [0,1]
    pi = np.floor(p); pf = p - pi
    ix = pi[...,0].astype(np.int64); iy = pi[...,1].astype(np.int64); iz = pi[...,2].astype(np.int64)
    w = pf*pf*pf*(pf*(pf*6-15)+10)
    H = lambda dx,dy,dz: _hash(ix+dx, iy+dy, iz+dz, seed)
    c000,c100,c010,c110 = H(0,0,0),H(1,0,0),H(0,1,0),H(1,1,0)
    c001,c101,c011,c111 = H(0,0,1),H(1,0,1),H(0,1,1),H(1,1,1)
    wx,wy,wz = w[...,0],w[...,1],w[...,2]
    x00=c000+(c100-c000)*wx; x10=c010+(c110-c010)*wx
    x01=c001+(c101-c001)*wx; x11=c011+(c111-c011)*wx
    y0=x00+(x10-x00)*wy; y1=x01+(x11-x01)*wy
    return y0+(y1-y0)*wz

def _fbm(p, seed, octaves=6, lac=2.0, gain=0.5):
    f=1.0; a=0.5; s=0.0; n=0.0
    for o in range(octaves):
        s = s + a*_vnoise(p*f, seed+o*131); n += a; f*=lac; a*=gain
    return s/n

def cloud_density(dirs, freq=FREQ, warp=WARP, seed=SEED):
    """dirs: (...,3) unit vectors on the sphere -> cloud density in [0,1]."""
    p = dirs*freq
    wx=_fbm(p+np.array([5.2,1.3,2.7]), seed+11, 4)
    wy=_fbm(p+np.array([1.7,9.2,3.3]), seed+23, 4)
    wz=_fbm(p+np.array([8.3,2.8,4.1]), seed+37, 4)
    d = _fbm(p + warp*(np.stack([wx,wy,wz],axis=-1)-0.5), seed, 6)
    d = np.clip((d-0.28)/0.5, 0.0, 1.0)
    return d*d*(3-2*d)                       # smoothstep -> soft cloud edges

def cloud_palette():
    sky=np.array([46,55,68]); mid=np.array([120,134,150]); hi=np.array([206,214,222])
    pal=np.zeros((256,3))
    for i in range(256):
        t=i/255.0
        pal[i]= sky+(mid-sky)*(t/0.6) if t<0.6 else mid+(hi-mid)*((t-0.6)/0.4)
    return np.clip(pal,0,255).astype(np.uint8)

def _spherify(x,y,z):
    x2,y2,z2=x*x,y*y,z*z
    return (x*np.sqrt(np.clip(1-y2/2-z2/2+y2*z2/3,0,None)),
            y*np.sqrt(np.clip(1-z2/2-x2/2+z2*x2/3,0,None)),
            z*np.sqrt(np.clip(1-x2/2-y2/2+x2*y2/3,0,None)))

def generate_face_textures(size=256, **kw):
    """Returns (list of 6 (size,size) uint8 index arrays, palette (256,3) uint8).
    Face k matches the spherified-cube face k; shared edges are bit-identical."""
    pal = cloud_palette(); out=[]
    s=np.linspace(0,1,size); ss,tt=np.meshgrid(s,s)
    a=2*ss-1; b=2*tt-1
    for (Rv,Uv,Nv) in FACES:
        Rv=np.array(Rv,float); Uv=np.array(Uv,float); Nv=np.array(Nv,float)
        cx=Nv[0]+a*Rv[0]+b*Uv[0]; cy=Nv[1]+a*Rv[1]+b*Uv[1]; cz=Nv[2]+a*Rv[2]+b*Uv[2]
        sx,sy,sz=_spherify(cx,cy,cz); L=np.sqrt(sx*sx+sy*sy+sz*sz); L[L==0]=1
        dirs=np.stack([sx/L,sy/L,sz/L],axis=-1)
        out.append(np.clip(np.round(cloud_density(dirs,**kw)*255),0,255).astype(np.uint8))
    return out, pal

if __name__ == "__main__":
    from PIL import Image
    faces, pal = generate_face_textures(256)
    strip = Image.new("RGB",(256*6,256))
    for k,f in enumerate(faces):
        strip.paste(Image.fromarray(pal[f],"RGB"),(k*256,0))
    strip.save("cloud_faces.png")
    print("wrote cloud_faces.png  (6 seamless faces)")
