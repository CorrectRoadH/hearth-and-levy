"""Watch post, curtain, guard hall and archery butts."""
from math import pi, cos, sin
from random import choice, uniform
from forms import (Batch, rot, board, bronze, brass, team, cloth, shadow, iron, steel, dark,
                   timber, oak, plaster, stone, leather, grain, honey, limestone, slate)
from .joinery import (plinth, blocks, pitched, window, lantern, entrance, mortar, walnut, oiled, ashlar, cedar, umber)
from .yard import barrel, crate, pennant, hemp
from .estates import gables
from .civic import round_tower
from .fields import fence
from .markets import madder
from . import stockade


def arms(b,x,y,z):
    for i in range(7):
        X=x+(i-3)*.19
        h=z+uniform(1.873,2.294)
        b.rod((X,y-.128,z),(X,y,h),.024,oiled,8)
        b.lathe((X,y,h),[(0,.026),(.087,.024),(.143,.051),(.339,.002)],steel,6)
    for s in (-1,1):
        b.box((x+.689*s,y,z+.678),(.083,.117,1.419),walnut)
        b.box((x+.689*s,y,z+.089),(.125,.47,.117),oak)
    for dh in (.236,1.224):b.box((x,y-.081,z+dh),(1.503,.113,.106),timber)
    for j in (-1,0,1):
        p=(x+j*.454,y-.221,z+.614)
        b.lathe(p,[(-.021,.246),(.018,.25),(.051,.172),(.066,.086)],team,24,rot(pi/2,'X'))
        b.hoop(p,.244,.021,bronze,rot(pi/2,'X'),24,6)
        b.blob((p[0],p[1]-.065,p[2]),(.079,.056,.079),steel,0,1,smooth=True)


def barracks(w):
    w.section('Guard hall')
    b,f,t=Batch(),Batch(),Batch()
    plinth(b,4.463,3.256,.416)
    f.box((0,0,1.518),(4.393,3.239,2.392),mortar)
    for k in range(4):
        face=Batch()
        width=3.271 if k%2 else 4.416
        y=-2.178 if k%2 else -1.607
        blocks(face,0,y,.431,width,2.218,.184,9,.529)
        for z in (.681,2.591):face.box((0,y-.086,z),(width+.108,.167,.108),limestone)
        if not k:
            entrance(face,0,y-.149,.252,1.229,1.483,True)
            lantern(face,.859,y-.219,2.119)
        else:
            for s in (-1,1):window(face,width*s*.216,y-.147,1.655,.413,.988,False)
        for s in (-1,1):face.box((s*(width*.5-.124),y-.061,1.533),(.214,.258,2.269),slate)
        face.into(f,angle=k*pi/2)
    arms(f,-1.587,-1.995,.081)
    barrel(f,1.177,-1.998)
    crate(f,1.913,-1.959)
    gables(t,4.476,3.321,2.692,1.484)
    pitched(t,4.512,3.36,2.711,1.501,umber)
    for s in (-1,1):
        p=Batch()
        gables(p,1.223,1.65,2.68,.711)
        pitched(p,1.282,1.672,2.701,.712,cedar,.126)
        p.into(t,(s*1.644,-1.386,0),pi/2)
    pennant(t,0,-1.323,3.041,2.246,1.019)
    w.add('barracks-base',b)
    w.add('barracks-hall',f)
    w.add('barracks-roof',t)


def range_yard(w):
    w.section('Archery butts')
    b,t=Batch(),Batch()
    fence(b,0,1.996,4.565,pi,1.186,6)
    for s in (-1,1):fence(b,s*2.292,.116,3.849,s*pi/2,.94,4)
    for i in (-1,0,1):
        x=i*1.486
        for s in (-1,1):
            b.beam((x+s*.469,.839,-.105),(x+s*.107,1.206,1.837),.083,timber)
        b.beam((x,1.863,-.078),(x,1.118,1.516),.079,timber)
        # Bind a coiled straw boss to the trestle. Only shots resolved
        # in the running world add shafts to these faces.
        b.rod((x,1.215,1.171),(x,.931,1.171),.579,grain,64,smooth=True)
        bands=[choice((honey,hemp,grain)) for j in range(14)]
        for j in range(9):
            b.hoop((x,.924,1.171),.434+.016*j,.009,bands[j],rot(pi/2,'X'),59,6)
        for j in range(11):
            b.hoop((x,.946+.025*j,1.171),.578,.014,bands[13-j],rot(pi/2,'X'),57,5)
        lay=[uniform(-.037,.037) for j in range(10)]
        for j in range(14):
            a=(j+.5)*pi/7+lay[j%10]
            def loop(r,y):
                return (x+r*cos(a),y,1.171+r*sin(a))
            b.sweep([loop(r,y) for r,y in ((.453,.953),(.456,.906),(.574,.909),
                     (.596,.932),(.596,1.207),(.572,1.227),(.478,1.227))],.0071,hemp,7)
        for j,r in enumerate((.431,.355,.272,.189,.106)):
            y=.914-j*.009
            b.rod((x,y,1.171),(x,y-.014,1.171),r,cloth if j%2 else madder,56)
        for sx in (-1,1):
            for sz in (-1,1):
                b.rod((x+sx*.281,.902,1.171+sz*.281),(x+sx*.281,.889,1.171+sz*.281),.009,brass,10)
    for x in (-2.138,-.714):
        for y in (-1.899,-.963):t.box((x,y,1.087),(.087,.093,2.399),walnut)
    roof=Batch()
    pitched(roof,1.686,1.216,2.199,.534,cedar)
    roof.into(t,(-1.406,-1.407,0))
    barrel(t,-1.8,-1.506)
    crate(t,-1.062,-1.405)
    pennant(t,2.223,-1.814,.026,2.977,.862)
    w.add('bow-yard',b)
    w.add('bow-shed',t)


def defences(w):
    w.section('Watchtower')
    b,f,t=Batch(),Batch(),Batch()
    b.lathe((0,0,-.456),[(0,1.274),(.609,1.274),(.911,1.161)],stone,24)
    round_tower(f,0,0,.233,1.049,4.631,18)
    entrance(f,0,-1.087,.164,.796,1.327,True)
    lantern(f,.646,-.926,1.966)
    for i in range(6):
        a=i*pi/3
        t.box((.839*cos(a),.839*sin(a),5.533),(.098,.098,1.459),oak,rot(a))
    for j in range(8):
        r=1.409-.164*j
        t.lathe((0,0,6.103+j*.197),[(0,r),(.042,r),(.256,r-.218)],choice(umber),16)
    pennant(t,0,0,7.294,1.598,.881)
    w.add('tower-sill',b)
    w.add('tower-shaft',f)
    w.add('tower-watch',t)
    w.section('Curtain wall')
    b,f,t=Batch(),Batch(),Batch()
    plinth(b,1.844,1.176,.281)
    f.box((0,0,1.067),(1.846,1.076,1.663),mortar)
    for j in (-1,1):
        blocks(f,0,j*.511,.263,1.889,1.589,.173,6)
        t.box((0,j*.588,1.913),(1.892,.291,.154),limestone)
        for s in (-1,1):
            t.box((s*.466,j*.569,2.219),(.547,.279,.473),choice(ashlar))
            t.box((s*.466,j*.569,2.491),(.601,.339,.104),stone)
            t.box((s*.466,j*.591,1.694),(.218,.215,.437),limestone,rot(-j*.27,'X'))
    for j in range(6):t.box(((j-2.5)*.309,0,1.879),(.294,.882,.109),stone)
    w.add('wall-sill',b)
    w.add('wall-face',f)
    w.add('wall-battlement',t)


def make(w):
    barracks(w)
    range_yard(w)
    defences(w)
    stockade.make(w)
