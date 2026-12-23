from reg import *
# ---- concrete of the hall
def crete2f(t,i): t.own("rust:st_pad",(150,148,142),1,contrast=.7,sat=.15,relief=.2); t.tone(.05,.04,30); t.scratches(8,18,.12); t.grime(.2,(92,88,80),22)
tx("crete2_flr01","concrete floor in slabs","concrete, grey",crete2f)
def techsup(t,i):
    t.own("valve:lab1_w8a2",(142,147,151),1,contrast=.35,sat=.1,relief=.03); t.tone(.025,.012,60); t.seams(128,128,1,.5,.2); t.z+=.35*(t.d_box(0,0,128,128)<-1.6)
    for x in(5,123):
        for y in(5,123): t.circ(x,y,1.2,(136,140,143),.3,.8)
    q=t.noise(52,1.3); t.mul(.965+.07*q); t.blend(smooth(.6,.95,t.noise(36,1.2)),(118,118,112),.16); t.blend(smooth(.62,.95,t.noise(44,1.3)),(166,172,178),.16); t.scratches(5,20,.08)
tx("tech_sup","technical room lining: floor, walls and ceiling of the big hall","smooth panels, light cool grey",techsup,1)
def tnnl(t,i): t.own("valve:tnnl_c1",(112,108,100),1,contrast=1,sat=.3,relief=.15); t.tone(.05,.03,40); t.seam("y",0,1.4,.8,.4); t.grime(.25,(60,54,46),20)
tx("tnnl_flr4b","tunnel floor","concrete slabs, dark grey",tnnl)
# ---- outdoors
def rib(t,i):
    t.own("valve:lab1_brd10",(138,140,138),1,contrast=.4,sat=.1,relief=0); k=np.cos(t.X/8*6.2832); t.z+=k*1.5; t.mul(1+k*.08); t.seam("y",0,1.2,.7,.4)
    for x in range(4,80,16):t.screw(x-4+4,5,1.1)
    t.rust(.34,11); t.runs(3,46,12,(104,60,32),.45,1.5); t.grime(.25,(62,54,44),16)
tx("out_rib","corrugated roof of the hut","corrugated iron, grey with rust",rib)
def snbag(t,i):
    base=np.array((168,146,104)); t.fill((58,48,34)); H=16 if i==0 else 32; 
    n=0
    for r in range(-1,t.h//H+1):
        for k in range(-1,4):
            x0=k*32+(16 if r%2 else 0); y0=r*H; c=base*np.random.default_rng((k%3)*7+(r%(t.h//H))*13+i).uniform(.86,1.08)
            d=t.d_box(x0+.8,y0+.8,x0+31.2,y0+H-.8,6 if H==16 else 9); m=np.clip(.5-d*2,0,1); t.blend(m,c); t.z=np.where(d<0,2.2*np.sqrt(np.clip(-d/6,0,1)),t.z)
            t.box(x0+27,y0+3,x0+28,y0+H-3,(110,92,60),-.3,.5)
    w=(np.sin(t.X*3.1416)*np.sin(t.Y*3.1416)); t.mul(1+w*.05); q=t.noise(7,1); t.mul(.88+.24*q); t.z+=(q-.5)*.8; t.grime(.4,(70,56,36),12)
tx("out_snbag","wall of sandbags","sacking, sand colour",snbag)
tx("out_snbagc","sandbags seen from above","sacking, sand colour",lambda t,i:snbag(t,1))
def targt(t,i):
    t.own("mer:st" if 0 else "valve:cardbox1",(206,196,172),1,contrast=.35,sat=.1,relief=.05); ink=(34,34,36); cx=32
    if i==0:
        t.poly([(24,30),(40,30),(41,38),(54,43),(56,92),(8,92),(10,43),(23,38)],ink); t.circ(cx,22,10.5,ink)
        for r in(19,14,9,4.5): t.put(np.abs(t.d_circ(cx,60,r))-.4,(214,206,184))
        t.circ(cx,60,2,(190,40,30)); t.text(cx,60.2+9.2-2.4,"9",3,(214,206,184))
        for n,r in(("7",16.5),("8",11.5)): t.text(cx,60-r,n,4,(214,206,184)); t.text(cx,60+r,n,4,(214,206,184))
    else:
        for r,c in((29,(236,230,212)),(23,ink),(17,(60,110,170)),(11,(190,44,34)),(5,(222,180,50))): t.circ(cx,40,r,c); t.put(np.abs(t.d_circ(cx,40,r))-.25,(20,20,20))
        t.box(6,76,58,90,(228,220,200)); t.text(32,83,"RANGE 9",10,(30,30,30),"sign")
    r=np.random.default_rng(i+3)
    for _ in range(9): x,y=cx+r.normal(0,8),(58 if i==0 else 42)+r.normal(0,11); t.circ(x,y,1.5,(150,140,120)); t.circ(x,y,.9,(12,10,8),-.5,.4)
    t.edge_dark(3,.2); t.grime(.2,(120,100,70),16)
tx("out_targt","shooting range target: figure","paper, cream and black",targt)
tx("out_targt2","shooting range target: rings","paper, coloured rings",lambda t,i:targt(t,1))
def canvas(t,i,col=(104,106,74)):
    t.fill(col); w=np.sin(t.X*3.1416*1.0)*.5+np.sin(t.Y*3.1416)*.5; t.mul(1+w*.05); n=t.noise(40,1.4,sx=1,sy=.4); t.z+=n*3; t.mul(.88+.24*n)
    for x in(0,64): t.seam("x",x+2,.7,.4,.4); t.seam("x",x-2,.7,.4,.4)
    for x in range(8,128,16): t.circ(x,74,1.5,(150,140,96),.5,.6); t.circ(x,74,.8,(28,28,20))
    t.box(0,69,128,69.8,(66,68,44),-.3,.4)
    if i:
        for x in(38,90): t.line(x,0,x,80,1,(56,58,38),-.8); 
        for y in range(6,70,12):
            for x in(38,90): t.line(x-5,y,x+5,y+3,1.4,(168,152,108),.8)
    t.grime(.25,(60,56,36),18)
tx("out_tnt2","tent wall and roof","canvas, olive",canvas)
tx("out_tnt3b","tent end with laced flaps","canvas, olive",lambda t,i:canvas(t,1))
PL=(178,154,118)
def adobe(t,i):
    t.own("rust:st_dust",PL,1.0,contrast=1.1,sat=.35,relief=.35); t.tone(.07,.05,34); q=t.noise(12,1); t.z+=q*1.2
    c=t.noise(30,1.3); m=smooth(.01,.002,np.abs(c-.5))*smooth(.5,.62,t.noise(30,1)); t.blend(m,(96,78,54),.7); t.z-=m*.6
    if i==0: # bare brick where the plaster fell off
        b=smooth(.7,.73,t.noise(24,1.2)); br=own("rust:st_brick")
        k=T("x",t.w,t.h,"adobebrick").own("rust:st_brick",(150,104,72),1,contrast=.8,sat=.3); t.c=t.c*(1-b[...,None])+k.c*b[...,None]; t.z=t.z-b*1.6
    if i==1:
        t.box(26,30,70,78,(74,58,40),-1.6,1.4); t.box(30,34,66,74,(34,30,26),-1.2,1)
        for x in(39,48,57): t.line(x,33,x,75,2,(110,104,96),1.6)
        t.box(22,78,74,83,(196,174,138),1.6,1.6,1)
    t.runs(0,50,7,(112,90,62),.3,2.5) if i<2 else 0; t.grime(.3,(104,82,54),24)
tx("out_wall3a out_wall3c out_wall3d","wall of the desert hut (a: bare bricks, c: barred window, d: plain)","plaster over brick, sand colour",adobe)
def wall4b(t,i):
    t.own("rust:st_sand",(158,130,92),1,contrast=.7,sat=.3,relief=.2); t.tone(.08,.05,24); t.grime(.35,(92,72,46),16)
tx("out_wall4b","hut floor and foot of the wall","trodden sand, brown",wall4b,1)
def net(t,i):
    t.a[:]=0; g=[(74,84,46),(98,88,56),(58,64,38)]; A=np.zeros_like(t.a)
    for k in range(-1,17):
        for s in(1,-1):
            d=np.abs(((t.X+s*t.Y+k*0)%16)-8); A=np.maximum(A,(d<.75)*1.)
    t.fill((92,84,58)); n=t.noise(3,.4); t.mul(.8+.4*n)
    for z,c in enumerate(g):
        q=t.noise(15,1.1); m=smooth(.59,.60,q); t.blend(m,np.array(c)); A=np.maximum(A,m); t.z+=m*1.2
    h=smooth(.66,.67,t.noise(5,.7)); A=np.where(h>.5,np.minimum(A,.0),A); d=np.minimum(np.abs(((t.X+t.Y)%16)-8),np.abs(((t.X-t.Y)%16)-8)); A=np.maximum(A,(d<.75)*1.); t.a=A.astype(np.float32); t.mul(.75+.5*t.noise(6,.8))
tx("{out_net1b","camouflage net, see-through","cloth scraps on cord, greens and tan",net)
def vine(t,i):
    t.fill((60,74,30)); A=np.zeros_like(t.a); r=t.r; 
    leaves=[]
    for s in range(7):
        x,y,a=r.uniform(0,128),0,1.57
        for k in range(46):
            a+=(1.57-a)*.12+r.normal(0,.35); nx,ny=x+np.cos(a)*3.2,y+np.sin(a)*3.2
            for dx in(-128,0,128):
                for dy in(-128,0): 
                    d=t.d_line(x+dx,y%128+dy,nx+dx,y%128+dy+(ny-y),1.7)
                    m=np.clip(.5-d*2,0,1); t.blend(m,(84,64,40)); A=np.maximum(A,m)
            if r.random()<.8: b=a+r.choice((-1,1))*r.uniform(.5,1.4); q=r.uniform(4.5,8); leaves.append(((x+np.cos(b)*q*.7)%128,(y+np.sin(b)*q*.7)%128,q,b))
            x,y=nx,ny
    r.shuffle(leaves)
    for x,y,q,a in leaves:
        c=np.array((82,112,44))*r.uniform(.6,1.25)*np.array((r.uniform(.85,1.15),1,1))
        for dx in(-128,0,128):
            for dy in(-128,0,128):
                if not(-8<x+dx<136 and -8<y+dy<136): continue
                X,Y=t.X-x-dx,t.Y-y-dy; u=X*np.cos(a)+Y*np.sin(a); v=-X*np.sin(a)+Y*np.cos(a); d=np.hypot(np.maximum(np.abs(u)-q*.35,0),v*1.5)-q*.6*(1-.35*np.clip(u/q,-1,1)); m=np.clip(.5-d*2,0,1)
                t.blend(np.clip(.5-(d-.6)*1.2,0,1)*.4,(16,24,8)); t.blend(m,c*(1)); t.blend(m*smooth(.6,.1,np.abs(v)),c*1.35,.6); A=np.maximum(A,m); t.z=np.where(m>.5,1.2-np.abs(v)*.25,t.z)
    t.a=(A>.5).astype(np.float32)
tx("{vine1","climbing plant, see-through","leaves on stems, green",vine)
