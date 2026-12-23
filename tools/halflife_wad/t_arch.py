from reg import *
PLATE="mer:fifties_wall14"
def steelbase(t,col,contrast=.5,at=(0,0),brushed=True):
    t.own("valve:elev2_dr" if brushed else "valve:lab1_w8a2",col,1,at,contrast,sat=.1,relief=.05,crop=(4,60) if brushed else None); t.z*=0; return t
def paintm(t,col,g=.18,seed=None):
    t.own("valve:lab1_w8a2",col,1,contrast=.35,sat=.1,relief=.03); t.tone(.04,.02,34); return t
def wood(t,col,turn=0,scale=1.0,contrast=1.0,at=(0,0)): return t.own("valve:trrm_wood2",col,scale,at,contrast,sat=.4,relief=.12,turn=turn)
def planks(t,step,axis,col=None,gap=1.0,var=.12):
    n=(t.w if axis=="x" else t.h)//step; q=t.X if axis=="x" else t.Y; k=np.random.default_rng(zlib.crc32(t.key.encode())).uniform(1-var,1+var,n+1); t.mul(k[np.clip((q//step).astype(int),0,n)]); [t.seam(axis,i*step,gap,.8,.6) for i in range(n)]
# ---- silo and duct walls
def silop(t,i):
    paintm(t,(124,130,122)); panel(t,1,1,127,127,None,1,1.6,3); panel(t,10,10,118,118,None,.9,1.4,4)
    for y in range(6,128,29):
        for x in(5.5,122.5): t.rivets([(x,y+3)],1.5,(136,140,132))
    if i==1: t.runs(12,70,10,(96,62,36),.4,1.6)
    if i==2: t.box(38,46,90,82,(196,160,52),a=.85); mark(t,"d",64,64,14,(36,34,30),.9)
    if i==3: vent(t,34,40,94,88,6,(96,102,96))
    t.wear(.3,(170,172,164)); t.grime(.4,(58,54,44),22); t.rust(.12+.06*(i==1),12)
tx("-0silo2_p2b -1silo2_p2b -2silo2_p2b -3silo2_p2b","silo or duct wall plate, four versions (plain, stained, marked, vent)","painted steel, grey-green",silop)
def siloc(t,i):
    paintm(t,(112,118,112)); k=np.cos(t.X/16*6.2832); t.z+=k*2; t.mul(1+k*.05); t.box(-2,0,130,8,(98,104,98),1.6,1.5); t.box(-2,136,130,144,(98,104,98),1.6,1.5); t.rivets([(x,y) for x in range(8,128,16) for y in(4,140)],1.5,(130,134,126))
    if i==1: t.runs(8,110,14,(104,66,36),.45,1.8)
    if i==2: t.box(-2,64,130,78,(188,152,48),1.2,1.2); hazard(t,0,66,128,76,8)
    t.grime(.4,(52,50,42),20); t.rust(.18,12)
tx("-0silo2_cor2 -1silo2_cor2 -2silo2_cor2","ribbed silo wall, three versions (plain, rust runs, warning band)","painted steel, grey-green",siloc)
def w3brd(t,i): paintm(t,(104,110,106)); t.box(0,-2,16,162,None,1.2,2.2); t.box(5,-2,11,162,(84,90,86),-1.2,1.2); t.rivets([(8,y) for y in range(8,160,16)],1.5,(140,144,138)); t.grime(.35); t.rust(.15)
tx("silo2_w3brd","upright border of the silo wall","painted steel, grey",w3brd)
def c2a4e(t,i):
    paintm(t,(186,190,188)); t.box(-2,-2,130,10,(120,136,150),.8,1); t.seams(64,0,1.1,.7,.4); t.seam("y",56,1.1,.7,.4); t.box(-2,100,130,112,(74,104,132),.8,1); t.box(-2,146,130,162,(92,96,98),1.4,1.4)
    if i==0: panel(t,76,66,116,92,(170,174,172),.8,1.2,2,3); vent(t,82,71,110,87,4,(120,126,128))
    t.grime(.2,(104,104,96),26)
tx("-0c2a4e_w1 -1c2a4e_w1","laboratory wall (0: with vent)","painted panels, off-white with a blue band",c2a4e)
# ---- borders, plates
def bord(t,i):
    paintm(t,[(120,126,128),(98,104,108)][i]); panel(t,0,0,64,64,None,1.2,2,2); t.rivets([(x,y) for x in range(8,64,16) for y in(5,59)],1.6,(150,154,154))
    if i: t.box(-2,24,66,40,(78,82,86),-1.4,1.4); t.box(-2,30,66,34,(120,126,128),1.2,1)
    t.wear(.4); t.grime(.35); t.rust(.12)
tx("metal_bord01 metal_bord06","metal border, riveted edge (06: grooved)","steel, grey",bord)
def mw05(t,i):
    paintm(t,(142,148,150)); 
    if i==0: t.own("mer:fifties_flr01",(120,124,124),1,contrast=.55,sat=.05,relief=.3)
    else: panel(t,.5,.5,63.5,63.5,None,1,1.4,2,5)
    t.wear(.3,(180,182,182)); t.grime(.22,(80,80,76),18)
tx("metal_wall05b metal_wall05c","metal plate (b: tread plate, c: plain with screws); steps and sides of the pool","steel, light grey",mw05,1)
def bab(t,i):
    w,h=t.w,t.h; cols=[(88,102,116),(150,152,150),(168,152,108),(96,110,124),(104,118,132)]; 
    if i==2: # cloth of the deck chair
        t.fill((176,158,116)); q=(t.X//8).astype(int)%4; t.mul(np.array((1,.72,1,.9))[q]); w_=np.sin(t.X*3.1416)*np.sin(t.Y*3.1416); t.mul(1+w_*.06); t.tone(.06,.03,18); t.grime(.2); return
    steelbase(t,cols[i],.45)
    if i==0: panel(t,.5,.5,63.5,63.5,None,1,1.6,2); t.box(-2,26,66,38,(66,78,92),-1.2,1.2); t.rivets([(x,y) for x in range(8,64,16) for y in(8,56)],1.5,(130,142,152))
    if i==1: t.seams(16,16,.9,.5,.35); 
    if i>=3: panel(t,.5,.5,31.5,31.5,None,.9,1.3,1.5,4 if i==3 else 0); 
    if i==4: t.box(6,13,26,19,(78,90,104),-1,1,1)
    t.wear(.35,(170,178,184)); t.grime(.25)
tx("babtech_bordl52","border plate","painted steel, blue-grey",lambda t,i:bab(t,0))
tx("babtech_ceil01","small ceiling plates; in the map a chair frame","brushed steel, light grey",lambda t,i:bab(t,1))
tx("babtech_ceil04","ceiling cloth; in the map the seat of the deck chair","striped cloth, sand and brown",lambda t,i:bab(t,2),1)
def steel(t,i): steelbase(t,(136,140,142),.8); t.seams(0,64,1.1,.7,.45); t.scratches(16,22,.18); t.wear(.3); t.grime(.2,(72,72,70),24)
tx("steel","plain steel sheet","brushed steel, grey",steel)
# ---- laboratory floors and walls
def blux(t,i):
    w=t.w
    if i==0: paintm(t,(96,118,142)); t.seams(64,64,1.2,.8,.45); [t.screw(x,y,1.3) for x in(6,58,70,122) for y in(6,58,70,122)]; t.grime(.22,(50,60,70),24)
    else:
        paintm(t,(108,130,152)); t.seams(40,40,1,.6,.4); t.mul(1+.07*(((t.X//40)+(t.Y//40))%2)); 
        if i==2: t.box(-2,34,82,46,(74,94,116),-.4,1); t.blend(smooth(.4,.0,np.abs(t.Y-40)-5),(190,166,70),.0)
        t.scratches(8,16,.12); t.grime(.25,(58,66,74),16)
tx("lab1_bluxc1","laboratory ceiling plates","painted steel, blue",blux)
def stair(t,i): t.own("mer:fifties_flr01",(110,114,116),.5,contrast=.6,sat=.05,relief=.2); t.box(-2,0,66,4,(196,158,44),1,1); t.wear(.3); t.grime(.3)
tx("lab1_stair2b","front edge of a stair","tread plate, grey with a yellow edge",stair)
def w6a(t,i): paintm(t,(190,192,186)); t.seams(64,64,1.1,.6,.35); t.box(-2,88,130,96,(84,112,136),.7,1); t.grime(.2,(112,110,100),28)
tx("lab1_w6a","laboratory wall","painted panels, off-white with a blue line",w6a)
def frostf(t,i): t.own("valve:lab1_w8a2",(188,208,220),1,contrast=.8,sat=.1,relief=.1); t.seams(32,32,1.2,.8,.35); q=t.noise(12,1.1); t.blend(smooth(.5,.85,q),(238,246,250),.75); t.z+=smooth(.5,.85,q)*.6
tx("frostfloor","frosted cold-room floor","tiles under frost, pale blue",frostf)
def frostv(t,i):
    paintm(t,(150,164,174)); t.box(6,6,122,58,(24,44,62),-1.6,1.6,3); m=np.clip(.5-t.d_box(7,7,121,57,3)*2,0,1); t.blend(m*np.clip((t.Y-14)/44,0,1),(92,168,196),.7); 
    for x in(30,64,98): t.box(x-7,18,x+7,56,(96,130,140),1,3,4,a=.55)
    q=t.noise(9,1.2); e=smooth(-14,-1,t.d_box(7,7,121,57,3)); t.blend(m*smooth(.62,1.05,q*.6+e*.65),(232,244,250),.9); t.line(12,54,40,10,3,(255,255,255),a=.12); t.line(22,54,50,10,1.5,(255,255,255),a=.12); t.grime(.12)
tx("frostvat","window of a cold vat with sample tubes","frosted glass in steel, blue",frostv,1)
# ---- wood, porcelain and small parts ("generic")
def g014(t,i): wood(t,(150,112,70),0,.6); planks(t,16,"y"); t.grime(.35,(66,46,28),8)
tx("generic014h","crate bottom boards","wood, light brown",g014,1)
def g015(t,i): wood(t,[(128,102,72),(142,142,138)][0],i,1,1); planks(t,16,"x" if i else "y",gap=1.2); [t.rivets([(x,y)],1.1,(60,56,52)) for x in(6,58) for y in(8,24,40,56)]; t.grime(.4,(58,44,30),14)
tx("generic015n generic015u","plank floor (n) and upright boards (u) of the watchtower","weathered wood, brown",g015,1)
def g102(t,i): t.fill((222,222,214)); t.tone(.03,.01,30); t.box(0,0,32,96,None,1,2,2); t.grime(.12,(150,140,112),22)
tx("generic102b","wash basin","porcelain, white",g102)
def g103(t,i): t.fill((190,196,200)); k=np.sin((t.Y/32)*3.1416*2); t.mul(1+k*.22); t.blend(smooth(1.6,0,np.abs(t.Y-9)),(250,252,255),.8); t.tone(.05,.02,30); t.z+=0
tx("generic103c","water tap","chrome",g103)
def g104(t,i): paintm(t,(196,192,176)); panel(t,1,1,47,31,None,1,1.4,2); t.box(18,13,30,18,(150,150,146),1.2,1.2,1); t.grime(.2)
tx("generic104b","drawer front of the metal cabinet","painted metal, cream",g104,1)
def vent3(t,i): paintm(t,(128,130,126)); vent(t,1.5,1.5,30.5,14.5,3.2,(118,120,116)); t.grime(.2)
tx("pfab_vent3","small ventilation grille","painted metal, grey",vent3)
def con1b(t,i): paintm(t,(132,136,132)); panel(t,.5,.5,31.5,31.5,None,1,1.4,2,3.5); module(t,"switches",6,7,26,16,t.r); led(t,10,23,1,LEDS[1],1.6); led(t,16,23,0,LEDS[2],1.6); led(t,22,23,1,LEDS[0],1.6); t.grime(.2)
tx("ca1x_con1b","small control box","painted metal, grey",con1b)
def c1a1f(t,i):
    t.fill((30,30,30)); t.z-=1; [t.box(-2,y,66,y+4.2,(112,112,106),1.6,1.2) for y in range(0,64,8)]; [t.box(x,-2,x+3,66,(100,100,94),1.2,1) for x in(0,32)]; t.wear(.5); t.grime(.4); t.rust(.25,8)
tx("c1a1_flr1","floor grating","steel bars, grey over black",c1a1f)
def c1a1t(t,i): paintm(t,(96,100,98)); t.box(-2,2,146,14,(74,78,78),-.8,1); r=np.random.default_rng(4); [module(t,k,4+n*35,4,36+n*35,12,r) for n,k in enumerate(("switches","leds","label","knobs"))]; t.grime(.2)
tx("c1a1_trim2","narrow control strip","painted metal, grey with switches",c1a1t,1)
def c1a1w(t,i): t.own("valve:lab1_w8a2",(146,144,132),1,contrast=.7,relief=.1); t.box(-2,-2,130,62,(150,152,142),.6,1); t.box(-2,62,130,70,(92,104,92),1.2,1.2); t.seams(64,0,1,.5,.35); t.grime(.35,(80,74,58),24); t.runs(70,40,7,(84,70,48),.3)
tx("c1a1w1d","wall with a painted rail","plaster and concrete, grey-beige",c1a1w)
def reac(t,i): paintm(t,(58,84,66)); t.seams(32,0,1,.7,.4); t.box(-2,64,130,76,(48,68,54),1.2,1.4); t.rivets([(x,70) for x in range(8,128,16)],1.6,(112,126,112)); t.wear(.3,(140,150,138)); t.grime(.3)
tx("c3a2b_reac2e1","reactor casing; in the map the shade of the desk lamp","enamelled metal, dark green",reac,1)
def skylite(t,i):
    t.fill((90,92,94)); k=(t.Y/96)[...,None]; sky=np.array((96,120,176))*(1-k)+np.array((250,186,128))*k; c=t.noise(16,1.2,sx=.4,sy=1.4); sky=sky+(smooth(.5,.8,c)*46)[...,None]*np.array((1,.82,.7)); 
    for x in(3,34):
        for y in(3,34,65): m=np.clip(.5-t.d_box(x,y,x+27,y+28,1)*2,0,1)[...,None]; t.em=t.em*(1-m)+sky*m; t.box(x,y,x+27,y+28,None,-1.2,1)
tx("skkylitedawn","skylight with the dawn sky behind it","glass, blue to orange, lit, steel bars",skylite)
# ---- doors
def handle(t,x,y,col=(190,190,184)): t.box(x-2.5,y-5,x+2.5,y+5,(90,90,88),.6,.8,1.2); t.line(x,y,x-7 if x>t.w/2 else x+7,y,2,col,1.6)
def woodpanels(t,rects,d=1.2):
    for r in rects: t.put(np.abs(t.d_box(*r,1))-.5,(40,26,16),0,a=.5); t.box(*r,None,-d,1.6,1); t.box(r[0]+4,r[1]+4,r[2]-4,r[3]-4,None,d,2,1)
def fdr(t,i,kind):
    w,h=t.w,t.h
    if kind=="1": wood(t,(134,88,50),1,.8); t.box(0,0,w,h,None,.6,1); woodpanels(t,[(9,8,29,42),(35,8,55,42),(9,52,29,88),(35,52,55,88)]); handle(t,56,48,(202,170,84)); t.grime(.2,(60,36,20),16)
    if kind=="6a": wood(t,(148,104,62),1,.8,.8); planks(t,16,"x",gap=.7,var=.05); t.box(0,84,w,96,(120,112,92),.5,.8); handle(t,56,48); t.grime(.2,(74,48,26),16)
    if kind=="6a2": wood(t,(148,104,62),1,.8,.8); planks(t,16,"x",gap=.7,var=.05); t.box(18,12,46,36,(60,44,30),.6,.8,1); t.box(20,14,44,34,(120,152,158),-1,1); t.line(24,33,36,15,2.5,(235,245,245),a=.35); t.box(0,84,w,96,(120,112,92),.5,.8); handle(t,56,48); t.grime(.2,(74,48,26),16)
    if kind=="6b": wood(t,(140,98,58),1,.8,.8); t.seam("x",0,1,.6,.5); t.grime(.2)
    if kind=="3a": paintm(t,(112,132,126)); panel(t,1.5,1.5,w-1.5,h-1.5,None,.8,1.2,1); t.box(22,10,58,38,(70,80,78),.8,.8,1); t.box(24,12,56,36,(150,176,176),-1,1); [t.line(x,12,x,36,.5,(80,90,90)) for x in range(28,56,4)]; [t.line(24,y,56,y,.5,(80,90,90)) for y in range(16,36,4)]; t.box(0,82,w,96,(150,152,148),.7,.8); handle(t,70,50); t.text(34,49,"AUTHORIZED",8,(30,34,34)); t.text(34,57,"STAFF ONLY",8,(30,34,34)); t.grime(.25,(60,64,54),18)
    if kind=="4b": paintm(t,(112,132,126)); t.seam("x",0,1,.6,.5); [t.box(4,y,12,y+7,(150,150,144),.8,.8,1) for y in(8,28,48)]; t.grime(.2)
    if kind=="9": paintm(t,(164,160,146)); panel(t,1.5,1.5,w-1.5,h-1.5,None,.8,1.2,1); t.box(18,10,46,20,(60,60,58),.6,.8); [t.box(20,12+k*3,44,13.4+k*3,(150,148,136),.8,.6) for k in range(3)]; t.box(0,82,w,96,(120,120,114),.7,.8); handle(t,56,48); t.box(20,30,44,38,(38,72,108),.5,.6); t.text(32,34,"ROOM 9",6,(236,236,228)); t.grime(.25,(90,82,62),18)
    if kind=="9b": paintm(t,(164,160,146)); t.seam("x",0,1,.6,.5); t.grime(.2)
    if kind=="temp": t.own("rust:st_steel",(120,122,120),.5,contrast=.3,sat=.1,relief=.05); paintm(t,(124,126,120)); panel(t,1.5,1.5,w-1.5,h-1.5,None,.8,1.2,1); hazard(t,2,70,62,82,8); handle(t,56,48); mark(t,"d",32,30,15,(196,156,44)); t.grime(.3); t.rust(.15)
for n,k,wh,mt in (("fifties_dr1","1","panelled door; in the map the bookcase","wood, brown, brass knob"),("fifties_dr6a","6a","plain door; in the map the tower's boards","wood, light brown"),("fifties_dr6a2","6a2","door with a window","wood, light brown, glass"),("fifties_dr6b","6b","edge of that door","wood, light brown"),("fifties_dr3a","3a","office door with wired glass","painted metal, green-grey"),("fifties_dr4b","4b","door edge with hinges","painted metal, green-grey"),("fifties_dr9","9","office door with a grille and a number plate","painted metal, cream"),("fifties_dr9b","9b","edge of that door","painted metal, cream"),("fift_drtemp","temp","service door","painted metal, grey with a warning band")):
    tx(n,wh,mt,lambda t,i,k=k:fdr(t,i,k),n in("fift_drtemp",))
def secdr(t,i): paintm(t,(96,104,112)); panel(t,1.5,1.5,62.5,94.5,None,1.2,1.6,2); panel(t,8,8,56,40,None,1,1.4,2,4); t.box(16,16,48,30,(20,30,36),-1.4,1.2,1); t.line(20,29,30,17,2,(150,190,200),a=.4); panel(t,8,46,56,88,None,1,1.4,2,4); hazard(t,10,76,54,86,6); t.box(46,50,54,64,(40,42,44),.8,.8,1); led(t,50,53,1,LEDS[0],1.4); t.text(26,57,"SEC-2",10,(214,214,206)); t.wear(.3); t.grime(.3)
tx("c1a3secdr02","security door","steel, blue-grey",secdr)
def dr1(t,i):
    paintm(t,(120,124,120)); t.seam("x",96,2,1.4,.8); [panel(t,x,y0,x+84,y1,None,1.2,1.8,3,7) for x in(6,102) for y0,y1 in((6,66),(74,138))]; hazard(t,0,66,192,74,8); t.circ(96,40,16,(94,98,96),1.6,2); t.circ(96,40,11,(150,150,142),1.2,1.6); t.seam("x",96,2,1.4,.8); [t.text(x,106,s,38,(196,158,52),"slab",.85) for x,s in((48,"H"),(144,"9"))]; t.wear(.35); t.grime(.4,(50,46,38),24); t.rust(.12,14)
tx("c1a3_dr1","large sliding double door","steel, grey with a warning band",dr1)
def yellow(t,i): paintm(t,(202,164,46)); t.seams(40,48,1,.7,.4); [t.screw(x,y) for x in(5,35,45,75) for y in(5,43,53,91)]; t.wear(.4,(120,112,92)); t.grime(.3,(84,62,26),18); t.rust(.12)
tx("c1a3yellow","painted plate; in the map the drawer handles","painted metal, yellow",yellow)
def ldoor(t,i): steelbase(t,(158,168,176),.45); t.seam("x",48,1.6,1.2,.7); [panel(t,x,y0,x+38,y1,None,1,1.6,3,5) for x in(5,53) for y0,y1 in((5,36),(60,91))]; t.box(0,40,96,56,(54,92,136),.5,.8); t.seam("x",48,1.6,1.2,.7); t.text(24,48,"AIR",11,(230,236,238)); t.text(72,48,"LOCK",11,(230,236,238)); t.wear(.2); t.grime(.25,(76,80,80),20)
tx("lab1_door1","sliding laboratory door in two leaves","brushed steel, light blue-grey with a blue band",ldoor)
def d7(t,i): paintm(t,(140,144,144)); panel(t,.5,.5,15.5,31.5,None,1,1.2,1.5); t.circ(8,10,3.6,(60,60,60),-.6,.8); t.circ(8,10,2.8,None,1,1.6,glow=[(80,235,110),(255,70,50)][i]); t.box(4,18,12,27,(48,50,52),-.6,.6,1); [t.box(5,20+k*2.4,11,21+k*2.4,(120,124,124),.4,.4) for k in range(3)]
tx("+0lab1_door7","door switch, on","metal with a green lamp",lambda t,i:d7(t,0)); tx("+alab1_door7","door switch, pressed","metal with a red lamp",lambda t,i:d7(t,1))
# ---- the fifties office
def cch(t,i):
    col=(126,52,44); t.fill(col); t.tone(.07,.05,16); q=t.noise(9,1.1); t.z+=q*.4; w,h=t.w,t.h
    if i==0: t.box(0,0,w,h,None,2.2,5,5); [t.circ(x,y,1.6,(86,32,28),-1.4,1.6) for x in(16,32) for y in(16,32)]
    if i==1: [t.box(x,0,x+16,h,None,1.8,4,4) for x in(0,16,32)]; t.box(-2,h-6,w+2,h+2,(84,34,28),.6,1)
    if i==2: t.box(-2,1,w+2,h-1,None,1.8,4,4)
    t.wear(.15,(170,110,96)); t.grime(.3,(60,22,18),12); t.gloss=.5
tx("fifties_cch1 fifties_cch1b fifties_cch2","couch: seat, back, edge (in the map a bed too)","leather, dark red",cch,1)
def dsk(t,i):
    w,h=t.w,t.h; wood(t,(128,82,48),1 if i==0 else 0,.7,.9)
    if i==0: t.box(1,1,31,47,None,.8,1); [ (t.put(np.abs(t.d_box(3,y,29,y+13,1))-.4,(40,24,14),a=.6),t.box(3,y,29,y+13,None,1,1.2,1),t.box(12,y+5,20,y+7.4,(196,170,96),1.2,1,.8)) for y in(3,18,33)]
    if i==1: t.box(0,0,32,16,None,.8,1.2); t.box(11,6.5,21,9,(196,170,96),1.2,1,.8)
    if i==2: planks(t,16,"y",gap=.6,var=.06); t.box(0,0,w,h,None,.5,1.2); t.gloss=.3
    t.grime(.2,(58,34,20),14)
tx("fifties_tbl1","table top","polished wood, brown",lambda t,i:dsk(t,2))
def ff(t,i):
    if i==0: k=(((t.X//32)+(t.Y//32))%2); t.c=np.where(k[...,None]>0,np.array((172,166,146)),np.array((96,116,108))).astype(np.float32); t.tone(.05,.06,14,1.2); t.seams(32,32,.8,.3,.35); t.scratches(8,12,.12)
    else: t.fill((112,92,74)); t.tone(.05,.16,20,.7); w=np.sin(t.X*3.1416/2)*np.sin(t.Y*3.1416/2); t.mul(1+.07*w); t.z+=w*.3
    t.grime(.25,(74,64,48),18)
tx("fifties_flr02","chequered floor tiles","linoleum, cream and grey-green",lambda t,i:ff(t,0),1); tx("fifties_flr04","carpet tiles; in the map a table's cover","carpet, brown",lambda t,i:ff(t,1),1)
def fw(t,i):
    if i==0: wood(t,(132,92,58),1,1,.8); planks(t,16,"x",gap=1,var=.08); t.box(-2,112,130,130,(96,64,40),1.4,1.6); t.box(-2,-2,130,6,(96,64,40),1.4,1.6); t.grime(.2,(60,38,22),24)
    elif i==1: t.own("valve:lab1_w8a2",(160,166,146),1,contrast=.5,relief=.1); t.seam("y",0,1.4,.8,.35); t.seam("y",32,1.4,.8,.35); m=(t.Y<32); [ (lambda d,mm:(t.mul(1-smooth(1,.4,d)*.35*mm),setattr(t,"z",t.z-smooth(1.2,.2,d)*.8*mm)))(np.abs((t.X-x+32)%64-32),mm) for x,mm in((0,m),(32,~m))]; t.tone(.05,.04,20); t.grime(.25,(92,92,72),16)
    else:
        t.own(PLATE,(110,122,120),1,contrast=.7,sat=.3,relief=.2)
        if i==2: panel(t,20,24,108,104,(104,114,112),1.2,1.5,3,6); vent(t,30,34,98,94,6,(96,106,104))
        if i==3: panel(t,20,24,108,104,(104,114,112),1.2,1.5,3,6); t.line(34,36,94,92,3,(150,60,40),.6); t.line(94,36,34,92,3,(150,60,40),.6)
        t.grime(.2)
tx("fifties_wall08","wood-panelled wall","wood, brown",lambda t,i:fw(t,0),1); tx("fifties_wall12","block wall","painted blocks, grey-green",lambda t,i:fw(t,1),1)
tx("fifties_wall14v","HAVOC 9's plate wall with a vent","painted steel, grey-green",lambda t,i:fw(t,2)); tx("fifties_wall14x","HAVOC 9's plate wall with a closed hatch","painted steel, grey-green",lambda t,i:fw(t,3))
def file(t,i):
    col=[(120,132,122),(120,132,122),(112,122,114)][i]; paintm(t,col); 
    if i<2: panel(t,1,1,31,31,None,1,1.4,1.5); t.box(9,6,23,12,(206,200,178) if i==0 else (150,150,140),.6,.6); t.box(10,8.6,20,9.6,(70,70,66)) if i==0 else 0; t.box(9,18,23,21.5,(170,172,166),1.4,1.2,1); t.box(9,21.5,23,23,(40,42,40),a=.5); t.circ(27,7,1.3,(170,170,160),.5,.6)
    else: t.seam("y",0,.8,.4,.3)
    if i==1: t.wear(.6); t.rust(.25,6)
    t.grime(.22)
tx("fiftsfile1 fiftsfile1b","filing cabinet: drawer, worn drawer","painted metal, green-grey",file)
