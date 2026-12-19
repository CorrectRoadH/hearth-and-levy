"""Working yards, stores and assembled scaffolds for the settlement."""
from math import sin, cos, pi
from random import choice, uniform
from forms import (Batch, Vector, rot, stone, slate, iron, steel, bronze, brass, timber, oak, board, dark, leather,
                   team, cloth, bark, shadow, charcoal, grain, honey, ore, copper, material)
from .joinery import plinth, ashlar, mortar, oiled, walnut

hemp = material("Hemp rope", "b7915c", 3)
band = material("Barrel band", "574c40", 1, .63, .47)
lichen = material("Weathered schist", "74705e", 7)
hematite = material("Hematite", "6a3b27", 1, .51, .61)
ironstone = material("Ironstone", "936338", 7, .12)
damp = material("Water", "40554f", 0, .23, .17)


def barrel(b,x,y,z=0,s=1,lid=True):
    c=Batch()
    profile=[(0,.247),(.062,.263),(.38,.302),(.694,.264),(.764,.246)]
    c.lathe((0,0,0),profile,dark,18)
    for i in range(18):
        a=(i+.036)*pi/9
        t=(i+.964)*pi/9
        points=[(cos(v)*(r+.008),sin(v)*(r+.008),h) for h,r in profile for v in (a,t)]
        c.add(points,[(j,j+1,j+3,j+2) for j in range(0,8,2)],choice((oak,board,oiled,timber)))
    for h,r in ((.09,.279),(.32,.31),(.568,.29),(.71,.269)):
        c.lathe((0,0,h),[(-.028,r),(-.019,r+.007),(.019,r+.007),(.028,r)],band,18,caps=False)
    c.lathe((0,0,.757),[(0,.242),(.012,.243)],oak if lid else damp,n=18)
    for j in range(-2,3):
        if lid:c.box((j*.082,0,.77),(.005,.474-.048*j*j,.008),dark)
    c.hoop((0,0,.769),.239,.015,timber,n=18,tube=5)
    c.verts=[Vector(v)*s for v in c.verts]
    c.into(b,(x,y,z),uniform(-.42,.42))


def crate(b,x,y,z=.0,w=.68,d=.45,h=.47):
    for xx in (-.46*w,.46*w):
        for yy in (-.44*d,.44*d):
            b.box((x+xx,y+yy,z+h*.5),(.065,.067,h+.013),timber)
    b.box((x,y,z+.036),(w,d,.078),oak)
    for n in range(3):
        height=z+.13+n*(h-.145)/2
        for j in (-1,1):
            b.box((x,y+j*d*.5,height),(w+.043,.036,h*.211),choice((board,oak,oiled)))
            b.box((x+j*w*.5,y,height),(.038,d,h*.211),choice((board,oak)))
    for j in (-1,1):
        for k in (-1,1):
            b.rod((x+j*w*.449,y-d*.565,z+h*.879),(x+j*w*.449,y-d*.51,z+h*.879),.012,iron,7)


def woodpile(b,x,y,z,s=1):
    for row in range(4):
        for n in range(5-row):
            dx=(n-(4-row)*.5)*.229*s
            dz=(row*.202+.14)*s
            a=y-uniform(.39,.54)*s
            b.rod((x+dx,a,z+dz),(x+dx,y+.47*s,z+dz),.112*s,choice((bark,dark,walnut)),13,.104*s)
            b.rod((x+dx,a-.006,z+dz),(x+dx,a+.004,z+dz),.089*s,board,13)
            b.rod((x+dx,a-.008,z+dz),(x+dx,a-.002,z+dz),.054*s,oak,11)
    for v in (-1,1):
        b.rod((x+v*.586*s,y,z-.07),(x+v*.543*s,y,z+.59*s),.063,timber,10)


def pennant(b,x,y,z,height=2.5,wide=1.04):
    b.rod((x,y,z),(x,y,z+height),.036,oak,12,.026,True)
    b.lathe((x,y,z+height),[(-.04,.041),(.01,.072),(.082,.06),(.187,.002)],brass,12,smooth=True)
    def point(u,v,extra=0):
        return (x+wide*u,y+.098*sin(u*9+v*1.32)*u+extra,z+height-.084-.53*v-.162*u+.035*sin(8*u+v))
    b.patch(22,6,point,team,True)
    for v in (0,.941):
        b.patch(22,1,lambda s,t:point(s,v+t*.057,-.006),brass,True)
    for u in (.19,.24,.57):
        b.patch(2,6,lambda s,t:point(u+s*.028,t,-.009),cloth,True)


def scaffold(w):
    w.section("Building site")
    sill,b=Batch(),Batch()
    plinth(sill,3.17,2.38,.23)
    w.add("site-sill",sill)
    for sign in (-1,1):
        for x in (-1.63,-.55,.54,1.63):
            b.rod((x,sign*1.294,-.25),(x,sign*1.294,2.796+uniform(-.111,.21)),.052,bark,10,.044)
            for z in (.32,1.425,2.49):
                b.lathe((x,sign*1.294,z),[(-.048,.068),(.048,.068)],hemp,n=10)
        for z in (.34,1.426,2.475):
            b.rod((-1.758,sign*1.33,z),(1.758,sign*1.33,z),.052,timber,10)
        for i in range(3):
            b.box((0,sign*(1.21+i*.144),1.497),(3.51,.137,.057),choice((oak,board,timber)))
        for x in (-1,1):
            b.beam((x*1.61,sign*1.381,.35),(x*.52,sign*1.381,1.409),.06,board)
            b.beam((x*1.563,sign*1.386,2.42),(x*.51,sign*1.386,1.485),.054,oak)
        for z in (.343,1.41,2.48):
            b.rod((sign*1.663,-1.45,z),(sign*1.663,1.45,z),.049,oak,10)
    for x in (-.3,.117):
        b.beam((x,-1.93,-.13),(x,-1.419,2.04),.063,timber)
    for i in range(9):
        b.rod((-.35,-1.875+i*.047,.088+i*.204),(.164,-1.875+i*.047,.088+i*.204),.025,board)
    w.add("site-scaffold",b)
    goods=Batch()
    woodpile(goods,0,.17,-.057)
    for j in range(7):
        for k in range(2):
            goods.box((-.26+k*.368,-.805,.023+j*.141),(.346,.464,.133),choice(ashlar),rot(uniform(-.043,.043)))
    w.add("site-material",goods)
    flag=Batch()
    pennant(flag,0,0,0,1.89,.9)
    w.add("flag",flag)


def outcrop(w):
    w.section("Exposed seams")
    for mineral in (False,True):
        b=Batch()
        palette=(lichen,slate,ironstone,hematite) if mineral else ashlar
        for i in range(14):
            a=i*2.3996
            r=(i/14)**.6*1.35
            s=uniform(.41,.81)*(1-.42*r)
            x,y=r*sin(a),r*cos(a)
            h=s*(1.654 if i<5 else 1.021)
            basis=rot(.91)@rot(-.34+uniform(-.14,.14),'X')
            b.blob((x,y,h*.36-.13),(s*1.1,s*.78,h),choice(palette),.22,2,basis)
            if mineral and i<8:
                for j in range(5):
                    b.blob((x+s*uniform(-.42,.44),y+s*uniform(-.32,.53),h*1.15-.12),
                           (s*.174,s*.196,s*.24),choice((ironstone,copper,hematite)),.36,2,basis)
        for n in range(47):
            a=2.3996*n
            s=uniform(.042,.158)
            r=uniform(1.11,1.654)
            b.blob((r*cos(a),r*sin(a),s*.42-.03),(s,s*.82,s*.89),choice(palette),.29,1)
        w.add("iron-lode" if mineral else "stone-bank",b,.008)


def make(workshop):
    scaffold(workshop)
    outcrop(workshop)
