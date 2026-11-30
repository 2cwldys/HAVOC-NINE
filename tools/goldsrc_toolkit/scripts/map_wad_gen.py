import struct, os, sys
import numpy as np
from PIL import Image

# usage: map_wad_gen.py [outdir]   (default: ./map)
OUT=os.path.abspath(sys.argv[1] if len(sys.argv)>1 else "map"); os.makedirs(OUT, exist_ok=True)
S=128
rng=np.random.default_rng(7)

def noise(scale=10, amp=18):
    n=rng.normal(0,1,(S//4,S//4))
    n=np.array(Image.fromarray(((n-n.min())/(np.ptp(n)+1e-9)*255).astype(np.uint8)).resize((S,S),Image.BILINEAR),float)
    return (n/255.0-0.5)*2*amp

def grass():
    base=np.zeros((S,S,3)); base[:]= (60,104,46)
    g=noise(amp=22)[...,None]*np.array([0.5,1.0,0.4])
    blades=(rng.random((S,S))<0.06)[...,None]*np.array([-18,-30,-14])
    return np.clip(base+g+blades,0,255).astype(np.uint8)

def brick():
    img=np.zeros((S,S,3)); img[:]=(168,162,152)  # mortar
    bw,bh=32,16
    for r,y in enumerate(range(0,S,bh)):
        off=(bw//2) if (r%2) else 0
        for x in range(-off,S,bw):
            x0,y0=x+2,y+2; x1,y1=x+bw-2,y+bh-2
            col=np.array((150,76,58))+rng.integers(-14,14,3)
            img[max(0,y0):max(0,y1), max(0,x0):max(0,x1)]=col
    img=np.clip(img+noise(amp=8)[...,None],0,255)
    return img.astype(np.uint8)

def wood():
    img=np.zeros((S,S,3)); img[:]=(132,94,54)
    for x in range(0,S,24):
        img[:,x:x+2]=(86,60,34)
    img=img+np.repeat(noise(amp=14)[:, :1],S,axis=1)[...,None]*np.array([1,0.8,0.6])
    img=img+rng.normal(0,5,(S,S,1))
    return np.clip(img,0,255).astype(np.uint8)

def roof():
    img=np.zeros((S,S,3)); img[:]=(96,66,60)
    rh=16
    for r,y in enumerate(range(0,S,rh)):
        off=8 if (r%2) else 0
        img[y:y+2,:]=(58,40,38)
        for x in range(-off,S,16):
            shade=rng.integers(-12,12)
            img[y+2:y+rh, max(0,x):x+15]+=shade
    return np.clip(img,0,255).astype(np.uint8)

def stone():
    img=np.zeros((S,S,3)); img[:]=(126,124,128)
    for y in range(0,S,16):
        for x in range(0,S,16):
            img[y:y+15,x:x+15]+=rng.integers(-20,20)
    img[::16,:]=(92,90,94); img[:,::16]=(92,90,94)
    return np.clip(img+noise(amp=6)[...,None],0,255).astype(np.uint8)

def glass():
    img=np.zeros((S,S,3)); img[:]=(150,192,212)
    xx,yy=np.meshgrid(np.arange(S),np.arange(S))
    img[...,0]+=((xx+yy)%32<3)*30; img[...,1]+=((xx+yy)%32<3)*20
    img[:3]=img[-3:]=img[:,:3]=img[:,-3:]=(110,150,170)
    return np.clip(img,0,255).astype(np.uint8)

def sky():
    img=np.zeros((S,S,3))
    for y in range(S):
        t=y/S; img[y]= (118+60*t,150+50*t,210+25*t)
    return np.clip(img,0,255).astype(np.uint8)

def nulltex():
    img=np.zeros((S,S,3)); img[:]=(40,40,48); return img.astype(np.uint8)

# NOTE: the sky texture MUST be lowercase "sky". The engine flags sky faces with a
# case-SENSITIVE strncmp(name, "sky", 3) (Xash mod_bmodel.c; GoldSrc does the same),
# while the compilers match it case-insensitively - so "SKY" compiles fine but is
# then drawn as an ordinary tiled wall texture instead of the skybox.
TEX={"GRASS":grass(),"BRICK":brick(),"WOOD":wood(),"ROOF":roof(),
     "STONE":stone(),"GLASS":glass(),"sky":sky(),"NULL":nulltex()}

def miptex(name,rgb):
    im=Image.fromarray(rgb,"RGB").quantize(colors=256,dither=Image.NONE)
    pal=im.getpalette()[:768]; pal=pal+[0]*(768-len(pal))
    W,H=im.size
    mips=[im.resize((W>>i,H>>i),Image.NEAREST).tobytes() for i in range(4)]
    nm=name.encode("ascii")[:15]; nm=nm+b"\x00"*(16-len(nm))
    offs=[]; o=40
    for m in mips: offs.append(o); o+=len(m)
    data=nm+struct.pack("<II",W,H)+struct.pack("<4I",*offs)+b"".join(mips)
    data+=struct.pack("<H",256)+bytes(pal)+b"\x00\x00"
    return data

# assemble WAD3
data=bytearray(b"WAD3"+struct.pack("<ii",len(TEX),0))
entries=[]
for name,rgb in TEX.items():
    mt=miptex(name,rgb); pos=len(data); data+=mt
    while len(data)%4: data+=b"\x00"
    entries.append((pos,len(mt),name))
dirofs=len(data)
for pos,size,name in entries:
    nm=name.encode("ascii")[:15]; nm=nm+b"\x00"*(16-len(nm))   # keep case (see "sky" note)
    data+=struct.pack("<iii",pos,size,size)+struct.pack("<BBH",0x43,0,0)+nm
data[8:12]=struct.pack("<i",dirofs)
open(os.path.join(OUT,"yardhouse.wad"),"wb").write(data)
print("wrote yardhouse.wad",len(data),"bytes,",len(TEX),"textures:",list(TEX))
# also save a preview sheet
sheet=Image.new("RGB",(S*len(TEX),S))
for i,(n,r) in enumerate(TEX.items()): sheet.paste(Image.fromarray(r,"RGB"),(i*S,0))
sheet.save(os.path.join(OUT,"wad_preview.png"))
