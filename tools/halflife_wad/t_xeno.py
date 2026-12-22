from reg import *
def ridges(t,size,w=.02,sx=1,sy=1): n=t.noise(size,1.2,sx=sx,sy=sy); return smooth(w,0,np.abs(n-.5)),n
def xen(col,col2,base,scale=1,veins=0,vcol=None,pores=0,contrast=.8,size=30,strat=0,glow=0):
    def f(t,i):
        t.own(base,col,scale,contrast=contrast,sat=.25,relief=.5); n=t.noise(size,1.2); t.blend(smooth(.4,.75,n),col2,.6); t.z+=(n-.5)*4
        if strat: s=t.noise(size*1.3,1.4,sx=1.8,sy=.45); t.z+=(s-.5)*5; t.mul(.84+.32*s)
        if veins:
            for q in(1,.6): v,_=ridges(t,size*q*1.1,.022*veins); v=v*smooth(.35,.6,t.noise(size,1)); t.blend(v,vcol or col2,.85); t.z+=v*.7; (t.em.__iadd__((v*v)[...,None]*np.array(vcol)*glow) if glow else 0)
        r=t.r
        for _ in range(pores):
            x,y,q=r.uniform(0,t.w),r.uniform(0,t.h),r.uniform(2,6.5)
            for dx in(-t.w,0,t.w):
                for dy in(-t.h,0,t.h):
                    if -9<x+dx<t.w+9 and -9<y+dy<t.h+9: t.circ(x+dx,y+dy,q+1.6,None,1.6,2.6); t.circ(x+dx,y+dy,q,tuple(v*.32 for v in col),-3,q*.8,a=.8)
        t.tone(.05,.05,20); t.grime(.25,tuple(v*.35 for v in col),18)
    return f
L=[("xeno_muc1a","alien cave lining, wall, floor and ceiling","slimy rock, brown with pink-red skin",xen((124,92,70),(150,84,76),"ast:as_rock1",1,1,(172,104,92),0,.45,40),0),
("xeno_5w2a","alien rock wall","layered rock, brown-green",xen((112,102,68),(86,92,58),"ast:as_rock1",1,0,None,0,.9,36,1),0),
("xeno_6flr2","alien ground","mossy soil, green-brown",xen((102,98,60),(78,104,52),"rust:st_mud",1,0,None,0,.7,34),0),
("xeno_6w1","alien rock wall","layered rock, purple-brown",xen((108,84,88),(84,66,84),"ast:as_rock2",1,0,None,0,.8,32,1),0),
("xeno_7w1","alien rock with veins","rock, blue-green, pale veins",xen((74,98,94),(58,80,86),"ast:as_cliff",1,1.2,(136,176,150),0,.8,30),0),
("xeno_7wa","alien stalk, bark-like","tough skin, green-brown, upright ribs",None,0),
("xeno_4c1c","alien plate, ringed","skin, tan and red",None,1),
("xeno_2w1","alien hide with pores","skin, red-brown, dark pores",xen((134,84,64),(112,64,60),"rust:st_sand",1,0,None,16,.35,30),0),
("xeno_2w1b","alien hide with veins and pores","skin, red-brown, light veins",xen((134,84,64),(112,64,60),"rust:st_sand",1,1.1,(182,124,96),9,.35,30),0),
("xeno_14","large alien wall with glowing veins","rock, dark purple, orange veins",xen((74,60,74),(56,46,64),"ast:as_cliff",1,1.0,(214,120,60),0,.7,56,0,.5),1),
("xeno_16d","alien pillar","rock, tan, layered with holes",xen((142,116,82),(116,92,70),"ast:as_rock1",1,0,None,14,.6,40,1),1)]
def stalk(t,i): k=t.noise(26,1.4,sx=.4,sy=2); t.fill((96,94,56)); t.mul(.6+.8*k); t.z+=k*4; t.blend(smooth(.6,.85,k),(140,132,82),.6); t.tone(.06,.08,8); t.grime(.35,(34,38,20),12)
def ring(t,i):
    d=np.hypot(((t.X+64)%128)-64,((t.Y+64)%128)-64); d=np.hypot(t.X-64,t.Y-64); n=t.noise(24,1.2); q=np.sin(d*.42+n*7); t.own("rust:st_sand",(150,112,78),1,contrast=.3,sat=.2,relief=.1); e=smooth(64,50,d); t.z+=q*1.6*e; t.blend(smooth(.2,.9,q)*e,(150,70,58),.6); t.tone(.05,.06,14); t.circ(64,64,8,(70,34,32),-3,6); t.grime(.3,(60,34,26),16)
for n,w_,m,f,g in L: tx(n,w_,m,f or (stalk if n=="xeno_7wa" else ring),g)
def abrd(t,i): xen((116,88,66),(96,66,60),"rust:st_sand",1,0,None,0,.4,20)(t,i); [t.line(-4,y,84,y,9,(150,104,80),2.6,4.5,.7) for y in(20,60)]; [t.circ(x,y,3,(84,50,44),-1.6,2) for x in range(8,80,16) for y in(20,60)]; t.grime(.2)
tx("xeno_6abrd1","border of alien tissue","skin folds, tan-pink",abrd)
def crys(t,i): t.own("ast:~as_quartz",(150,196,150),.62,contrast=1.1,sat=.1,relief=.3); t.em=t.c*.0; q=t.noise(20,1); t.blend(smooth(.4,.8,q),(110,220,150),.35)
tx("crys_3top","crystal","faceted crystal, pale green",crys)
def swamp(t,i): xen((92,88,58),(64,78,44),"ast:as_rock1",1,0,None,0,.9,48,1)(t,i); y=t.Y/t.h; t.blend(smooth(.62,.9,y+(t.noise(18,1)-.5)*.5)*smooth(1.0,.97,y),(52,66,34),.7); t.blend(smooth(.72,.9,t.noise(14,1)),(96,120,52),.5)
tx("c4a1a_swmpwl","swamp rock wall","wet rock, olive with moss",swamp)
