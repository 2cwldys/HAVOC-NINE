"""names whose look is known from other maps we ship (they carry a copy): same material, main colour, kind of pattern and use, drawn anew"""
from reg import *
from t_arch import paintm,wood,planks,steelbase,handle
from t_crate import crate
from t_lab import case,fr,mon,rack,module
CLAY=(150,74,42)
# ---- lamps: a coloured glass behind bars
def barlamp(t,c,on):
    t.fill((14,15,16)); k=1 if on else .34; d=np.hypot(t.X-8,t.Y-8); g=np.clip(1.15-d/9.5,0,1)[...,None]*np.array(c)*k; t.box(1,1,15,15,(22,24,26),0); 
    m=np.clip(.5-t.d_box(1.5,1.5,14.5,14.5)*2,0,1); 
    if on: t.em=t.em*(1-m[...,None])+np.maximum(g,4)*m[...,None]
    else: t.c=t.c*(1-m[...,None])+g*m[...,None]
    bars=np.maximum.reduce([np.clip(.5-t.d_box(*q)*2,0,1) for q in((4.4,0,5.5,16),(10.5,0,11.6,16),(0,4.4,16,5.5),(0,10.5,16,11.6))])*(np.maximum(np.abs(t.X-8),np.abs(t.Y-8))>3.4)
    t.em*=(1-bars[...,None]*.75); t.blend(bars,(40,42,44),.8)
for n,c,w_ in (("3",(255,255,250),"white"),("4",(255,214,84),"yellow"),("5",(110,226,255),"blue-white"),("6",(255,64,56),"red")):
    if n!="4": tx("+0~light%sa"%n,"barred lamp, on",w_+" glass, glows",lambda t,i,c=c:barlamp(t,c,1))
    tx("+a~light%sa"%n,"barred lamp, off",w_+" glass, dull",lambda t,i,c=c:barlamp(t,c,0))
def eye(t,c,on):
    t.fill((12,13,15)); [t.box(1,y,31,y+1.6,(96,112,120),1,.8) for y in(3,8,13,18,23,28)]; t.put(np.abs(t.d_box(3,3,29,29,3))-.9,(128,144,150),1.2,1); t.circ(16,16,9,(16,16,18),1,1.2); t.circ(16,16,7.4,[v*(.7 if on else .3) for v in c],1.6,4,glow=None)
    if on: d=np.hypot(t.X-15,t.Y-14.5); m=np.clip(.5-t.d_circ(16,16,7)*2,0,1)[...,None]; t.em=t.em*(1-m)+m*np.array(c)*np.clip(1.15-d/11,0,1)[...,None]
    t.circ(13.6,13,1.6,(255,255,255),a=.65 if on else .35)
for n,c,w_ in (("drkmtls3",(170,220,120),"green"),("drkmtls4",(180,80,226),"purple")): tx("+0~"+n,"round lamp in a dark louvred plate, on",w_+" glass, dark metal",lambda t,i,c=c:eye(t,c,1)); tx("+a~"+n,"round lamp in a dark louvred plate, off",w_+" glass, dull, dark metal",lambda t,i,c=c:eye(t,c,0))
def softl(t,c,k): d=np.maximum(np.abs(t.X-8),np.abs(t.Y-8)); t.em[:]=np.maximum(np.array(c)*(np.clip(1.25-d/9,.2,1)*k)[...,None],3)
tx("+0~generic86b","small light, on","green glass, glows",lambda t,i:softl(t,(60,255,160),1)); tx("+a~generic86b","small light, off","green glass, dim",lambda t,i:softl(t,(60,255,160),.55))
tx("~spotyellow","headlamp","warm yellow light, glows",lambda t,i:(softl(t,(255,226,140),1),t.em.__imul__(np.clip(1.5-np.hypot(t.X-8,t.Y-8)/7.5,.1,1)[...,None]))); tx("emerglight","emergency lamp","warm white light, glows",lambda t,i:(softl(t,(255,232,176),1),t.em.__imul__(np.clip(.5-t.d_box(3,4,13,12,1)*.6,.03,1)[...,None])))
def tubes(t,ys,c,on):
    t.fill((16,18,20)); paintm(t,(26,30,32)); t.box(.5,.5,t.w-.5,t.h-.5,None,.8,1.2,1)
    for y,r in ys:
        q=t.d_line(6,y,t.w-6,y,r*2); m=np.clip(.5-q*2,0,1); core=np.clip(1.2+q/r*-.0-np.abs(t.Y-y)/r*.7,.3,1); col=(np.array(c)*.75+64)*core[...,None]
        if on: t.em=t.em*(1-m[...,None])+np.clip(col,0,255)*m[...,None]
        else: t.c=t.c*(1-m[...,None])+col*.38*m[...,None]
        t.box(3,y-r,6.5,y+r,(120,126,128),1,1); t.box(t.w-6.5,y-r,t.w-3,y+r,(120,126,128),1,1)
tx("+0~light1","light with three tubes, on","glass tubes in dark metal, blue-white, glow",lambda t,i:tubes(t,[(6.5,2.6),(16,2.6),(25.5,2.6)],(120,220,255),1)); tx("+a~light1","light with three tubes, off","glass tubes in dark metal, blue, dull",lambda t,i:tubes(t,[(6.5,2.6),(16,2.6),(25.5,2.6)],(120,220,255),0)); tx("~light3e","light with two tubes","glass tubes in dark metal, green, glow",lambda t,i:tubes(t,[(4.6,2),(11.4,2)],(80,255,190),1))
# ---- buttons
def but(t,c,on):
    paintm(t,(104,110,100)); panel(t,.6,.6,31.4,31.4,None,.8,1.2,1); t.circ(16,16,10.6,(74,78,72),1.2,1.4); t.circ(16,16,8.8,(26,28,26),-.8,1); t.circ(16,16,7.8,[v*(.95 if on else .42) for v in c],2.2,4.5); (setattr(t,"em",np.maximum(t.em,np.array(c)*(np.clip(1.1-np.hypot(t.X-15,t.Y-14.6)/9,0,1)*np.clip(.5-t.d_circ(16,16,7.6)*2,0,1))[...,None])) if on else 0); t.circ(13,12.4,1.8,(255,255,255),a=.75 if on else .4); t.grime(.2)
for n,c,w_ in (("1",(70,215,84),"green"),("2",(238,44,38),"red"),("3",(244,206,48),"yellow")): tx("+0button"+n,"push button, ready","dark %s cap in grey-green metal"%w_,lambda t,i,c=c:but(t,c,0),n=="1"); tx("+abutton"+n,"push button, pressed","bright %s cap in grey-green metal"%w_,lambda t,i,c=c:but(t,c,1),n=="1")
# ---- screens and computers
def wire(t,f):
    paintm(t,(120,18,18)); t.box(.5,.5,47.5,47.5,None,1.2,2,3); crt(t,6,5,42,36,"off",0,(60,60,150),2); m=np.clip(.5-t.d_box(7,6,41,35,1.4)*2,0,1); ink=np.zeros_like(t.X)
    hh=lambda x,z:4.6*np.sin(x*.32+f*1.05+z*.4)*np.cos(z*.9-f*.6)+3
    for z in range(9):
        y0=33-z*2.3; s=1-z*.055
        xs=np.arange(-17,18,2.); 
        for a in range(len(xs)-1): ink=np.maximum(ink,np.clip(.5-t.d_line(24+xs[a]*s,y0-hh(xs[a],z),24+xs[a+1]*s,y0-hh(xs[a+1],z),.55)*2,0,1)*(1-z*.06))
        if z<8:
            for a in range(0,len(xs),2): ink=np.maximum(ink,np.clip(.5-t.d_line(24+xs[a]*s,y0-hh(xs[a],z),24+xs[a]*(s-.055),y0-2.3-hh(xs[a],z+1),.5)*2,0,1)*.8)
    t.em=np.maximum(t.em,(ink*m)[...,None]*np.array((96,110,255))); [t.box(9,8+k*2.2,14+k*2.4,8.9+k*2.2,(220,60,50),glow=(220,60,50)) for k in range(3)]; [led(t,10+k*4,41.5,k!=f,LEDS[k%3],.8) for k in range(5)]; t.grime(.12)
fr(0,"+0lab1_cmpm4 +1lab1_cmpm4 +2lab1_cmpm4","monitor with a moving landscape of lines","tube in a red case, blue lines on black",wire)
TEAL=(74,104,100)
def txt(col,case_,bez=4,b=6,line=None):
    def f(t,fr_): paintm(t,case_); t.box(.5,.5,t.w-.5,t.h-.5,None,1,2,2); crt(t,b,b,t.w-b,t.h-b,"text",fr_*2,col,bez-1.5); (t.put(np.abs(t.d_box(b+1,b+1,t.w-b-1,t.h-b-1,1))-.35,line,glow=line) if line else 0); t.grime(.12)
    return f
fr(0,"+0~lab_crt7 +1~lab_crt7","wall screen with running text","tube in a teal case, blue-white text",txt((150,170,255),TEAL)); fr(0,"+0~lab_crt8 +1~lab_crt8","small screen with running text","dark blue tube with a yellow edge",txt((130,140,255),(60,66,72),3,3.4,(170,160,60)))
def crt2(t,f):
    paintm(t,(44,52,58)); t.box(.4,.4,31.6,31.6,None,.8,1.2,1); crt(t,2.6,4,20.6,27,"text",f,(120,130,255),1.2); t.circ(26.4,5.5,2.4,(120,190,220),1,1.4); r=np.random.default_rng(3); [led(t,24+(k%3)*2.4,10.6+(k//3)*3,(k*5+f*3)%7<4,[LEDS[1],LEDS[2]][k//3>2],.75) for k in range(15)]; led(t,5+f*4,29.4,1,LEDS[1],.8)
fr(0,"+0~lab_crt2 +1~lab_crt2 +2~lab_crt2 +3~lab_crt2","small computer with screen and lamps","dark case, blue screen, green and amber lamps",crt2)
RED,NAVY=(116,22,20),(30,46,86)
def cab(col,rows):
    def f(t,fr_): paintm(t,col); panel(t,.6,.6,t.w-.6,t.h-.6,None,1.1,1.5,2); rack(t,rows,4,60,4,fr_,plate=(52,56,60))
    return f
fr(0,"+0lab1_comp9a +1lab1_comp9a +2lab1_comp9a","computer cabinet with screen, lamps blink","dark red case, dark panels",cab(RED,[(26,["crt:text"]),(16,["leds","leds"]),(12,["switches"]),(20,["leds"]),(14,["slot","label"]),(16,["vent"])])); fr(0,"+0lab1_comp9a2 +1lab1_comp9a2 +2lab1_comp9a2","computer cabinet with tape reels","dark blue case, dark panels",cab(NAVY,[(14,["label","slot"]),(28,["reel"]),(18,["leds","switches"]),(26,["crt:bars"]),(12,["keys"]),(10,["vent"])]))
def cside(t,c): paintm(t,c); panel(t,.6,.6,t.w-.6,t.h-.6,None,1,1.5,2); t.tone(.05,.03,14); t.grime(.25,(20,10,10),16)
tx("lab1_comp9e","side of the red computer cabinet","painted metal, dark red",lambda t,i:cside(t,RED)); tx("lab1_comp9e2","side of the blue computer cabinet","painted metal, dark blue",lambda t,i:cside(t,NAVY),1); tx("lab1_comp3f","plain desk plate","painted metal, near black, greenish",lambda t,i:(paintm(t,(32,42,42)),t.grime(.15)))
def c5(t,i): case(t,(46,52,54),0); crt(t,4,4,20,18,"off",0,(150,160,160),1.4); crt(t,4,24,20,38,"off",0,(150,160,160),1.4); [setattr(t,"em",np.maximum(t.em,np.clip(.5-t.d_box(4.6,y+.6,19.4,y+13.4,1)*2,0,1)[...,None]*np.array((150,162,164))*np.clip(1-(t.Y-y)/26,0,1)[...,None])) for y in(4,24)]; r=np.random.default_rng(4); module(t,"leds",22,4,30,20,r); module(t,"keys",22,23,30,38,r); module(t,"switches",3,42,29,50,r); module(t,"keys",3,52,29,61,r)
tx("~lab1_comp5","control panel with two small screens","dark metal, grey screens glow",c5)
def c8b(t,i): paintm(t,(26,34,36)); panel(t,.6,.6,47.4,127.4,None,1,1.5,2); t.seams(0,32,1,.6,.4); r=np.random.default_rng(6); [module(t,k,8,y,40,y+8,r) for k,y in(("leds",12),("switches",76))]; t.grime(.2)
tx("~lab1_comp8b","dark instrument column","metal, near black, a few lamps glow",c8b)
# ---- walls, floors, steel
def plainc(t,c,g): t.own("valve:lab1_w8a2",c,1,contrast=1.5,sat=.15,relief=.18); q=t.noise(24,.9); t.blend(smooth(.5,.75,q),np.array(c)*.86,g); t.blend(smooth(.55,.8,t.noise(16,.8)),np.array(c)*1.13,g); t.tone(.03,.05,40,1.2)
tx("crete1_wall01","plain cast concrete, spotted: floor, walls and ceiling of the rooms under the hall","concrete, brown-grey",lambda t,i:plainc(t,(134,126,118),.7)); tx("crete3_wall01","plain cast concrete, finer","concrete, warm grey",lambda t,i:plainc(t,(130,122,120),.3))
def crete32(t,i): plainc(t,(130,122,120),.3); t.runs(20,70,9,(84,72,62),.4,2.4); t.grime(.35,(76,68,60),26)
tx("crete3_wall02","the same concrete with water stains","concrete, warm grey",crete32)
def asph(t,i): t.own("rust:st_ballast",[(58,58,64),(74,73,74)][i],.5,contrast=.36,sat=.08,relief=.12); t.tone(.07,.04,44); (lambda m:(t.blend(m,(34,33,34),.8),setattr(t,"z",t.z-m*.6)))(smooth(.012,.003,np.abs(t.noise(40,1.3)-.5))*smooth(.5,.62,t.noise(40,1.3))) if i else 0
tx("out_pave1","road surface","asphalt, dark blue-grey",lambda t,i:asph(t,0)); tx("out_pave2","road surface with cracks","asphalt, dark grey",lambda t,i:asph(t,1),1)
def dirt(t,i):
    t.own("rust:st_dust",(72,55,47),1,contrast=1.6,sat=.4,relief=.4); s=t.noise(18,1.1,seed=77); t.mul(.8+.4*s); t.z+=s*2.4; g=t.noise(2.2,.5,seed=78); t.mul(1+(g-.5)*.4); t.z+=g*.4; r=np.random.default_rng(i*31+7)
    t.blend(smooth(.6,.8,t.noise(9,1,seed=90+i))*smooth(4,12,np.minimum(np.minimum(t.X,64-t.X),np.minimum(t.Y,64-t.Y))),(66,72,40),.55)
    for _ in range((6,2,5,1,0)[i]): x,y,q=r.uniform(10,54),r.uniform(10,54),r.uniform(1.6,4); t.circ(x+.6,y+.9,q+.5,(30,22,18),a=.6); t.circ(x,y,q,tuple(np.array((112,98,90))*r.uniform(.8,1.15)),1.8,q)
tx("-0out_dirt2 -1out_dirt2 -2out_dirt2 -3out_dirt2 -4out_dirt2","ground, five versions that share their edges (stones, moss, bare)","damp earth, dark brown",dirt)
def g012(t,i): t.own("rust:st_iron",(44,48,56),1,contrast=1.2,sat=.05,relief=.2); t.tone(.1,.08,20); t.rust(.42,11,(84,48,32)); t.wear(.3,(90,96,104)); t.grime(.3,(18,18,20),16)
tx("generic012","old steel girder; in the map the beams of the watchtower","steel, blue-black with rust",g012)
def g028(t,i): steelbase(t,(148,166,172),.3); k=.5+.5*np.sin(t.X/64*6.2832); k2=.5+.5*np.sin(t.X/128*6.2832*5+1); t.mul(.84+.24*k+.08*k2); t.grime(.12,(90,104,110),24)
tx("generic028","rounded steel casing","brushed steel, light blue-grey, upright sheen",g028); tx("generic027","steel casing; in the map the microscope","brushed steel, blue-grey",lambda t,i:(steelbase(t,(120,134,140),.4),t.tone(.05,.02,40),t.grime(.2,(70,80,84),24)),1)
def g108(t,i): paintm(t,(58,68,76)); t.put(np.abs(t.d_box(1.6,1.6,46.4,46.4))-.6,(92,108,116),.6,.8); t.tone(.06,.04,18); t.grime(.2)
tx("generic108a","dark plate with a thin edge","painted metal, dark blue-grey",g108)
def g77(t,i): t.own("rust:st_iron",(84,62,50),1,contrast=1.1,sat=.3,relief=.15); k=np.cos(t.Y/8*6.2832); t.z+=k*1.3; t.mul(1+k*.2); t.rust(.4,12,(104,62,38)); t.grime(.35,(26,20,18),12)
tx("generic77","ribbed sheet, roof of the watchtower","corrugated iron, rusty brown",g77)
def mw04(t,i): steelbase(t,(98,118,124),.4); t.mul(.86+.28*np.exp(-((t.X-40)/20)**2)); [t.circ(x,y,1.5,(18,22,24),-1.4,.8) for x in(*range(6,28,7),*range(70,96,7)) for y in range(6,128,7)]; [(t.circ(x,y,2.4,(58,72,78),.8,1.2),t.circ(x,y,1.4,(150,166,170),.8,1)) for x in(38,58) for y in range(12,128,26)]; t.runs(10,90,6,(60,60,56),.3); t.grime(.35,(34,42,44),20)
tx("metal_wall04","perforated wall plate with bolts","steel, blue-grey",mw04)
def drk(t,i):
    w,h=t.w,t.h; paintm(t,(38,46,48)); t.tone(.08,.06,16); 
    if i==1: t.put(np.abs(t.d_box(3,3,61,61,2))-1.4,(56,66,68),1.2,1.2)
    if i==2: t.put(np.abs(t.d_box(2.4,2.4,13.6,29.6,1.5))-1,(56,66,68),1,1)
    t.wear(.2,(70,80,82)); t.grime(.25,(14,18,18))
tx("drkmtlt_bord11 drkmtlt_bord12 drkmtlt_bord13","dark metal sheet (12, 13: with a raised edge): backs of machines, desks, edges","steel, near black, greenish",drk)
def blux(t,i): t.fill((104,126,136)); r=np.random.default_rng(12); k=r.uniform(.8,1.14,(10,10)); h=r.uniform(-8,8,(10,10,3)); a,b=(t.Y//8).astype(int)%10,(t.X//8).astype(int)%10; t.mul(k[a,b]); t.c+=h[a,b]; t.seams(8,8,.8,.4,.3); (t.box(-2,32,82,48,(70,92,108),-.6,1),t.seams(8,0,.8,.3,.3)) if i else 0; t.grime(.25,(56,64,66),18)
tx("lab1_bluxflr1 lab1_bluxflr1b","small floor tiles (b: with a channel)","glazed tiles, blue-grey, mixed",blux)
def speck(t,c,cs,step=0): t.fill(c); [t.blend(smooth(.72,.8,t.noise(1.1,.3)),q,.5) for q in cs]; t.tone(.04,.04,30); (t.seams(step,step,.7,.3,.22) if step else 0); t.grime(.15,tuple(v*.6 for v in c),22)
tx("lab1_grn1","speckled floor covering","linoleum, light green",lambda t,i:speck(t,(158,176,138),[(120,150,110),(196,204,170)])); tx("lab1_s_fl3b","speckled stone floor","terrazzo, tan",lambda t,i:speck(t,(140,124,90),[(104,90,64),(178,164,124),(120,110,96)],48))
tx("fifties_wall14a","plaster wall; in the map the walls of the toilet cubicle","rough plaster, sand yellow",lambda t,i:(speck(t,(200,178,122),[(168,144,96),(226,208,160)]),setattr(t,"z",t.z+t.noise(3,.6)*.8)))
def silob(t,i): paintm(t,(74,70,68)); t.tone(.08,.06,20); t.seams(128,128,1,.5,.35); t.scratches(10,18,.1); t.grime(.3,(38,34,32),20)
tx("c1a4_silo2b","silo block, plain","cast metal, dark grey-brown",silob)
tx("babtech_dr1c","light board; in the map the desk","painted board, cream",lambda t,i:(paintm(t,(204,192,154)),t.tone(.04,.04,10),t.grime(.15,(150,132,92),12)))
def b4c(t,i): paintm(t,(196,184,148)); t.box(.5,.5,31.5,31.5,None,.7,1.2,1); t.box(9,14,23,18,(120,110,86),-.8,1,1.5); t.grime(.2,(140,122,84),12)
tx("babtech_dr4c","light board with a grip slot; in the map the desk","painted board, cream",b4c,1)
def glassb(t,i): t.own("port:h9p_glass",[(76,104,116),(82,120,142)][i],1,contrast=.7,sat=.25,relief=0)
tx("glassblue1 glassblue2","window glass with slanting reflections","glass, grey-blue",glassb); tx("glass_bright","window glass, bright","glass, grey-blue",lambda t,i:t.own("port:h9p_glass",(104,132,140),1,contrast=.7,sat=.25,relief=0))
tx("stripes2","warning stripes","worn paint, yellow and black",lambda t,i:t.own("mer:stripes2",None,1,relief=.05)); tx("red","plain red; in the map the red telephone or lamp","paint, red",lambda t,i:t.fill((184,10,8))); tx("origin","tool texture, never drawn in a game","flat green with its name",lambda t,i:(t.fill((104,160,90)),t.text(8,8,"ORG",7,(240,250,236))))
tx("chromebar","chrome tube","chrome",lambda t,i:(t.fill((128,130,132)),t.mul(np.interp(t.Y,(0,3,5,7,9,12,16),(.35,1.1,1.75,1.5,.9,.6,.3)).astype(np.float32)),t.tone(.03,.02,20)))
def pipe(t,i): paintm(t,(66,68,70)); t.mul(np.interp(t.X,(0,5,16),(.6,1.35,.5)).astype(np.float32)); [t.circ(x,y,1.5,(10,10,11),-1,.8) for k,y in enumerate(range(4,80,8)) for x in((3,8,13) if k%2 else(5.5,10.5))]; t.grime(.3)
tx("trk_pipe","exhaust with holes","steel, dark grey",pipe)
# ---- barrels
def barrel(t,rust): 
    if rust: t.own("rust:st_rust",(112,48,28),1,contrast=.3,sat=.3,relief=.05); t.c[:]=(116,48,28); t.tone(.14,.1,12); t.blend(smooth(.62,.74,t.noise(9,1)),(62,66,48),.75)
    else: steelbase(t,(146,164,170),.7)
    h=t.h; [t.box(-1,y-2,t.w+1,y+2,None,1.6,1.8) for y in(3,h/3,h*2/3,h-3)]; (t.mul(.9+.22*np.sin(t.X/t.w*12.566)) if not rust else 0); t.runs(h/3,h*.5,5,(60,36,26) if rust else (110,112,108),.35); t.grime(.35,(40,26,18) if rust else (66,74,76),12)
def lid_(t,rust):
    barrel(t,rust); t.z*=0; t.box(0,0,48,48,(0,0,0),0,a=.45); m=np.clip(.5-t.d_circ(24,24,23)*2,0,1)
    k=T("k",48,48,t.key); (k.fill((116,48,28)),k.tone(.14,.1,12)) if rust else steelbase(k,(140,158,164),.6); t.c=t.c*(1-m[...,None])+k.c*m[...,None]; t.put(np.abs(t.d_circ(24,24,21.6))-1.2,None,1.6,1.2); t.circ(24,6.5,3,(150,150,140) if not rust else (120,96,60),1.4,1.4); t.circ(24,6.5,1.4,(30,30,28),-.8,.8); t.grime(.35,(40,26,18) if rust else (66,74,76),12)
tx("nwbarrel","barrel","steel, shiny blue-grey, ribbed bands",lambda t,i:barrel(t,0)); tx("barreltop","barrel lid with a bung","steel, blue-grey",lambda t,i:lid_(t,0)); tx("generic034","rusty barrel","painted steel, rusty red with green rests",lambda t,i:barrel(t,1)); tx("generic034a","rusty barrel lid with a bung","painted steel, rusty red",lambda t,i:lid_(t,1))
# ---- crates and cases
TARP=(88,86,48)
def tarp(t,full):
    w,h=t.w,t.h
    if not full: crate(t,(158,112,48),6,None)
    b=h+9 if full else h*.5; k=T("tarp",w,h,t.key+"t"); k.fill(TARP); n=k.noise(22,1.3,sx=1.6,sy=.6); k.z+=n*4; k.mul(.78+.44*n); edge=b+3*np.sin(t.X/w*6.2832*2)-(0 if full else 5*np.abs(np.sin(t.X/w*6.2832))); m=smooth(.6,-.6,t.Y-edge); t.c=t.c*(1-m[...,None])+k.c*m[...,None]; t.z=t.z*(1-m)+(k.z+2)*m; t.blend(smooth(5,0,t.Y-edge)*(1-m),(20,14,6),.5)
    if not full: [t.line(x,h*.5-6,x-2,h-5,1.1,(196,180,120),.8) for x in(w*.27,w*.77)]; t.box(-1,h-4,w+1,h-2,(150,150,146),1,.8)
    t.grime(.3,(44,38,18),12)
tx("crate09","crate under a tarpaulin: front","wood, yellow-brown; canvas, olive",lambda t,i:tarp(t,0)); tx("crate09c","crate under a tarpaulin: side","wood, yellow-brown; canvas, olive",lambda t,i:tarp(t,0)); tx("crate09b","crate under a tarpaulin: top","canvas, olive",lambda t,i:tarp(t,1))
def c13(t,i,ax="x",bar=True): crate(t,(160,112,48),7,None,slats=12); (t.box(4,44,92,48.6,(140,146,146),1.8,1.4,1) if bar else 0)
tx("crate13","tall crate: end with a steel band","wood, yellow-brown",c13); tx("crate10","tall crate: sides","wood, yellow-brown",lambda t,i:(crate(t,(160,112,48),8,None,False,[(48,35,"v",20)],slats=16),t.box(4,62,92,67,(140,146,146),1.8,1.4,1))); tx("crate12","tall crate: lid","wood, yellow-brown",lambda t,i:crate(t,(160,112,48),8,None,slats=16,ax="y"))
def milcase(t,c,kind,txt_=None):
    w,h=t.w,t.h; paintm(t,c); t.tone(.08,.05,14); d=t.d_box(2,2,w-2,h-2,1.5)
    if "x" in kind: [t.line(*q,3,None,1.6) for q in((6,6,w-6,h-6),(w-6,6,6,h-6))]; t.box(w*.3,h*.3,w*.7,h*.7,None,.6,1.4,2)
    if "l" in kind: t.box(w/2-5,2,w/2+5,11,(150,152,150),1.6,1.4,1); t.box(w/2-2.4,5,w/2+2.4,9,(40,42,42),-.8,.8)
    if "h" in kind: [t.box(x-7,h*.52,x+7,h*.66,(30,30,28),-1,1,1.5) for x in(w*.5,)]; t.line(w*.5-6,h*.56,w*.5+6,h*.56,1.6,(140,142,140),1.4)
    t.put(np.abs(d)-1.3,None,1.8,1.3); t.rivets([(x,y) for x in(4,w-4) for y in(4,h-4)],1.3)
    if txt_: [mark(t,"b",x,h*.3,6,(206,176,70)) for x in(w*.22,w*.5,w*.78)]
    t.wear(.4,tuple(min(255,v*1.5) for v in c)); t.grime(.4,tuple(v*.3 for v in c),12)
OLD=(70,70,44)
tx("xcrate10a","military case: end, pressed cross and latch","painted steel, dark olive",lambda t,i:milcase(t,OLD,"xl")); tx("xcrate10b","military case: side with stencil bars","painted steel, dark olive, yellow print",lambda t,i:milcase(t,OLD,"h",1)); tx("xcrate10c","military case: side","painted steel, dark olive",lambda t,i:milcase(t,OLD,"h")); tx("xcrate10d","military case: long side with latch","painted steel, dark olive",lambda t,i:milcase(t,OLD,"l"),1)
LAV=(122,128,148)
tx("xcrate9a","steel case: end, pressed cross and latch","steel, violet-grey",lambda t,i:milcase(t,LAV,"xl")); tx("xcrate9b","steel case: side with latch","steel, violet-grey",lambda t,i:milcase(t,LAV,"l")); tx("xcrate9c","steel case: plain side","steel, violet-grey",lambda t,i:milcase(t,LAV,"")); tx("xcrate9d","steel case: lid, pressed cross","steel, violet-grey",lambda t,i:milcase(t,LAV,"x"))
BLU=(36,96,148)
def unit(t,i):
    if i==0:
        paintm(t,BLU); panel(t,.6,.6,79.4,79.4,None,1,1.5,2); t.box(3,3,77,29,(206,212,208),.5,1,1); r=np.random.default_rng(5); module(t,"gauge",5,5,24,20,r); [ (t.box(x,6,x+12,16,(28,34,40),-.8,1,1),t.line(x+2,13,x+9,8,.7,(240,90,60))) for x in(27,42)]; module(t,"switches",57,5,75,18,r); [mark(t,"b",x,24,6,(24,60,110)) for x in(20,40,60)]; [vent(t,x,34,x+21,75,4,(44,112,166)) for x in(5,29.5,54)]; t.box(4,72,76,77,(28,76,118),.8,1)
    elif i<3: paintm(t,(156,150,140)); t.tone(.08,.05,20); panel(t,.6,.6,79.4,79.4,None,.9,1.5,2,4); (vent(t,18,16,62,40,5,(134,128,120)) if i==1 else 0); [t.box(x,71,x+14,78,(20,20,20),-1,1,1) for x in(8,58)]; t.scratches(14,20,.16); t.rust(.2,10)
    else: paintm(t,BLU); panel(t,.6,.6,79.4,79.4,None,1,1.5,2); t.box(13,13,67,67,(150,146,138),-1.4,1.6,1); g=np.sin(t.X*3.1416*.8)*np.sin(t.Y*3.1416*.8); t.mul(1+g*.05*(t.d_box(13,13,67,67)<0)); [t.screw(x,y,1.6) for x in(6,74) for y in(6,74)]
    t.wear(.35,(170,180,184)); t.grime(.35,(36,40,40),16)
tx("xcrate1a xcrate1b xcrate1c xcrate1d","power unit: front with instruments and louvres, side with a vent, plain side, top with an inset plate","painted metal, blue; sides grey-beige",unit)
def cage(t,i):
    w,h=t.w,t.h; t.fill((16,17,18)); [t.box(x,y,x+q,y+q*.7,c,.0) for x,y,q,c in((w*.1,h*.5,w*.34,(66,50,30)),(w*.5,h*.56,w*.4,(48,44,38)),(w*.3,h*.2,w*.4,(36,34,32)))] if i<2 else 0; t.tone(.2,.2,8); 
    for q,n in((t.X,w),(t.Y,h)): d=np.abs((q%8)-4); m=np.clip(.5-(d-.75)*2,0,1); t.blend(m,(150,164,166)); t.z=np.where(d<.75,1.2-d*.6,t.z)
    for a,b,c,d_ in((0,0,w,4),(0,h-4,w,h),(0,0,4,h),(w-4,0,w,h),*(((w/2-2,0,w/2+2,h),) if w>70 else ())): t.box(a,b,c,d_,(134,150,154),2,1.4)
    t.wear(.3,(200,208,208)); t.grime(.35,(40,44,40),12); t.rust(.22,8)
tx("xcrate7a xcrate7b xcrate7c","transport cage: long side, end, top","steel wire and frame, light grey, dark inside",cage)
OL=(74,78,46)
def ammo(t,i):
    w,h=t.w,t.h; paintm(t,OL); panel(t,.6,.6,w-.6,h-.6,None,1.1,1.4,1.5)
    if i==0: t.box(-1,6,w+1,7.4,(36,38,22),-.8,.8); mark(t,"c",24,19,16,(206,176,80),.9)
    if i==1: t.box(12,6.5,36,9.5,(52,54,32),1.6,1.2,1.4)
    if i>=2: t.box(5,3,11,13,(52,54,32),1.4,1.2,1); t.box(6.5,11,9.5,14,(130,130,108),.8,.8); mark(t,"d",8,23,5,(206,176,80)) if i==2 else 0
    t.wear(.4,(120,122,96)); t.grime(.35,(30,30,16),8)
tx("ammo01 ammo02 ammo03 ammo04","ammunition box: front, lid, both ends","painted steel, dark olive, yellow marking",ammo)
# ---- doors
GG=(116,136,124)
def c1a0(t,i): paintm(t,GG); panel(t,1.5,1.5,62.5,110.5,None,1,1.5,2); panel(t,8,8,56,90 if i==0 else 104,None,.6,1.4,2,4); (hazard(t,2,97,62,109,8) if i==0 else (t.box(40,56,52,76,(44,48,48),1,1.2,1),module(t,"keys",41.5,63,50.5,75,np.random.default_rng(1)),t.box(42,58,50,61,(120,40,30),0,glow=(230,70,50)),t.put(np.abs(t.d_box(14,14,50,40,2))-.5,(176,164,84)))); t.runs(8,60,6,(84,100,92),.3); t.wear(.3,(168,184,170)); t.grime(.3,(58,68,58),20); t.rust(.1)
tx("c1a0b_dr3a c1a0b_dr3b","heavy laboratory door: left leaf with a warning band, right leaf with a keypad","painted steel, grey-green",c1a0)
def blast(t,i): paintm(t,(120,22,22)); t.tone(.1,.05,20); [panel(t,x,2,x+59,126,None,1.4,2.2,3) for x in(3,66)]; t.text(64,28,"CAUTION",24,(236,226,216),"sign"); t.text(64,54,"BLAST DOOR",14,(236,226,216)); hazard(t,0,84,128,126,14,(222,216,206),(120,22,22)); t.seam("x",64,2,1.6,.7); t.wear(.3,(190,120,110)); t.grime(.45,(40,10,10),18)
tx("c2a2_dr","blast door in two leaves","painted steel, dark red, red-white stripes",blast)
# ---- office, small things
def dsk1(t,i): wood(t,(84,56,30),1,.8,1); t.box(0,0,32,48,None,.5,1); t.grime(.3,(30,18,8),12)
tx("fifties_dsk1","desk side","wood, dark brown",dsk1); tx("fifties_dsk5a","office metal; in the map the shelves","painted metal, dark olive-grey",lambda t,i:(paintm(t,(68,66,54)),t.grime(.12))); tx("fifties_dsk5b","office metal; in the map the round table","painted metal, grey",lambda t,i:(paintm(t,(122,120,122)),t.grime(.12)))
def d5dx(t,i): paintm(t,(122,120,122)); t.box(.5,.5,31.5,15.5,None,.9,1.2,1); t.box(10,6,22,8.6,(176,178,178),1.3,1.1,1); t.box(12,9,20,10,(40,40,42),a=.5); t.grime(.15)
tx("fifties_dsk5dx","desk drawer","painted metal, grey, steel handle",d5dx); tx("fiftsfile2b","filing cabinet: side","painted metal, warm grey",lambda t,i:(paintm(t,(116,112,108)),t.grime(.2)))
BR=(46,34,24)
def trsh(t,i):
    w,h=t.w,t.h; t.fill(BR); t.tone(.1,.12,10); 
    if i==1: k=T("k",w,h,"trshwood"); wood(k,(92,46,26),1,.6,1); m=np.clip(.5-t.d_box(4,4,28,44,1)*2,0,1); t.c=t.c*(1-m[...,None])+k.c*m[...,None]; t.put(t.d_box(4,4,28,44,1),None,-.8,1)
    if i>=2: t.poly([(6,2),(26,2),(29,14),(3,14)],(70,38,22),1.2); t.poly([(8,3.6),(24,3.6),(26.6,12.6),(5.4,12.6)],(48,26,16),-.6); (t.text(16,8.4,"PUSH",7,(222,200,130)) if i==3 else 0)
    t.wear(.2,(110,90,66)); t.grime(.25,(16,10,6),8)
tx("pfab_trsh1a pfab_trsh1b pfab_trsh1c pfab_trsh1d","litter bin: plain sheet, wood-panelled body, lid, lid marked PUSH","plastic, dark brown; wood panel",trsh)
def pot(t,i): t.fill(CLAY); t.tone(.06,.05,12); t.circ(16,16,13.6,(46,32,24),-1.6,1.8); q=t.noise(2.6,.6); m=np.clip(.5-t.d_circ(16,16,13)*2,0,1); t.c=t.c*(1-m[...,None]*(.5-.9*(q-.5))[...,None]*.9); t.z+=q*1.2*m
tx("prefab_pot1","flower pot from above, with earth","terracotta rim, dark soil",pot); tx("generic039","clay flower pot: side","terracotta, red-brown",lambda t,i:(t.fill(CLAY),t.tone(.1,.05,14),t.grime(.3,(84,36,18),10)))
def conv(t,i): t.fill((34,35,37)); k=np.cos(t.X/4*6.2832); t.z+=k*.8; t.mul(1+k*.12); t.box(-2,-2,130,3,(60,62,64),1.2,1.2); t.box(-2,61,130,66,(60,62,64),1.2,1.2); t.box(58,-2,70,66,(24,25,27),.8,1.2); [t.box(61,y,67,y+4.4,(98,100,100),1,1,1) for y in range(1,64,8)]; t.grime(.3,(60,56,48),12)
tx("scroll_conv3","conveyor belt, moves","ribbed rubber, black, a chain across",conv)
def und(t,i): paintm(t,(40,50,54)); [t.box(x,-2,x+7,66,(54,66,70),1.8,1.6) for x in(4,38)]; [t.line(0,y,64,y,q,(58,70,74),1.6) for y,q in((12,5),(34,3),(52,6))]; t.wear(.3,(96,110,114)); t.grime(.5,(14,18,20),10)
tx("train_und2","underside of a vehicle: beams and pipes","steel, blue-black",und)
def seat(t,i): t.fill((40,40,42)); t.tone(.08,.1,10,1); [t.box(4,y,60,y+6,None,1.4,2.4,2.5) for y in(4,11,18,25)]; t.put(np.abs(t.d_box(1.5,1.5,62.5,30.5,3))-.8,(56,56,58),1,1); t.grime(.25,(16,16,18),9)
tx("trk_seat","truck: seat with cross seams","leatherette, black",seat)
def surf(t,i):
    t.fill((110,190,226)); k=(t.Y/160)[...,None]; t.c=(np.array((84,150,206))*(1-k)+np.array((180,224,236))*k).astype(np.float32); n=t.noise(14,1.1); yw=lambda x:92-54*np.exp(-((x-44)/40)**2)+10*np.sin(x*.045); top=yw(t.X)+(n-.5)*10; m=smooth(-.5,.5,t.Y-top); dep=np.clip((t.Y-top)/80,0,1); st=np.sin((t.X*.35+t.Y*.8)*.35+n*6)*.5+.5; c=np.array((40,150,170))*(1-dep[...,None])+np.array((14,70,112))*dep[...,None]; c=c*(.85+.35*st[...,None]); t.c=t.c*(1-m[...,None])+c*m[...,None]
    fo=smooth(12,0,np.abs(t.Y-top-4))*smooth(.35,.6,t.noise(5,.8)); t.blend(fo,(244,250,250)); t.blend(smooth(128,150,t.Y+n*18),(236,246,248),.9); t.poly([(70,104),(120,88),(128,86),(122,93),(76,109)],(244,190,60)); t.line(74,106,124,88,1.4,(200,60,50)); kk=(30,34,44); t.poly([(92,97),(96,84),(104,80),(108,92),(105,94),(102,87),(98,97)],kk); t.poly([(97,85),(95,70),(102,66),(108,72),(105,82)],(206,70,50)); t.line(99,71,84,76,3,kk); t.line(105,71,118,64,3,kk); t.circ(101,61,4.6,kk); t.text(80,16,"PARADISE BAY",20,(255,255,250),"slab"); t.text(80,147,"RIDE THE LAST WAVE",12,(20,60,96)); t.edge_dark(3,.25)
tx("poster10","poster: surfer on a wave","printed paper, blue and green",surf)
# ---- see-through mesh
def mesh(t,i):
    A=np.zeros_like(t.a); w,h=t.w,t.h; t.fill([(150,146,128),(136,138,132),(150,156,156)][i])
    def dia(st,wd):
        nonlocal A
        for sg in(1,-1): d=np.abs(((t.X+sg*t.Y)%st)-st/2); mm=d<wd; A=np.maximum(A,mm*1.); t.z=np.where(mm,1-d*.7,t.z)
    if i==0: dia(16,1.25)
    if i==1: dia(8,.72); [ (lambda d:(globals(),t.put(d,(150,152,148),2,2)))(q) for q in(t.d_box(-9,0,5,192),t.d_box(251,0,265,192),t.d_box(-9,0,265,4),t.d_box(-9,188,265,192))]; A=np.maximum(A,((t.X<5)|(t.X>251)|(t.Y<4)|(t.Y>188))*1.)
    if i==2:
        for q in(t.X,t.Y): d=np.abs(((q-4)%12.571)-6.2855); q2=(q>4)&(q<92); mm=(d>5.3)&q2; A=np.maximum(A,mm*1.); t.z=np.where(mm,.9,t.z)
        e=np.minimum(np.minimum(t.X,96-t.X),np.minimum(t.Y,96-t.Y)); A=np.maximum(A,(e<6)*1.); t.z=np.where(e<6,1.6*smooth(0,1.2,e)*smooth(6,4.6,e),t.z); [t.circ(x,y,1.1,(24,26,26),-.8,.6) for q in range(3,96,6) for x,y in((q,3),(q,93),(3,q),(93,q))]
    t.a=A.astype(np.float32); t.tone(.08,.06,10); t.rust(.3,7)
tx("{chainlink","chain-link mesh, see-through","wire, grey-tan",lambda t,i:mesh(t,0)); tx("{fence","fence of fine mesh in a frame, see-through","galvanised steel, grey",lambda t,i:mesh(t,1)); tx("{gratestep3","grating in a punched frame, see-through; in the map the basket of the crane or lift","steel, light grey",lambda t,i:mesh(t,2))
