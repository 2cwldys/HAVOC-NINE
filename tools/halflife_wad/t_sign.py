from reg import *
from t_arch import paintm,wood
WH=(236,232,218)
def tint(n): return np.array(n,np.float32)
def frame_(t,c,f=3,wd=True):
    d=t.d_box(f,f,t.w-f,t.h-f); 
    k=T("fr",t.w,t.h,"fr")
    (wood(k,c,0,.6,.8) if wd else k.fill(c)); m=(d>0); t.c=np.where(m[...,None],k.c,t.c); t.z=np.where(m,1.6*smooth(0,1.2,d),t.z); t.put(np.abs(d)-.35,(16,12,8),a=.6)
def sky(t,a,b,y1): k=np.clip(t.Y/y1,0,1)[...,None]; t.c=(tint(a)*(1-k)+tint(b)*k).astype(np.float32)
def ridge(t,y,amp,col,seed,rough=1,haze=0):
    r=np.random.default_rng(seed); x=t.X[0]; h=np.zeros_like(x)
    for o in range(1,8): h+=np.sin(x*o*o*.021*(1+r.uniform(-.2,.2))*128/t.w+r.uniform(0,6.28))/o**(1.1*rough)
    top=y-amp*h[None]*.5; m=smooth(-.4,.4,t.Y-top); g=t.noise(4,.8); t.blend(m,tint(col)); t.c=np.where((m>.5)[...,None],t.c*(.86+.28*g[...,None]),t.c); return top
def paint_(t): n=t.noise(1.6,.4,sx=.5); t.mul(.96+.08*n); t.z+=n*.12
def pic0(t,i): sky(t,(104,150,196),(236,214,176),34); ridge(t,30,9,(120,132,160),3); ridge(t,37,7,(84,104,96),5); ridge(t,46,4,(96,124,60),9); t.poly([(34,64),(46,64),(43,50),(41,44),(42,40),(40,40),(39,45),(40,51)],(190,170,120)); [t.circ(x,y,q,(46,74,40),.5,q) for x,y,q in((12,46,6),(18,48,5),(64,45,7),(70,48,5))]; paint_(t); frame_(t,(120,80,44),4)
def pic8(t,i): sky(t,(40,52,96),(250,160,96),46); t.circ(86,40,8,(255,224,160)); t.box(0,44,128,80,(48,70,104)); n=t.noise(3,.6,sx=.25,sy=2); t.blend((t.Y>44)*smooth(.5,.8,n),(250,176,120),.55); ridge(t,45,5,(40,40,66),4); t.poly([(30,58),(58,58),(53,65),(34,65)],(30,26,30)); t.poly([(43,56),(43,24),(60,54)],(236,220,200)); t.poly([(41,56),(41,28),(30,54)],(214,190,170)); t.line(42,22,42,58,1,(30,26,30)); paint_(t); frame_(t,(150,116,56),4)
def pic9(t,i):
    t.fill((10,12,24)); r=t.r; [t.circ(r.uniform(4,92),r.uniform(4,92),r.uniform(.25,.6),(230,230,250)) for _ in range(90)]; d=t.d_circ(56,56,30); m=np.clip(.5-d*2,0,1); n=t.noise(12,1.1,sx=.35,sy=1.6); c=tint((206,120,70))*(1-n[...,None])+tint((240,200,150))*n[...,None]; L=np.clip(((56-t.X)*.6+(56-t.Y)*.6)/30*.7+.55,.05,1.1); t.c=t.c*(1-m[...,None])+c*L[...,None]*m[...,None]
    X=(t.X-56)*np.cos(.35)+(t.Y-56)*np.sin(.35); Y=-(t.X-56)*np.sin(.35)+(t.Y-56)*np.cos(.35); q=np.hypot(X,Y*3.6); rg=smooth(34,35,q)*smooth(44,43,q)*(1-smooth(38,38.4,q)*smooth(39.4,39,q)*.7)*((d>0)|(Y>0)); t.blend(rg,(226,206,176),.9); t.circ(18,22,4,(170,180,200),1,3); frame_(t,(70,60,54),4)
def pin(t,i):
    sky(t,(252,172,92),(236,84,92),62); t.circ(32,34,15,(255,226,140)); t.box(0,56,64,84,(70,60,110)); n=t.noise(2,.5,sx=.2,sy=2); t.blend((t.Y>56)*(t.Y<78)*smooth(.55,.8,n)*(np.abs(t.X-32)<16),(255,206,130),.8); t.poly([(0,74),(64,70),(64,96),(0,96)],(60,36,48))
    k=(34,20,34); t.circ(30,29,3.6,k); t.poly([(27,28),(23,38),(26,40),(30,31)],k); t.poly([(27,34),(34,34),(34,43),(32,49),(35,57),(34,75),(31,75),(30,60),(28,75),(25,75),(26,57),(28,49),(27,43)],k); t.line(33,36,40,45,1.8,k); t.poly([(40,20),(44,24),(45,60),(43,76),(40,76),(38,60),(38,26)],(236,236,220)); t.line(41.6,24,41.6,74,.8,(200,60,50)); t.text(32,86,"SUMMER '09",9,(255,226,150)); frame_(t,(230,224,206),2,False)
def po(t,i):
    w,h=t.w,t.h
    if i==0:
        t.fill((226,214,180)); t.box(0,0,192,30,(176,44,34)); t.text(96,15,"SAFETY FIRST",26,WH,"slab",squeeze=1.05); t.text(96,114,"NO DAY WITHOUT YOUR HELMET",12,(50,46,40)); t.poly([(62,94),(62,70),(72,48),(96,40),(120,48),(130,70),(130,94)],(206,164,44),1); t.box(52,86,140,95,(176,136,34),1.4,1.6,3); t.box(92,38,100,86,(226,186,70),1,1.4,2); t.circ(96,66,9,(176,44,34)); t.text(96,66,"9",15,WH,"slab"); [t.poly([(20,60),(36,60),(28,46)],(50,46,40)),t.poly([(156,60),(172,60),(164,46)],(50,46,40))]; [t.text(x,56,"!",10,(226,186,70),"slab") for x in(28,164)]
    if i==1:
        sky(t,(24,40,70),(150,70,60),96); [t.poly([(32,58),(32+np.cos(a)*90,58+np.sin(a)*90),(32+np.cos(a+.13)*90,58+np.sin(a+.13)*90)],(232,190,110),a=.35) for a in np.arange(0,6.28,.42)]; k=(26,28,34); t.poly([(10,96),(12,66),(22,58),(42,58),(52,66),(54,96)],k); t.poly([(23,56),(21,42),(24,32),(32,28),(40,32),(43,42),(41,56),(32,61)],(58,64,70)); t.poly([(24,42),(40,42),(39,47),(33,48),(32,46),(31,48),(25,47)],(90,220,240),glow=(90,220,240)); t.text(32,11,"HAVOC 9",14,(240,214,150),"slab"); t.text(32,78,"JOIN THE",9,WH); t.text(32,88,"SQUAD",12,(240,214,150),"slab")
    if i==2: t.fill((44,72,66)); t.text(56,15,"THINK",20,(238,222,176),"slab"); t.text(56,33,"BEFORE YOU TALK",11,(238,222,176)); t.box(10,44,102,46,(206,90,54)); t.text(56,54,"SECRETS STAY ON THIS FLOOR",7.6,(238,222,176))
    if i==3:
        t.fill((22,30,50)); t.text(96,11,"TABLE OF ELEMENTS",13,(220,226,236)); C=[(196,84,70),(210,150,70),(90,150,110),(80,130,180),(150,110,180),(120,130,140)]; r=np.random.default_rng(9); E="H He Li Be B C N O F Ne Na Mg Al Si P S Cl Ar K Ca Sc Ti V Cr Mn Fe Co Ni Cu Zn Ga Ge As Se Br Kr Rb Sr Y Zr Nb Mo Tc Ru Rh Pd Ag Cd In Sn Sb Te I Xe Cs Ba La Hf Ta W Re Os Ir Pt Au Hg Tl Pb Bi Po At Rn".split()
        rows=[[0]+[None]*16+[1],[2,3]+[None]*10+list(range(4,10)),[10,11]+[None]*10+list(range(12,18)),list(range(18,36)),list(range(36,54)),list(range(54,72))]
        for y,R in enumerate(rows):
            for x,e in enumerate(R):
                if e is not None: X,Y=6+x*10,22+y*17; t.box(X,Y,X+9.2,Y+16,C[0] if x<2 else C[3] if x>15 else C[2] if x>11 else C[1],.5,.5); t.text(X+4.6,Y+9,E[e],6.4,(20,22,28)); t.box(X+1.4,Y+2,X+4.2,Y+3,(20,22,28))
        t.text(96,134,"KEEP THE LABORATORY CLEAN",8,(150,166,190))
    if i==4: sky(t,(66,40,110),(250,130,120),62); t.circ(104,40,14,(255,220,150)); r=np.random.default_rng(6); [ (t.box(x,62-b,x+8,64,(30,22,50)),[t.box(x+1.4+q*2.2,62-b+3+k*4,x+2.6+q*2.2,62-b+4.6+k*4,(255,214,120)) for q in range(3) for k in range(int(b//4)-1) if r.random()<.6]) for x,b in((x,r.uniform(12,42)) for x in range(4,140,9))]; t.box(0,62,144,96,(24,18,40)); t.text(72,72,"PARADISE CITY",18,(255,190,110),"slab"); t.text(72,87,"YOU WILL NEVER WANT TO LEAVE",8,(240,220,220))
    t.z+=t.noise(20,1.2)*.3; t.edge_dark(3,.25); t.grime(.12,(110,90,60),20)
for n,w_,f in (("picture0","framed painting: valley with a road",pic0),("picture8","framed painting: sailing boat at sunset",pic8),("picture9","framed picture: planet with rings",pic9)): tx(n,w_,"oil on canvas, wooden frame",f)
tx("pinup06","pin-up: figure with a surfboard at sunset","printed paper, orange and dark",pin)
for n,i,w_ in (("poster1",0,"safety at work, helmet"),("poster11",1,"recruiting"),("poster12",2,"keep secrets"),("poster2",3,"table of elements"),("poster9",4,"travel, Paradise City")): tx(n,"poster: "+w_,"printed paper",lambda t,_,i=i:po(t,i))
def s(t,i):
    w,h=t.w,t.h; Y=(222,178,46); K=(28,28,26); R=(186,40,32)
    if i==0: t.fill(R); q=np.maximum(np.maximum(np.abs(t.X-24),np.abs(t.Y-24)),(np.abs(t.X-24)+np.abs(t.Y-24))/1.4142); t.put(q-23.5,R,.8,1); t.put(np.abs(q-20.6)-.8,WH); t.text(24,24,"STOP",17,WH)
    if i==1: t.fill(Y); t.box(1.5,1.5,46.5,62.5,None,.6,1,2); t.put(np.abs(t.d_box(3.5,3.5,44.5,60.5,2))-.6,K); t.poly([(12,38),(36,38),(24,18)],K); t.poly([(15.4,36),(32.6,36),(24,21.6)],Y); t.text(24,31,"!",13,K,"slab"); t.text(24,11,"CAUTION",9.5,K); t.text(24,46,"WET",10,K); t.text(24,55,"FLOOR",10,K)
    if i==2: t.fill(Y); hazard(t,0,0,16,16,4,Y,K); 
    if i==3: t.fill(WH); t.box(0,0,96,15,R); t.text(48,7.5,"RESTRICTED AREA",10,WH); t.text(48,24,"NO ENTRY WITHOUT A PASS",7,K); t.text(48,37,"SECTOR 9",13,K,"slab"); t.put(-t.d_box(1,1,95,47,2),(120,120,114))
    if i==4: paintm(t,(40,70,110)); t.box(1,1,31,31,None,.7,1,2); t.put(np.abs(t.d_box(3,3,29,29,1.5))-.5,WH); t.text(16,16,"3-D",13,WH)
    if i in(0,1,3): [t.screw(x,y,1) for x,y in(((24,5.4),(24,42.6)) if i==0 else ((24,3),(24,61.4)) if i==1 else ((4,21),(92,21)))]
    t.scratches(6,12,.15); t.grime(.22,(80,66,40),12)
for n,i,w_,m,g in (("sign1b",0,"stop sign, eight-sided in the map","enamel, red and white",0),("sign45",1,"standing sign: wet floor","plastic, yellow and black",0),("sign46",2,"warning stripes","paint, yellow and black",1),("sign87",3,"restricted area","enamel, white and red",0),("signc2a2_3d",4,"sector plate 3-D","enamel, blue and white",1)): tx(n,"sign: "+w_ if n!="sign46" else w_,m,lambda t,_,i=i:s(t,i),g)
# ---- vending machines
def vend(t,i,k):
    c=(176,36,34) if k==0 else (36,84,120); w,h=t.w,t.h; paintm(t,c)
    if i==0:
        t.box(.6,.6,63.4,95.4,None,1.2,1.8,2)
        if k==0:
            t.box(4,4,60,58,(210,60,44),.6,1,2,glow=(196,52,40)); t.poly([(4,44),(60,20),(60,34),(4,58)],WH,glow=(236,232,220)); t.text(32,14,"FIZZ",20,WH,"slab",glow=(244,240,226)); t.text(35,37,"NINE",15,(170,34,30),"slab",rot=23,glow=(180,36,32)); [ (t.box(6+j*9,62,14+j*9,67,[(210,60,44),(60,130,80),(220,150,50),(70,110,180)][j%4],.8,.8,1),led(t,10+j*9,70,j!=2,LEDS[1],.6)) for j in range(4)]; t.box(46,62,58,74,(40,40,42),-.6,.8,1); t.line(52,64,52,70,1,(190,190,186)); t.box(10,78,54,90,(18,18,20),-1.8,1.6,2)
        else:
            t.box(4,12,46,76,(20,24,30),-1.6,1.4,1); t.text(25,6.6,"SNACKS",9,WH,"slab",glow=(236,232,220)); C=[(214,150,50),(180,50,44),(70,130,80),(200,190,150),(90,80,150),(190,100,50)]; r=np.random.default_rng(2)
            for y in range(5): t.box(5,23.2+y*12,45,24.4+y*12,(150,152,152),.6,.6); [t.box(6.6+x*7.8,15+y*12+r.uniform(0,2),12.6+x*7.8,23+y*12,C[r.integers(0,6)],1,1.6,.8) for x in range(5)]
            t.line(12,70,34,18,4,(200,220,230),a=.14); t.box(49,14,60,40,(40,42,46),-.4,.8,1); t.box(50.5,16,58.5,20,(20,40,26),0,glow=(80,220,120)); module(t,"keys",50,22,59,38,r); t.box(51,46,58,54,(150,152,152),.8,.8,1); t.line(54.5,47.5,54.5,52.5,.9,(20,20,20)); t.box(8,80,42,90,(18,18,20),-1.8,1.6,2)
    if i==1: t.box(.6,.6,w-.6,h-.6,None,1.2,1.8,2); (t.poly([(1,44),(47,28),(47,42),(1,58)],WH),t.text(24,43.5,"FIZZ NINE",9,(170,34,30),"slab",rot=18)) if k==0 else (t.box(1,32,47,50,(214,150,50)),t.text(24,41,"SNACKS",12,WH,"slab"))
    if i==2: t.box(.6,.6,w-.6,h-.6,None,1,1.8,2); t.mul(.75); t.grime(.6,(110,104,92),12)
    if i==3: paintm(t,(48,50,52)); vent(t,4,3,124,13,3,(80,82,84))
    t.scratches(5,16,.12); t.grime(.2,(50,40,34),16)
for k,(b,c,w_) in enumerate((("generic105","red","drinks"),("generic106","blue","snacks"))):
    for i,(x,p) in enumerate((("","front"),("a","side"),("b","top"),("c","plinth"))):
        if b+x in NEED: tx(b+x,"vending machine for %s: %s"%(w_,p),"painted metal, "+(c if i<3 else "dark grey"),lambda t,_,i=i,k=k:vend(t,i,k))
# ---- fences
def fence(t,i):
    A=np.zeros_like(t.a); t.fill((150,154,152)); w,h=t.w,t.h
    def mesh(st,wd,y0=0,y1=9999):
        nonlocal A
        for sg in(1,-1): d=np.abs(((t.X+sg*t.Y)%st)-st/2); m=(d<wd)&(t.Y>=y0)&(t.Y<=y1); A=np.maximum(A,m*1.); t.z=np.where(m,1-d*.8,t.z)
    if i==0: mesh(8,.72)
    if i==1:
        mesh(16,.95,40)
        for d,c in [(t.d_box(-9,20,5,200),(132,136,134)),(t.d_box(251,20,265,200),(132,136,134)),(t.d_box(-9,38,265,43),(140,144,142)),(t.d_box(-9,186,265,191),(140,144,142))]: A=np.maximum(A,(d<0)*1.); t.put(d,c,2,3)
        for y in(8,18,28): 
            d=np.abs(t.Y-y-np.sin(t.X/128*6.2832)*1.2); m=d<.85; A=np.maximum(A,m*1.); t.z=np.where(m,1,t.z)
            for x in range(8,256,16): 
                for q in((x-3,y-3,x+3,y+3),(x-3,y+3,x+3,y-3)): e=t.d_line(*q,1.1); A=np.maximum(A,(e<0)*1.)
        for x in(0,254): e=t.d_box(x-1,2,x+3,40); A=np.maximum(A,(e<0)*1.)
    if i==2:
        for q in(t.X,t.Y): d=np.abs((q%8)-4); m=d<.75; A=np.maximum(A,m*1.); t.z=np.where(m,1-d*.6,t.z)
        d=np.minimum(np.minimum(t.X,64-t.X),np.minimum(t.Y,64-t.Y)); A=np.maximum(A,(d<2)*1.); t.z=np.where(d<2,1.6,t.z)
    t.a=A.astype(np.float32); t.tone(.08,.06,10); t.rust(.3,7)
tx("{fence2","welded grid in a frame, see-through","galvanised steel, grey",lambda t,i:fence(t,2))
