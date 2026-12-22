from reg import *
from t_arch import paintm,wood,planks,steelbase
from t_crate import OLIVE
LABP=(146,152,154); BEI=(190,184,164)
def fr(D_,names,what,mat,fn,g=0):
    """frames of one animation: fn(t, frame)"""
    for i,n in enumerate(names.split()): tx(n,what+(", frame %d"%i if len(names.split())>1 else ""),mat,lambda t,_,i=i:fn(t,i),g)
def case(t,col,screws=3): paintm(t,col); panel(t,.6,.6,t.w-.6,t.h-.6,None,1.1,1.5,2,screws)
# ---- tall computers: fronts
def side(t,i,col=LABP,v=1): case(t,col); (vent(t,8,10,t.w-8,34,4,(116,122,124)) if v else 0); t.seam("y",t.h*.62,1,.7,.4); t.grime(.2,(80,80,74),20)
def c7(t,i): case(t,BEI,0); rack(t,[(40,["reel"]),(14,["label","leds","switches"]),(22,["crt:wave","knobs"]),(14,["leds"]),(18,["vent"])],5,91,5)
tx("lab1_comp7","large tape machine, front","painted metal, cream",c7); tx("lab1_comp7b","side of the tape machine","painted metal, cream",lambda t,i:side(t,i,BEI))
def c10f(t,i): case(t,(108,114,118)); [t.box(6,y,42,y+1.6,(70,74,78),-.8,.6) for y in range(12,120,8)]; t.grime(.2)
tx("lab1_comp10f","side of the monitor wall","painted metal, grey",c10f)
def lit(t,i): case(t,(92,98,102),0); rack(t,[(20,["leds"]),(14,["switches"]),(20,["leds"]),(12,["label"]),(20,["leds"]),(22,["vent"])] if i==0 else [(30,["crt:map"]),(12,["knobs"]),(20,["leds"]),(12,["switches"]),(16,["leds"]),(14,["slot"])],3,45,3,plate=(78,84,88))
tx("~lab1_comp7b","lit instrument column with lamps","painted metal, dark grey, lamps glow",lambda t,i:lit(t,0))
# ---- sloping desks, 64x32
def desk(kinds,keycol=LABP):
    def f(t,fr_):
        case(t,keycol,0); w=(t.w-4)/len(kinds); r=np.random.default_rng(zlib.crc32(t.key.encode()))
        for i,k in enumerate(kinds):
            if "/" in k: a,b=k.split("/"); module(t,a,3+i*w,3,1+(i+1)*w,t.h/2-1,r,fr_); module(t,b,3+i*w,t.h/2+1,1+(i+1)*w,t.h-3,r,fr_)
            else: module(t,k,3+i*w,3,1+(i+1)*w,t.h-3,r,fr_)
        t.grime(.12)
    return f
fr(0,"+0~lab1_cmp1 +1~lab1_cmp1 +2~lab1_cmp1 +3~lab1_cmp1 +4~lab1_cmp1 +5~lab1_cmp1 +6~lab1_cmp1 +7~lab1_cmp1","control desk, lamps run","painted metal, light grey, lamps glow",desk(["leds/keys","leds","switches/leds"]))
for n,k,w_ in (("lab1_comp3",["keys","leds/knobs"],"keys and knobs"),("lab1_comp3a",["gauge","switches/label"],"gauges and switches"),("~lab1_comp3b",["leds","keys","leds/switches"],"lamps and keys"),("~lab1_comp3c",["leds/leds","crt:wave"],"lamps and a scope"),("~lab1_comp3e",["leds","leds/knobs"],"lamps"),("c2a4_cmp1",["keys","crt:text"],"keys and a screen")):
    tx(n,"control desk: "+w_,"painted metal, light grey"+(", lamps glow" if n[0]=="~" else ""),desk(k))
# ---- screens
def mon(kind,col=GREEN,fcol=(112,112,104),bez=4,b=6):
    def f(t,fr_): paintm(t,fcol); t.box(.5,.5,t.w-.5,t.h-.5,None,1,2,3); crt(t,b,b,t.w-b,t.h-b-(2 if t.h>=48 else 0),kind,fr_,col,bez-1.5,seed=len(kind)); (led(t,t.w-6,t.h-3.4,1,LEDS[1],.8) if t.h>=48 else 0); t.grime(.12)
    return f
fr(0,"+0lab1_cmpm1 +1lab1_cmpm1 +2lab1_cmpm1 +3lab1_cmpm1 +4lab1_cmpm1","monitor with a running trace","tube in a grey case, green",mon("pulse"))
tx("lab1_cmpm5","monitor with bars","tube in a grey case, amber",mon("bars",AMBER))
def flick(t,f):
    mon("off")(t,0); m=np.clip(.5-t.d_box(7,7,41,39,1.6)*2,0,1); r=np.random.default_rng(f*17+3); s=r.uniform(.35,1,(t.H//2//2,1)); n=r.random((t.H//4,t.W//4)).repeat(4,0).repeat(4,1); lv=[.9,.25,.8,1,.15,.7,.95,.4,1,.6][f]
    b=np.exp(-((t.Y-7-(f*7.3)%32)/3)**2)*.6; v=np.clip((.25+.6*n+b)*lv,0,1); t.em=t.em*(1-m[...,None])+(v*m)[...,None]*np.array((190,205,220))+m[...,None]*6
fr(0,"+0flickermon +1flickermon +2flickermon +3flickermon +4flickermon +5flickermon +6flickermon +7flickermon +8flickermon +9flickermon","monitor that flickers","tube in a grey case, white noise",flick)
SC=(74,78,84)
for n,k,c,w_ in (("~lab_crt10a","map",GREEN,"map"),("~lab_crt10b","globe",CYAN,"globe"),("~lab_crt10c","plot",AMBER,"curve"),("~lab_crt10d","text",GREEN,"text"),("~lab_crt11a","radar",GREEN,"radar")): tx(n,"wall screen: "+w_,"tube in a dark case, lit",lambda t,i,k=k,c=c:mon(k,c,SC,3,4)(t,0))
def acs(t,f): case(t,(120,128,134),0); crt(t,7,7,40,30,"text",f,CYAN,2); module(t,"keys",45,7,60,30,np.random.default_rng(3)); t.box(7,36,46,42,(40,42,44),-.8,1,1); led(t,54,39,f==0,LEDS[1],2); t.text(26,39,"INSERT CARD",5.5,(190,200,204)); t.grime(.12)
fr(0,"+0~lab1_acs2 +1~lab1_acs2","card reader with screen","painted metal, blue-grey, lit",acs)
def cau(t,i): case(t,(48,50,54),0); t.box(5,6,43,122,(20,20,22),-1,1.4,2); on=i==0; c=(255,186,44) if on else (96,70,26); [t.text(24,20+k*17.5,ch,19,c,"sign",glow=c if on else None) for k,ch in enumerate("DANGER")]; 
tx("+0~lab1_cau","warning sign, lit","black glass, amber letters glow",lambda t,i:cau(t,0)); tx("+a~lab1_cau","warning sign, off","black glass, dark letters",lambda t,i:cau(t,1))
def scr3(t,i): t.fill((60,62,66)); paintm(t,(66,68,72)); t.box(1,1,47,47,None,1,2,2); crt(t,6,6,42,42,"off",0,CYAN,2); t.grime(.15)
tx("drkmtl_scrn3","dark screen in a dark case","glass, black, dark metal",scr3)
def crt1(t,i): paintm(t,(182,176,156)); t.box(.5,.5,31.5,31.5,None,1,1.6,2); crt(t,5,4,27,22,"text",0,GREEN,1.5); t.box(6,26,20,28,(120,114,98),-.6,.6); led(t,26,27,1,LEDS[1],.8)
tx("pfab_crt1a","small desk computer","plastic, cream, green screen",crt1)
def light(t,kind,on):
    paintm(t,(120,122,120)); t.box(.4,.4,15.6,15.6,None,.8,1.2,1); c={"3":(255,240,206),"4":(255,226,160),"5":(214,236,255),"6":(255,216,170),"g":(255,90,60)}[kind]; off=tuple(v*.42+14 for v in c)
    if kind in"35": t.box(2.5,2.5,13.5,13.5,off,.8,2.5,1.5,glow=c if on else None); (t.box(2,7.4,14,8.6,(100,102,100),.8,.6) if kind=="5" else 0); t.em*=(1 if kind!="5" else (1-np.clip(.5-t.d_box(2,7.4,14,8.6)*2,0,1)*.6)[...,None])
    else: t.circ(8,8,6,(80,82,80),.8,1); t.circ(8,8,4.8,off,1,3,glow=c if on else None)
# ---- buttons
def blite(t,on): paintm(t,(110,112,112)); t.box(.5,.5,15.5,15.5,None,.8,1.2,1.5); c=(255,200,70); t.box(3.5,3.5,12.5,12.5,[v*(.9 if on else .42) for v in c],1,1.8,1,glow=c if on else None)
tx("+0buttonlite","small lit key, off","amber glass in grey metal, dull",lambda t,i:blite(t,0)); tx("+abuttonlite","small lit key, on","amber glass, glows",lambda t,i:blite(t,1))
def g113(t,f): case(t,(84,90,94)); t.box(6,6,42,24,(18,22,22),-1,1,1); [t.box(8+i*8.4,9,13.6+i*8.4,21,(26,34,30),0) for i in range(4)]; t.text(24,15,["09:09","09:10","-- --"][f],13,(110,240,140) if f<2 else (250,120,80),"mono",glow=(110,240,140) if f<2 else (250,120,80)); module(t,"keys",8,29,30,56,np.random.default_rng(2)); t.circ(38,36,3.6,(200,44,32) if f<2 else (90,220,110),1.4,1.6,glow=None if f<2 else (90,220,110)); t.circ(38,50,3.2,(60,60,62),1.4,1.6); t.line(38,50,40,47.6,.8,(230,230,220)); t.grime(.12)
fr(0,"+0generic_113 +1generic_113","wall control with display","painted metal, dark grey",g113,1); tx("+ageneric_113","wall control, switched on","painted metal, dark grey, green lamp",lambda t,i:g113(t,2),1)
def trg(t,on): t.fill((30,34,38)); paintm(t,(58,62,66)); t.box(1,1,47,47,None,1,1.6,2); t.box(4,4,44,44,(12,16,18),-1,1.2,1); c=(255,70,40) if on else (70,230,255); [t.put(np.abs(t.d_circ(24,24,r))-.7,c,glow=c) for r in(17,11,5)]; [t.line(*q,1,c,glow=c) for q in((24,5,24,12),(24,36,24,43),(5,24,12,24),(36,24,43,24))]; (t.circ(24,24,3,c,glow=c) if on else 0)
tx("+0trrm_trg1","training target, ready","dark glass, blue rings glow",lambda t,i:trg(t,0),1); tx("+atrrm_trg1","training target, hit","dark glass, red rings glow",lambda t,i:trg(t,1),1)
# ---- instruments
def gad2(t,i): case(t,(170,166,150),0); r=np.random.default_rng(8); module(t,"gauge",4,4,30,28,r); module(t,"switches",32,4,50,14,r); module(t,"leds",32,17,50,28,r); module(t,"knobs",52,4,76,16,r); module(t,"label",52,19,76,28,r); t.grime(.15)
tx("lab1_gad2","measuring instrument, front","painted metal, cream",gad2)
def gad2b(t,i): case(t,(170,166,150),3); vent(t,7,8,25,24,3.4,(136,132,118)); t.grime(.2)
tx("lab1_gad2b","measuring instrument, side","painted metal, cream",gad2b)
def gad3(t,i): case(t,(120,124,124),0); t.circ(16,16,10,(84,88,90),1.4,1.6); t.circ(16,16,6.5,(150,154,154),1,1.4); t.circ(16,16,2.6,(40,42,44),-.8,1); [t.screw(16+np.cos(a)*8.4,16+np.sin(a)*8.4,.9) for a in(.8,2.4,3.9,5.5)]; t.grime(.2)
tx("lab4_gad3a","fitting with a round flange; in the map small legs and knobs","metal, grey",gad3)
def skr(t,i): case(t,(96,100,104),0); [ (t.box(4,y,76,y+13,(70,74,78),.8,1,1),module(t,k,7,y+2,40,y+11,np.random.default_rng(y)),module(t,k2,43,y+2,73,y+11,np.random.default_rng(y+1))) for y,k,k2 in((4,"leds","label"),(19,"switches","leds"),(34,"slot","knobs"),(49,"vent","leds"))]
tx("lab1_skr3","rack of slide-in units","painted metal, dark grey",skr,1)
def lmap(t,i):
    t.fill((206,200,176)); n=t.noise(34,1.3); base=[(170,190,150),(196,186,140),(182,160,116)]; 
    if i==0:
        for k,c in enumerate(base): t.blend(smooth(.44+k*.12,.45+k*.12,n),c)
        t.blend(smooth(.40,.39,n),(140,176,196)); [t.blend(np.exp(-(np.abs(n-v)/.004)**2),(120,96,64),.6) for v in np.arange(.2,.9,.05)]; [t.line(10,20+k*30,118,34+k*22,1.6,(150,50,36)) for k in(0,2)]; t.circ(70,58,4,(180,36,26)); t.circ(70,58,2.2,(236,230,210)); 
    else:
        [(t.box(*r,(228,224,206),0),t.put(np.abs(t.d_box(*r))-.7,(38,58,96))) for r in((12,14,58,52),(58,14,114,40),(58,40,84,84),(12,52,58,98),(84,40,114,98),(30,98,84,114))]; [t.line(*q,3,(228,224,206)) for q in((58,28,58,34),(40,52,46,52),(84,62,84,68),(58,70,58,76))]; t.circ(35,33,4,(180,36,26)); [t.line(x,44,x,80,.8,(120,130,150)) for x in(64,68,72,76)]
    [t.line(x,0,x,128,.35,(90,100,120),a=.4) for x in range(0,128,16)]; [t.line(0,y,128,y,.35,(90,100,120),a=.4) for y in range(0,128,16)]; t.box(0,118,128,128,(38,46,60)); t.text(64,123,["SECTOR 9  SURVEY","LEVEL 9  FLOOR PLAN"][i],9,(226,222,204)); t.put(-t.d_box(2,2,126,126),(92,70,46)); t.grime(.12,(120,104,76),30)
tx("lab1_map1 lab1_map2","wall map: terrain, floor plan","paper in a wooden frame, cream",lmap)
# ---- medical and suit chargers
def med(t,used):
    case(t,(214,214,206),4); t.box(10,10,54,46,(196,40,34) if not used else (110,60,56),.8,1.4,3); t.box(28,14,36,42,(240,240,234),.6,1); t.box(18,24,46,32,(240,240,234),.6,1); t.box(12,52,52,62,(16,24,20),-1,1,1)
    if not used: [t.box(14+k*6.2,54,19+k*6.2,60,(80,230,120),0,glow=(80,230,120)) for k in range(6)]
    else: t.box(14,54,19,60,(200,50,36),0,glow=(200,50,36))
    t.circ(20,77,7,(90,94,94),1,1.6); t.circ(20,77,4,(30,32,32),-1,1); t.line(26,78,46,74,3,(60,62,62),1.4); t.box(44,68,54,86,(150,154,150),1.2,1.4,2); t.text(32,91,"MEDICAL",6,(60,64,64)); t.grime(.12)
tx("+0medkit","medical charger, ready","white enamel, red cross field, green lamps",lambda t,i:med(t,0)); tx("+amedkit","medical charger, empty","white enamel, dull, one red lamp",lambda t,i:med(t,1))
tx("medkitedge1","medical charger, side","white enamel",lambda t,i:(paintm(t,(206,206,198)),t.box(0,0,64,32,None,1,1.4,1),t.box(8,12,56,20,(150,154,150),-.8,1,1),t.grime(.15)))
AMB=(196,120,44)
def rec(t,used):
    s=2; case(t,(92,98,106),6); panel(t,12,12,116,84,(66,72,80),1.2,2,5,6); on=not used
    crt(t,26,24,102,58,"bars" if on else "off",0,AMBER,3); [led(t,30+k*13.6,71,on or k==0,LEDS[2] if on else LEDS[0],3) for k in range(6)]
    panel(t,12,92,116,180,(66,72,80),1.2,2,5,6); t.circ(64,130,27,(44,48,54),1.6,3); t.circ(64,130,21,AMB if on else (90,70,50),1.4,3); t.circ(64,130,13,(30,32,36),-2,2); [t.line(64+np.cos(a)*14,130+np.sin(a)*14,64+np.cos(a)*20,130+np.sin(a)*20,3,(40,42,46),-1) for a in np.arange(0,6.28,.785)]; t.circ(64,130,6,(120,210,255) if on else (40,56,66),1,2,glow=(120,210,255) if on else None)
    t.text(64,171,"SUIT POWER",11,(222,190,120)); t.wear(.25); t.grime(.2)
tx("+0recharge","suit charger, ready","dark painted steel, amber ring, lamps on",lambda t,i:rec(t,0)); tx("+arecharge","suit charger, empty","dark painted steel, lamps off",lambda t,i:rec(t,1))
def recp(t,i):
    w,h=t.w,t.h; case(t,(92,98,106),4 if min(w,h)>20 else 0)
    if i==0: [t.box(10,y,54,y+5,(66,72,80),-1,1.2,2) for y in(12,22,32)]; t.box(10,46,54,84,AMB,.8,1.4,3); t.text(32,65,"H9",24,(44,34,22),"slab"); 
    if i==1: hazard(t,6,8,122,24,8); 
    if i==2: vent(t,10,12,38,60,5,(76,82,90)); t.line(24,68,24,104,4,AMB,1.6)
    if i==3: t.box(3,3,13,13,(66,72,80),.6,1)
    if i==4: t.box(4,6,12,42,(66,72,80),-.8,1.2,1)
    t.wear(.25); t.grime(.2)
tx("rechargea rechargeb rechargec recharged rechargeedge1","suit charger: cover, hood, side, back, edge","dark painted steel with amber",recp)
# ---- office things
def bks(t,i):
    w,h=t.w,t.h; r=np.random.default_rng(i*3+11); C=[(140,40,34),(40,66,110),(52,92,60),(176,140,66),(96,60,40),(190,182,160),(70,54,88)]
    if i in(0,3,6): # backs
        t.fill((24,20,16)); x=.4
        while x<w-1.5:
            b=min(r.uniform(2.4,4.6),w-x-.3); c=C[r.integers(0,7)]; top=r.uniform(0,2.6) if h>=16 else 0; t.box(x,top,x+b-.25,h,c,1,b*.4,.5); [t.box(x+.4,y,x+b-.6,y+.8,(212,184,110)) for y in(top+2.4,h-3)]; t.box(x+.7,top+5,x+b-.9,top+8,(226,218,196),a=.7) if b>3 else 0; x+=b
    elif i in(1,4,7): t.fill((222,212,186)); [t.box(-1,y,w+1,y+.45,(170,156,126),-.3,.3) for y in np.arange(1,h,1.7)]; t.box(-1,0,w+1,1.4,C[i%7],.8,.6); t.box(-1,h-1.4,w+1,h,C[i%7],.8,.6)
    else: t.fill(C[i%7]); t.box(1,1,w-1,h-1,None,.6,.8,.6); t.box(3,4,w-3,7,(214,188,116))
    t.grime(.15)
tx("pfab_bks1a pfab_bks1b","row of books: backs, page edges","cloth and paper, mixed colours",bks)
tx("pfab_bks2a pfab_bks2b pfab_bks2c","row of books: backs, page edges, cover","cloth and paper, mixed colours",lambda t,i:bks(t,(3,4,2)[i])); tx("pfab_bks3a pfab_bks3b pfab_bks3c","row of books: backs, page edges, cover","cloth and paper, mixed colours",lambda t,i:bks(t,(6,7,5)[i]))
def onebook(t,i): c=[(132,40,34),(40,70,112),(56,92,62)][i]; t.fill(c); t.tone(.06,.06,8); t.box(.5,.5,15.5,15.5,None,.8,1,.6); t.box(2,-1,3,17,(214,188,116)); t.box(5,3.5,13,6,(226,214,180)); t.circ(9,11,1.9,(214,188,116)); t.grime(.12)
tx("prefabbook1 prefabbook2 prefabbook3","book cover","cloth: red, blue, green, gold print",onebook)
def drw(t,i): wood(t,(132,90,56),0,.7); t.box(1,1,63,31,None,.9,1.2,1); t.box(24,13,40,17,(190,168,100),1.4,1.2,1); t.grime(.2)
tx("pfab_dskdrwr","desk drawer","wood, brown, brass handle",drw)
