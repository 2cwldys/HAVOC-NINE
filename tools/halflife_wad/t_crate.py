from reg import *
from t_arch import paintm,wood,planks,steelbase
def crate(t,col,frame=8,brace="x",metal=False,lab=None,slats=16,ax="x",stencil=(44,34,24),dark=.0):
    """a wooden crate face: boards, a frame round them, a brace"""
    w,h=t.w,t.h; wood(t,col,1 if ax=="x" else 0,.8,.9); planks(t,slats,ax,gap=.9); f=frame; fc=tuple(np.array(col)*1.12)
    if brace:
        k=T("b",w,h,t.key+"b"); wood(k,fc,0,.8,.8); L=[(f,f,w-f,h-f),(w-f,f,f,h-f)] if brace=="x" else [(f,h-f,w-f,f)] if brace=="/" else [(0,h/2,w,h/2)]
        for q in L: d=t.d_line(*q,f); m=np.clip(.5-d*2,0,1)[...,None]; t.put(np.abs(d)-.4,(26,18,10),a=.5); t.c=t.c*(1-m)+k.c*m; t.z=np.where(d<0,1.6*smooth(0,-1,d),t.z)
    fr=T("f",w,h,t.key+"f"); wood(fr,fc,0,.8,.8); fv=T("f",w,h,t.key+"f"); wood(fv,fc,1,.8,.8); d=t.d_box(f,f,w-f,h-f); up=(np.minimum(t.X,w-t.X)<f)&(np.minimum(t.X,w-t.X)<=np.minimum(t.Y,h-t.Y)); m=(d>0)
    t.put(np.abs(d)-.5,(20,14,8),a=.6); 
    if metal: fr.fill((112,114,112)); fr.tone(.06,.05,12); fv.c=fr.c
    t.c=np.where((m&up)[...,None],fv.c,np.where(m[...,None],fr.c,t.c)); t.z=np.where(m,1.9*smooth(0,1.2,d)*smooth(0,1,np.minimum(np.minimum(t.X,w-t.X),np.minimum(t.Y,h-t.Y))),t.z)
    t.rivets([(x,y) for x in(f/2,w-f/2) for y in(f/2,f*1.6,h-f*1.6,h-f/2)]+[(x,y) for y in(f/2,h-f/2) for x in(w/2,)],1.1,(74,70,64) if not metal else (150,150,146))
    for x,y,s,z in lab or (): mark(t,s,x,y,z,stencil,.8)  # marks, no words: the map mirrors many faces
    if dark: t.mul(1-dark)
    t.grime(.35,(52,36,20),14); t.wear(.12,(196,168,124))
def lid(t,col,frame=8,metal=False,slats=16,lab=None): crate(t,col,frame,None,metal,lab,slats,"y")
OAK,PINE,DARK,GREY=(150,110,68),(176,136,88),(112,80,50),(132,118,98)
for n,wh,mt,fn,g in (
 ("bcrate09a","crate with steel edges: front","wood, brown, steel frame",lambda t,i:crate(t,OAK,7,None,True,[(32,27,"d",13),(32,47,"b",12)]),1),
 ("bcrate09b","the same: lid","wood, brown, steel frame",lambda t,i:lid(t,OAK,7,True),1),
 ("bcrate09c","the same: side","wood, brown, steel frame",lambda t,i:crate(t,OAK,7,None,True),1),
 ("bcrate16","small crate, all sides","wood, light brown",lambda t,i:crate(t,PINE,6,"x",slats=12),1),
 ("bcrate18","crate, all sides","wood, dark brown",lambda t,i:crate(t,DARK,7,"/"),1),
 ("crate02b","crate with an X brace","wood, brown",lambda t,i:crate(t,OAK,8,"x"),0),
 ("crate03","crate side","wood, light brown",lambda t,i:crate(t,PINE,7,"/"),0),
 ("crate06","crate side with an arrow mark","wood, light brown",lambda t,i:crate(t,PINE,7,None,False,[(32,32,"v",15)]),0),
 ("crate21","small crate, side","wood, reddish brown",lambda t,i:crate(t,(152,98,62),6,"/",slats=12),0),
 ("crate23","small crate, lid","wood, reddish brown",lambda t,i:lid(t,(152,98,62),6,slats=12),0),
 ("crate22","crate, side","wood, reddish brown",lambda t,i:crate(t,(152,98,62),8,None,False,[(32,32,"o",13)]),0),
 ("crate25","crate, lid","wood, reddish brown",lambda t,i:lid(t,(152,98,62),8),0),
 ("crate24","large crate, end","wood, light brown",lambda t,i:crate(t,PINE,9,"x"),0),
 ("crate27","large crate, long side","wood, light brown",lambda t,i:crate(t,PINE,9,None,False,[(64,48,"d",22),(26,48,"v",13),(102,48,"v",13)]),0)):
    tx(n,wh,mt,fn,g)
# ---- steel boxes
OLIVE=(94,98,62)
def cont(t,i):
    w,h=t.w,t.h; t.own("mer:crate02",(92,100,66),2 if i<2 else 2,contrast=.0,sat=0,relief=0); paintm(t,(92,100,66)); k=np.sign(np.sin(t.X/16*6.2832)); t.z+=blur((k>0)*2.,.6) if i!=1 else 0
    if i==1: t.seams(64,0,1.4,1,.5); [t.box(x+6,8,x+58,h-8,None,.8,1.4,2) for x in range(0,w,64)]
    t.put(-t.d_box(6,6,w-6,h-6),(74,82,54),0); t.z=np.where(t.d_box(6,6,w-6,h-6)>0,2.4*smooth(0,1.4,t.d_box(6,6,w-6,h-6)),t.z)
    if i==0: t.box(78,36,178,90,(92,100,66),.8,1); mark(t,"d",128,63,21,(214,208,172));
    if i==2: t.seam("x",64,2,2,.8); [t.line(x,8,x,120,2.4,(150,152,140),1.8) for x in(44,84)]; [t.box(x-4,60,x+4,68,(150,152,140),2,1.2) for x in(44,84)]; mark(t,"d",25,30,12,(214,208,172))
    t.wear(.3,(146,150,124)); t.grime(.4,(46,46,28),24); t.rust(.3,12)
tx("c3a1_crate1 c3a1_crate2 c3a1_crate3","large supply container: long side, roof, doors","painted steel, olive",cont)
def dump(t,i):
    w,h=t.w,t.h; paintm(t,(52,92,72))
    if i: [t.box(x,8,x+7,h-6,None,2,1.8,1) for x in range(12,w-8,24)]; t.box(-2,-2,w+2,8,(46,80,62),2,1.6); t.box(-2,h-6,w+2,h+2,(42,74,58),1.4,1.4)
    else: t.fill((58,60,62)); t.tone(.05,.05,12); t.box(2,2,30,30,None,1,2,2); t.box(8,-2,12,34,None,1,1.4)
    if i==1: t.box(20,32,60,58,(214,210,196),a=.95); mark(t,"o",40,45,9,(38,60,48)); [mark(t,"b",x,45,5,(150,40,30)) for x in(26,54)]
    t.wear(.3,(120,150,132)); t.grime(.45,(36,42,30),14); t.rust(.38,9)
tx("xcrate2c","dumpster: lid","plastic, dark grey",lambda t,i:dump(t,0)); tx("xcrate2e","dumpster: side with label","painted steel, green",lambda t,i:dump(t,1)); tx("xcrate2f","dumpster: end","painted steel, green",lambda t,i:dump(t,2))
def spec(t,i,col,kind,edge=(150,154,156)):
    """transport box with steel edges; kind: v slits, b grip, n number, t lid"""
    w,h=t.w,t.h; paintm(t,col); e=5
    if "s" in kind: # window with bars
        t.box(14,12,w-14,h*.55,(20,22,24),-1.6,1.4,2); [t.line(x,12,x,h*.55,1.8,edge,1.6) for x in np.arange(19,w-14,7)]
    if "h" in kind: [t.circ(x,y,1.9,(14,14,14),-1.2,.8) for x in np.arange(16,w-12,8) for y in np.arange(14,h*.5,8)]
    if "l" in kind: t.box(w*.2,h*.64,w*.8,h*.86,(222,216,196),.3,.5); t.text(w/2,h*.71,"LIVE SPECIMEN",w*.078,(150,36,26)); t.text(w/2,h*.8,"DO NOT OPEN",w*.066,(40,40,40))
    if "b" in kind: t.box(w*.3,h*.68,w*.7,h*.8,(46,48,50),-1,1,2); t.line(w*.33,h*.74,w*.67,h*.74,2.4,edge,1.8)
    if "t" in kind: t.box(12,12,w-12,h-12,None,1,1.6,3); t.box(w*.35,h/2-3,w*.65,h/2+3,edge,1.4,1.2,2)
    if "c" in kind: hazard(t,e,h-15,w-e,h-e-2,6)
    if "v" in kind: [t.box(12,y,w-12,y+2,(24,26,28),-1,.8) for y in np.arange(12,h*.5,5)]
    if "n" in kind: mark(t,"s",w/2,h*.42,h*.27,(230,226,206))
    d=t.d_box(e,e,w-e,h-e); m=d>0; t.put(np.abs(d)-.4,(18,18,18),a=.5); t.blend(m*1.,edge,.95); t.z=np.where(m,1.8*smooth(0,1.2,d),t.z); t.rivets([(x,y) for x in(2.6,w-2.6) for y in(2.6,h*.33,h*.67,h-2.6)]+[(w/2,2.6),(w/2,h-2.6)],1,(190,192,190))
    t.wear(.3,(196,198,194)); t.grime(.3,(56,54,46),14); t.rust(.12,8)
B8=(186,184,170)
for n,wh,k,c,cl in (("xcrate6c","end with slits","v",(120,122,120),"painted steel, grey"),("xcrate8","front with slits","vb",B8,"painted steel, cream"),("xcrate8b","end with a mark","n",B8,"painted steel, cream"),("xcrate8c","lid","t",B8,"painted steel, cream")):
    tx(n,"transport box: "+wh,cl+", steel edges",lambda t,i,k=k,c=c:spec(t,i,c,k),1)
def card(t,i):
    t.own("valve:cardbox1",None,1,relief=.05); 
    if i==0: mark(t,"v",16,14,9,(70,44,22)); t.box(0,28,32,29,(110,74,40),a=.7)
    else: t.box(-1,12,33,20,(196,170,122),.3,.5,a=.85); t.box(-1,15.6,33,16.4,(90,58,30),-.4,.4,a=.7)
    t.grime(.2,(90,60,32),8)
tx("cardbox4 cardboxtop2","cardboard box: side, taped top","cardboard, brown",card)
