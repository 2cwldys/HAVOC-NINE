"""python make_night_skies.py FOLDER [size] : two night skies that maps name and nobody ships, painted from noise: neb1 (a nebula) and aurora (northern lights)."""
import sys,os
import numpy as np
from PIL import Image
OUT=sys.argv[1]; N=int(sys.argv[2]) if len(sys.argv)>2 else 512
# which axis each side looks along, as the engine lays them (checked against skies whose sides join)
V=dict(rt=(3,-1,2),lf=(-3,1,2),bk=(1,3,2),ft=(-1,-3,2),up=(-2,-1,3),dn=(2,-1,-3))
def dirs(k,n):
    c=(np.arange(n)+.5)/n*2-1; s,t=np.meshgrid(c,-c); b=(s,t,np.ones_like(s))
    v=np.stack([(-b[-i-1] if i<0 else b[i-1]) for i in V[k]],-1); return v/np.linalg.norm(v,axis=-1,keepdims=True)
def noise(p,seed):
    """smooth noise at points in space, -1..1: because it lives in space, the six sides join by themselves"""
    G=np.random.default_rng(seed).uniform(-1,1,(64,64,64)); q=np.floor(p).astype(int); f=p-q; f=f*f*f*(f*(f*6-15)+10); r=0
    for i in (0,1):
        for j in (0,1):
            for k in (0,1):
                r=r+G[(q[...,0]+i)&63,(q[...,1]+j)&63,(q[...,2]+k)&63]*(f[...,0] if i else 1-f[...,0])*(f[...,1] if j else 1-f[...,1])*(f[...,2] if k else 1-f[...,2])
    return r
def fbm(p,seed,o=6,g=.55): return sum(noise(p*2.03**i+i*7.1,seed+i)*g**i for i in range(o))
def ramp(x,*st):
    xs=[s[0] for s in st]; return np.stack([np.interp(x,xs,[s[1][c] for s in st]) for c in range(3)],-1)
def stars(v,seed,n,big):
    r=np.random.default_rng(seed); d=r.normal(size=(n,3)); d/=np.linalg.norm(d,axis=1,keepdims=True); mag=r.pareto(1.9,n)*24+14; tint=r.uniform(-1,1,n); out=np.zeros(v.shape); px=2/N
    ax=v[N//2,N//2]; m=np.nonzero(d@ax>.55)[0]
    iu=v[N//2,-1]-v[N//2,0]; iv=v[-1,N//2]-v[0,N//2]; iu/=np.linalg.norm(iu); iv/=np.linalg.norm(iv)
    for i in m:
        z=d[i]@ax; x=(d[i]@iu/z+1)*N/2-.5; y=(d[i]@iv/z+1)*N/2-.5; b=min(mag[i],420); s=.55+big*min(max(b-150,0)/270,1); R=int(s*4)+2
        x0,y0=int(round(x)),int(round(y))
        if not(-R<x0<N+R and -R<y0<N+R): continue
        ys=np.arange(max(y0-R,0),min(y0+R+1,N)); xs=np.arange(max(x0-R,0),min(x0+R+1,N))
        if not len(ys) or not len(xs): continue
        g=b*np.exp(-((xs[None]-x)**2+(ys[:,None]-y)**2)/2/s**2); c=np.array([1+.18*tint[i],1,1-.22*tint[i]]); out[ys[0]:ys[-1]+1,xs[0]:xs[-1]+1]+=g[...,None]*c
    return out
def neb1(v):
    w=np.stack([fbm(v*1.7+a,40+a*9,4) for a in (0,1,2)],-1); p=v*1.5+w*.55
    a=fbm(p,3,7); b=fbm(p*1.3+4,21,6); dark=fbm(v*2.3+w*.9,60,6)
    band=np.exp(-((v@np.array([.35,-.30,.89]))-.18+.25*w[...,0])**2/.16)                      # the cloud lies as a belt round the sky
    d=np.clip((a+.35)*.95,0,1.6)*(.22+.95*band); d*=1-.72*np.clip((dark-.05)*2.2,0,1)*band
    c=ramp(d,(0,(5,6,15)),(.25,(20,20,52)),(.6,(62,40,112)),(1,(142,66,142)),(1.5,(236,150,170)))
    t=np.clip(b*1.1+.1,0,1)*d; c=c*(1-.55*t[...,None])+ramp(t,(0,(0,0,0)),(.5,(14,84,112)),(1.2,(96,216,214)))*(.95*t[...,None]**.6)
    return c+stars(v,5,5200,.42)*(1-.45*np.clip(d,0,1))[...,None]
def aurora(v):
    z=v[...,2]; az=np.arctan2(v[...,1],v[...,0]); ring=np.stack([np.cos(az),np.sin(az),0*az],-1)
    c=ramp(np.clip(z,-.2,1),(-.2,(6,8,18)),(0,(26,26,56)),(.12,(20,20,50)),(.5,(9,11,31)),(1,(5,6,20)))
    st=stars(v,9,3800,.36)*np.clip((z-.02)*6,0,1)[...,None]; glow=np.zeros(v.shape)
    # curtains: walls of light standing on a wavy line high above; seen where the ray meets their height
    for i,(R,h0,h1,amp,seed) in enumerate(((1.0,.20,.75,1.0,3),(1.75,.26,.95,.75,17),(.62,.40,1.25,.55,31))):
        q=np.stack([np.cos(az)*1.1,np.sin(az)*1.1,0*az+i*3.3],-1); base=h0+.16*fbm(q*1.6,seed,3)+.05*noise(q*5,seed+5)
        el=z/np.sqrt(np.maximum(1-z*z,1e-5)); y=(el-base)/(h1-h0)                                    # 0 at the curtain's foot
        ray=.55+.45*fbm(np.stack([np.cos(az)*26,np.sin(az)*26,0*az+el*.5],-1),seed+8,3,.6); part=np.clip(.35+1.1*fbm(q*1.05+9,seed+11,2),0,1.2)
        s=np.where(y<0,np.exp(-(y/.055)**2),np.exp(-y*2.1))*np.clip(ray,.08,1.5)*part*amp
        glow+=ramp(np.clip(y,0,1.6),(0,(118,255,186)),(.25,(60,232,150)),(.7,(70,130,190)),(1.2,(150,70,210)),(1.6,(110,40,160)))*s[...,None]
    c=c+glow*.72+st*(1-.5*np.clip(glow.max(-1)/255,0,1))[...,None]
    # far hills, black against it, with a little of the light on their edge
    r=.035+.05*(fbm(ring*2.3,71,5)+.45)+.012*noise(ring*30,77); e=np.clip((r-z)*N*.5,0,1)[...,None]
    hill=ramp(np.clip(-(z-r)*7,0,1),(0,(16,24,38)),(.35,(8,11,20)),(1,(4,5,10))); return c*(1-e)+hill*e
os.makedirs(OUT,exist_ok=True); rng=np.random.default_rng(1)
for nm,fn in (("neb1",neb1),("aurora",aurora)):
    im={}
    for k in V:
        a=fn(dirs(k,N)); a=255*(1-np.exp(-np.clip(a,0,None)/255*1.25))/(1-np.exp(-1.25)); im[k]=np.clip(a+rng.uniform(-.7,.7,a.shape),0,255).astype(np.uint8); Image.fromarray(im[k]).save(f"{OUT}/{nm}{k}.tga")
    S=Image.new("RGB",(N*4,N*3))
    for k,(x,y) in dict(up=(0,0),ft=(0,1),rt=(1,1),bk=(2,1),lf=(3,1),dn=(1,2)).items(): S.paste(Image.fromarray(im[k]),(x*N,y*N))
    S.resize((N*2,N*3//2),Image.LANCZOS).save(f"{OUT}/{nm}_sheet.png")
