"""the list of textures: tx(names, what it is, material and colour, painter, guess) ; painter(t, i): i = the name's place in its list"""
import json,re
from texkit import *
NEED=json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)),"names.json")))
import sys
D={}; OF={}
def tx(names,what,mat,fn,guess=0,frames=0):
    names=names.split()
    g=sys._getframe(1).f_globals; mod=g["__name__"]
    for i,n in enumerate(names):
        assert n.lower() not in D,n+" is defined twice"
        OF[n.lower()]=mod; D[n.lower()]=(n,what,mat,fn,guess,(i if frames else None),i)
def paint(n):
    nm,what,mat,fn,guess,fr,i=D[n.lower()]; _,w,h,_m=NEED[n.lower()]
    t=T(nm,w,h,re.sub(r"^[+-][0-9a-j]","",nm.lower())); fn(t,i); return t
