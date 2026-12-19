"""Mine windlass, banked forge and smith's field shop."""
from random import choice, uniform
from math import sin, cos, pi
from forms import (Batch, rot, material, oak, timber, board, dark, shadow, iron, steel, bronze,
                   brass, leather, charcoal, copper, cloth, tile, stone, limestone, plaster, slate)
from .joinery import (plinth, blocks, arch, pitched, lantern, window, walnut, oiled, umber,
                      ashlar, mortar, fired, cedar)
from .estates import gables, stack
from .yard import crate, barrel, woodpile, band, hemp, hematite, ironstone
from .markets import counter

embers=material('Hot embers','e84e19',8,.02,.77)
hot=material('Heated billet','ffa546',1,.08,.45)
black=material('Hammer scale','403631',1,.59,.51)


def wheel(b,x,y,z,r):
    axis=rot(pi/2,'Y')
    for j in range(10):
        a=j*pi/5
        c,d=y+cos(a)*r,z+sin(a)*r
        b.rod((x,y,z),(x,c,d),r*.073,oak,8,r*.058)
        b.rod((x-.067,c,d),(x+.081,c,d),r*.023,iron,6)
    for s in (-1,1):
        b.hoop((x+s*.032,y,z),r,r*.059,timber,axis,28,6)
        b.hoop((x+s*.029,y,z),r*1.074,r*.027,iron,axis,28,6)
    b.rod((x-.134,y,z),(x+.139,y,z),r*.152,walnut,12)
    b.rod((x-.145,y,z),(x+.158,y,z),r*.064,steel,12)


def mine(w):
    w.section('Shaft head and sorting yard')
    b,t=Batch(),Batch()
    b.box((0,.218,.042),(2.276,1.916,.058),shadow)
    for s in (-1,1):
        for k in range(3):
            b.box((0,.201+s*.69,.098+k*.14),(1.773,.168,.133),choice((walnut,timber,oak)))
            b.box((s*.835,.203,.115+k*.14),(.164,1.696,.133),choice((oak,oiled,timber)))
        for j in range(6):
            b.box((s*(.749+j*.218),.256,.089),(.211,2.719,.192),choice((board,oak,oiled)))
        for k in (-1,1):
            b.beam((s*1.095,.211+k*1.192,.117),(s*1.095,.252,3.134),.181,timber)
            b.box((s*1.095,.211+k*1.125,.211),(.326,.337,.466),choice(ashlar))
            b.beam((s*1.086,.213+k*.919,1.016),(s*1.086,.222+k*.136,1.842),.119,oak)
        b.box((s*1.095,.211,1.109),(.126,2.041,.153),oak)
        b.box((s*1.095,.211,2.893),(.213,1.195,.125),walnut)
        b.beam((s*1.089,.241,2.421),(s*.609,.224,3.094),.119,oiled)
        for k in range(3):
            b.hoop((s*1.091,.238,2.661+.056*k),.252,.032,hemp,n=14,tube=5)
    b.box((0,.233,3.119),(2.756,.224,.244),walnut)
    for i in range(6):
        b.box((0,-.731-.149*i,.091),(1.963,.146,.19),choice((oak,board,timber)))
    bin=Batch()
    crate(bin,0,0,.024,.969,.612,.541)
    for i in range(30):
        bin.blob((uniform(-.381,.381),uniform(-.214,.214),uniform(.44,.576)),
                 (.123,.099,.089),choice((hematite,ironstone,slate)),.238,1)
    bin.into(b,(-1.044,-1.467,0),.19)
    barrel(b,1.421,-1.416,0,.822)
    # Twin drums guide a continuous fall to the reinforced skip.
    t.rod((-1.43,.204,2.418),(1.612,.204,2.418),.134,walnut,16)
    wheel(t,1.394,.204,2.418,.683)
    for i in range(23):
        t.hoop((-.421+i*.038,.204,2.418),.148,.022,hemp,rot(pi/2,'Y'),17,5)
    for i in (-1,1):
        t.rod((.271*i,.053,2.403),(.271*i,.053,1.329),.024,hemp,8)
        for j in (-1,1):
            t.rod((.271*i,.053,1.338),(.309*i,.05+j*.26,1.012),.021,iron,9)
    crate(t,0,.053,.597,.721,.524,.417)
    for x in (-.299,.299):t.box((x,-.237,.797),(.053,.024,.42),iron)
    lantern(t,-1.077,-.11,1.966)
    cover=Batch()
    pitched(cover,2.641,1.314,3.191,.628,cedar,.126,.183)
    gables(cover,2.67,1.347,3.174,.648,board)
    cover.into(t,(0,.222,0))
    w.add('headframe',b)
    w.add('mine-winches',t)


def anvil(b,x,y,z):
    block=Batch()
    block.lathe((0,0,0),[(0,.208),(.253,.189),(.53,.177),(.546,.184)],timber,17)
    for h in (.088,.442):block.hoop((0,0,h),.192,.019,band,n=18,tube=6)
    block.box((0,0,.592),(.372,.251,.081),iron)
    block.box((0,0,.815),(.428,.156,.066),steel)
    block.lathe((-.02,0,.592),[(0,.155,.1),(.061,.106,.074),(.123,.093,.048),
                              (.167,.158,.072),(.199,.193,.083)],black,12,smooth=True)
    block.rod((.164,0,.776),(.427,0,.802),.074,iron,13,.011,True)
    block.box((-.132,0,.849),(.041,.042,.004),shadow)
    block.into(b,(x,y,z),.185)


def forge(w):
    w.section('The ironworks')
    b,f,t=Batch(),Batch(),Batch()
    rear=Batch()
    plinth(rear,3.769,2.299,.144)
    rear.into(b,(0,.913,0))
    for j in range(7):
        base=Batch()
        blocks(base,0,0,-.15,3.864,.24,.274,1,.529)
        base.into(b,(0,-.494-.264*j,0))
    f.box((0,1.917,1.291),(3.771,.146,2.417),plaster)
    for s in (-1,1):
        for y in (-1.996,-.175,1.881):
            f.box((s*1.798,y,1.228),(.153,.163,2.512),timber)
            f.box((s*1.798,y,.233),(.259,.291,.389),stone)
            f.beam((s*1.789,y,1.899),(s*1.21,y,2.309),.115,oak)
        side=Batch()
        side.box((0,-1.791,.683),(2.024,.149,1.237),mortar)
        blocks(side,0,-1.868,.151,2.041,1.144,.091,5)
        side.box((0,-1.839,1.334),(2.079,.238,.086),oiled)
        side.into(f,(0,.898,0),s*pi/2)
        f.box((s*1.795,0,2.39),(.185,4.221,.178),walnut)
        f.box((0,s*1.961,2.373),(3.862,.148,.151),timber)
        f.beam((s*1.795,-1.32,2.286),(s*1.794,-1.976,1.772),.104,oak)
    # A recessed fire bed inside the masonry hood.
    f.box((-.669,1.159,.428),(1.71,1.123,.678),mortar)
    for s in (-1,1):
        x=-.669+s*.68
        f.box((x,1.162,1.246),(.287,1.071,1.093),mortar)
        blocks(f,x,.644,.608,.333,1.16,.215,6,.33,fired)
    blocks(f,-.669,.546,.086,1.772,.649,.151,3,.34,fired)
    f.box((-.669,.944,1.428),(1.163,.18,1.048),shadow)
    arch(f,-.669,.556,1.427,.521,.245,stone,.332)
    f.box((-.669,1.195,2.192),(1.719,1.222,.473),slate)
    t.lathe((-.669,1.156,2.331),[(0,1.201,.894),(.974,.455,.455)],slate,4,rot(pi/4))
    stack(t,-.669,1.156,3.02,1.593)
    for _ in range(51):
        f.blob((uniform(-1.169,-.171),uniform(.544,.9),uniform(.761,.899)),
               (.119,.097,.092),choice((black,charcoal,hot,embers,embers)),.272,1)
    f.box((-.649,.418,.886),(.066,.862,.059),hot,rot(.187))
    f.box((-.78,-.132,.881),(.067,.479,.057),iron,rot(.187))
    anvil(f,-.337,-1.719,.102)
    counter(f,1.091,-.428,.944,.901,.623)
    for k in range(4):
        f.rod((.81+k*.18,-.768,.991),(.81+k*.18,-.213,.991),.019,oak,8)
        f.box((.81+k*.18,-.223,.993),(.143,.068,.089),choice([iron,steel,bronze]))
    barrel(f,1.084,-1.398,.138,.9,False)
    woodpile(f,-1.328,-.789,.109,.673)
    lantern(f,-1.735,-1.989,1.981)
    roof=Batch()
    gables(roof,3.747,2.349,2.43,1.179,plaster)
    pitched(roof,3.804,2.358,2.477,1.182,umber,.19,.207)
    roof.into(t,(0,.929,0))
    # Thin lean-to leaves the work apron and anvil visible.
    for i in range(20):
        t.box(((i-9.5)*.196,-.815,2.558),(.188,1.279,.077),choice(cedar),rot(.236,'X'))
    t.box((0,-1.398,2.388),(4.01,.092,.125),walnut)
    w.add('forge-base',b)
    w.add('forge-work',f)
    w.add('forge-roof',t)


def make(w):
    mine(w)
    forge(w)
