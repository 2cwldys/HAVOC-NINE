from reg import *
from t_arch import paintm
OL=(86,90,58); SAND=(170,150,110); WHEEL=(40,40,40)
def age(t,rust=.18): t.wear(.35,(150,150,122)); t.grime(.4,(56,50,34),16); t.rust(rust,9)
def wheel(t,x,y,r,rim=(120,120,112),hub=.55):
    t.circ(x,y,r,WHEEL,1.6,2); t.put(np.abs(t.d_circ(x,y,r*.82))-.4,(24,24,24),-.6); t.circ(x,y,r*hub,rim,1.2,1.6); t.circ(x,y,r*hub*.72,None,-1.2,1.4); t.circ(x,y,r*.16,(90,90,84),1.4,1.4)
    t.rivets([(x+np.cos(a)*r*hub*.5,y+np.sin(a)*r*hub*.5) for a in np.arange(0,6.28,1.257)],max(.7,r*.055),(60,60,58))
def tside(t,i):
    paintm(t,OL); [t.seam("x",x,1,.7,.4) for x in(179,230,276,322)]; t.box(-2,8,370,9,(70,74,48)); [t.box(x,16,x+16,28,None,1.2,1.4,2) for x in(192,212,286)]; mark(t,"d",255,23,10,(214,208,176)); t.box(-2,40,370,42,(60,64,42),-1,1)
    t.box(60,68,368,96,(30,30,26),-1.6,2); t.box(90,86,340,93,(52,50,46),1.2,1.6); [t.box(x,86,x+5,93,(40,38,36),1,1) for x in range(90,340,9)]
    [wheel(t,x,79,11.5,(92,96,66),.68) for x in range(128,318,27)]; wheel(t,103,69,8,(92,96,66),.7); wheel(t,335,67,9,(92,96,66),.7)
    for x in range(92,356,33): panel(t,x,46,x+32,68,None,1.4,1.6,1,3)
    age(t)
def ttop(t,i):
    paintm(t,OL); t.seams(0,76,1,.5,.35); t.seam("x",96,1,.3,.2)
    [vent(t,x,14,x+34,44,4,(84,88,58)) for x in(52,106)]; panel(t,54,54,138,88,None,1,1.4,2,5); panel(t,84,186,110,220,None,1.4,2,3,4); t.box(88,190,106,196,(40,52,56),-.8,1,1); [t.box(x,238,x+10,246,(196,190,160),1,1.4,2) for x in(52,130)]; [panel(t,x,60,x+22,96,None,1,1.4,2) for x in(18,152)]
    t.rivets([(x,y) for x in(20,172) for y in range(110,270,20)],1.3,(116,120,84)); age(t,.12)
def ttur(t,i):
    paintm(t,OL); t.seam("y",152,1,.6,.35); 
    for x,y,r in((42,95,22),(97,62,25)): t.circ(x,y,r,None,1.8,2.4); t.circ(x,y,r-5,None,-.8,1.4); t.circ(x,y,r-7,None,1.2,2); t.box(x-7,y-2,x+7,y+2,(70,74,48),1.4,1.2,1.5); [t.box(x+np.cos(a)*(r-2.6)-1.6,y+np.sin(a)*(r-2.6)-1.6,x+np.cos(a)*(r-2.6)+1.6,y+np.sin(a)*(r-2.6)+1.6,(44,60,66),.4,.6) for a in np.arange(.4,6.28,1.05)]
    panel(t,84,88,108,127,None,1.2,1.6,2,4); t.box(14,14,50,30,None,1,1.6,2); t.box(52,192,76,204,(52,54,40),-1,1.4,2); t.rivets([(x,y) for x in(8,120) for y in range(12,184,16)],1.2,(116,120,84)); age(t,.12)
def trear(t,i): paintm(t,OL); t.seams(0,48,1,.7,.4); [vent(t,x,31,x+52,45,3.5,(84,88,58)) for x in(20,104)]; t.box(78,30,98,46,None,1,1.4,2); [t.circ(x,38,2.6,(170,40,30),1,1.4) for x in(14,162)]; [t.box(x,62,x+12,76,(70,72,48),1.6,2,3) for x in(46,118)]; t.box(-2,58,178,59,(50,54,36)); [t.circ(x,15,5,(34,32,28),-1.2,1.6) for x in(60,116)]; age(t)
def ttrak(t,i): t.fill((34,32,30)); [(t.box(1,y+1,31,y+10.6,(74,72,68),1.8,1.6,1.5),t.box(12,y+3,20,y+9,(58,56,52),1.4,1.4,1),t.circ(5,y+6,1.6,(24,24,22),-.8,.8),t.circ(27,y+6,1.6,(24,24,22),-.8,.8)) for y in(0,12,24,36)]; t.wear(.5,(150,148,140)); t.grime(.6,(92,76,50),7); t.rust(.3,6)
for n,w_,f in (("tankside","tank: hull side with track wheels, turret side above","tside"),("tanktop","tank: deck, barrel","ttop"),("tanktur","tank: turret roof with hatches","ttur"),("tankrear","tank: rear","trear")): tx(n,w_,"painted steel, olive",globals()[f])
tx("tanktrak","tank: track links","steel, dark, muddy",ttrak)
CAR=(162,142,102)
def s2(t,i):
    paintm(t,CAR); t.box(-2,37,258,39,None,.8,1.2); t.box(-2,66,258,69,(120,104,74),-1,1.2); t.box(0,82,256,112,(56,50,40),-.6,1.4)
    t.poly([(76,36),(110,11),(136,11),(136,36)],(28,38,42),-1.6); t.poly([(142,36),(142,11),(180,10),(180,36)],(28,38,42),-1.6); t.poly([(186,36),(186,10),(224,9),(238,36)],(28,38,42),-1.6); [t.line(x,34,x+14,13,2.4,(190,210,214),a=.3) for x in(100,152,196)]
    [t.seam("x",x,1,.8,.55) for x in(80,139,183)]; [t.box(x,44,x+9,47,(60,56,48),1.4,1.2,1) for x in(127,171)]; t.box(3,50,12,58,(224,216,184),.8,1,1.5); t.box(244,50,250,62,(168,40,30),.8,1,1); mark(t,"d",110,58,7,(66,58,40))
    for x in(44,197): t.circ(x,86,29,(30,28,24),-1.6,2); wheel(t,x,87,24.5,(112,106,88),.55)
    age(t,.14)
def b2(t,i): paintm(t,CAR); t.box(8,14,56,36,(28,38,42),-1.4,1.4,2); t.line(18,33,30,17,3,(190,210,214),a=.3); t.box(2,40,62,60,None,1,1.4,1.5); t.box(24,46,40,50,(60,56,48),1.2,1.2,1); [t.box(x,46,x+6,57,(168,40,30),.8,1,1) for x in(2.5,55.5)]; t.box(-1,66,65,84,(84,84,78),1.6,2,2); t.box(22,74,42,83,(222,216,190),.5,.6); t.text(32,78.5,"H9-009",5,(30,30,30)); t.box(-1,88,65,112,(50,46,38),-.5,1); age(t,.14)
def f2(t,i): paintm(t,CAR); t.box(5,11,59,33,(28,38,42),-1.4,1.4,2); t.line(16,30,30,14,3,(190,210,214),a=.3); t.line(20,32,34,25,1,(20,20,20),.6); t.line(36,32,50,25,1,(20,20,20),.6); vent(t,16,46,48,61,3.4,(120,106,78),True); [(t.circ(x,53,5.6,(110,108,96),1,1.4),t.circ(x,53,4.2,(236,232,206),.6,1.6)) for x in(9,55)]; t.box(-1,63,65,78,(84,84,78),1.6,2,2); t.box(22,66,42,75,(222,216,190),.5,.6); [mark(t,"b",x,70.5,2.6,(30,30,30),1) for x in(26,32,38)]; t.box(-1,82,65,96,(50,46,38),-.5,1); age(t,.14)
def h2(t,i): paintm(t,CAR); t.box(6,6,58,58,None,1.2,2.4,3); vent(t,18,40,46,50,3.4,(130,114,82)); t.seam("y",0,1,.7,.5); age(t,.12)
def r2(t,i): paintm(t,CAR); [t.box(x,4,x+4,92,None,1.2,1.6,2) for x in(10,22,38,50)]; age(t,.1)
for n,w_,f in (("trk2_side","field car: side with doors and wheels",s2),("trk2_back","field car: back",b2),("trk2_front","field car: windscreen, grille and lamps",f2),("trk2_hood","field car: bonnet",h2),("trk2_roof","field car: roof",r2)): tx(n,w_,"painted steel, sand colour",f,1)
def bed(t,i): paintm(t,(86,88,78)); [t.box(x,-2,x+6,98,None,1.6,1.8,1) for x in range(5,80,16)]; t.scratches(16,26,.2); age(t,.22)
def bump(t,i):
    if i==0: paintm(t,(150,154,154)); t.box(-1,5,97,27,None,1.8,3,3); t.box(-1,13,97,18,(60,62,62),-1,1.4); [t.circ(x,15.5,2.4,(120,122,120),1,1.4) for x in(12,84)]; t.grime(.3)
    else: paintm(t,(92,94,92)); t.box(-1,6,193,48,None,1.6,2.4,2); hazard(t,2,12,190,30,10); [(t.box(x,34,x+14,44,(170,40,30),.8,1,1.5),t.box(x+16,34,x+26,44,(220,150,50),.8,1,1.5)) for x in(8,158)]; t.box(76,34,116,46,(222,216,190),.5,.6); [mark(t,"b",x,40,4,(30,30,30),1) for x in(84,96,108)]; t.box(-1,50,193,64,(44,44,42),-.6,1.2); age(t)
def tire(t,i): t.fill((34,33,32)); wheel(t,32,32,31,(108,108,92),.56); [t.line(32+np.cos(a)*27.5,32+np.sin(a)*27.5,32+np.cos(a)*31,32+np.sin(a)*31,1.2,(20,20,20),-.8) for a in np.arange(0,6.28,.196)]; t.grime(.45,(92,78,54),9)
def tread(t,i): t.fill((36,35,34)); [(t.box(x,-1,x+6,5.4,(56,54,52),1.6,1.2,1),t.box(x+4,6.4,x+10,17,(56,54,52),1.6,1.2,1)) for x in range(-4,68,8)]; t.grime(.5,(92,78,54),6)
tx("trk_bed","truck: load bed and frame","ribbed steel, green-grey, scratched",bed); tx("trk_bumper","truck: bumper","steel, light grey",lambda t,i:bump(t,0)); tx("flatbed_bumper","lorry: rear bumper with lamps and warning stripes","painted steel, grey",lambda t,i:bump(t,1))
tx("trk_tire","truck: wheel","rubber, black, olive-grey rim",tire); tx("trk_tread","truck: tyre tread","rubber, black, dusty",tread)
def btile(t,i): paintm(t,(104,106,72)); q=t.noise(22,1.2); t.blend(smooth(.56,.58,q),(74,78,50),.8); t.blend(smooth(.36,.34,q),(132,120,82),.8); panel(t,.5,.5,63.5,63.5,None,1,1.4,1); t.rivets([(x,y) for x in(5,59) for y in(5,32,59)],1.3,(120,122,88)); age(t,.12)
tx("brdly_btile1","armour plate; in the map the body of the jeep","painted steel, green camouflage",btile)
