"""Three domestic traditions and two larger households, in build order."""
from math import pi, sin, cos
from random import choice, uniform
from forms import (Batch, oak, plaster, timber, board, marble, tile, terracotta, cream, iron, bronze,
                   stone, dark, rot, clay, slate, brass, cloth, team, shadow)
from .joinery import (blocks, plinth, entrance, window, lantern, pitched, pot, arch, fired, umber, cedar,
                      lime, walnut, mortar, ashlar, oiled, sandstone)
from .yard import barrel, woodpile, pennant, crate
from .homes import planter


def gables(b, width, depth, eave, rise, colour=lime, frame=True):
    for side in (-1,1):
        g=Batch()
        g.pierce([(-depth/2,0,eave-.1),(0,0,eave+rise-.055),(depth/2,0,eave-.1)],(0,.132,0),colour)
        if frame:
            g.box((0,-.05,eave-.055),(depth+.1,.134,.14),walnut)
            for dx in (-1,1):
                g.beam((dx*depth*.48,-.049,eave-.019),(0,-.049,eave+rise-.119),.127,timber,.131)
                g.beam((dx*depth*.275,-.043,eave),(0,-.043,eave+rise*.72),.095,oak,.093)
            g.box((0,-.055,eave+rise*.44),(.127,.148,rise*.93),walnut)
        g.into(b,(width*side/2,0,0),pi/2*side)


def stack(b,x,y,z,h=1.77):
    b.box((x,y,z+h*.5),(.53,.53,h),mortar)
    for k in range(4):
        f=Batch()
        blocks(f,0,-.275,z,.57,h,.077,int(h/.166),.279,fired)
        f.into(b,(x,y,0),k*pi/2)
    for a,sz in [(-.114,.65),(.01,.59),(.12,.668)]:
        b.box((x,y,z+h+a),(sz,sz,.119),sandstone)
    for s in (-1,1):
        b.lathe((x+s*.156,y,z+h+.14),[(0,.137),(.271,.099),(.289,.119),(.34,.119),(.34,.073),(.241,.075)],tile,16)


def column(b,x,y,z,h,r,m=marble):
    """Tapered shafts with a torus, necking, echinus and square abacus."""
    b.box((x,y,z+r*.23),(3.02*r,3.02*r,.46*r),m)
    profile=[(.36*r,1.35*r),(.52*r,1.45*r),(.81*r,1.36*r),(.93*r,1.08*r),
             (1.02*r,r),(.34*h,.982*r),(.72*h,.898*r),(h-1.26*r,.829*r),
             (h-1.22*r,.946*r),(h-1.09*r,.946*r),(h-1.06*r,.826*r),
             (h-.89*r,.826*r),(h-.58*r,1.29*r),(h-.33*r,1.4*r)]
    b.lathe((x,y,z),profile,m,22,smooth=True)
    b.box((x,y,z+h-.19*r),(2.94*r,2.94*r,.414*r),m)
    b.hoop((x,y,z+.57*r),1.38*r,.075*r,m,n=22,tube=5)


def classical(w,roman):
    title='villa' if roman else 'cottage'
    w.section('Tile roof villa' if roman else 'Courtyard cottage')
    base,wall,top=Batch(),Batch(),Batch()
    plinth(base,3.17,2.79,.244)
    col=clay if roman else lime
    # Recess the street facade to make a shaded loggia. The Greek
    # house has a return wing and the Roman house a tiled portico.
    wall.box((0,.462,1.292),(3.051,1.77,2.178),col)
    for s in (-1,1):
        g=Batch()
        g.box((0,-1.533,.431),(1.84,.109,.34),sandstone)
        window(g,0,-1.534,1.534,.544,.684)
        g.into(wall,(0,.462,0),s*pi/2)
    rear=Batch()
    for x in (-.791,.791):window(rear,x,-1.362,1.539,.527,.652)
    rear.into(wall,angle=pi)
    entrance(wall,-.153 if roman else -.656,-.44,.244,.911,1.33,True)
    if roman:
        for x in (-1.405,-.537,.537,1.405):column(wall,x,-1.277,.245,1.954,.092)
        for x in (-1.067,.876):
            window(wall,x,-.433,1.44,.379,.67,False)
        wall.box((0,-1.274,2.29),(3.071,.269,.235),cream)
        for i in range(19):
            wall.box((-.1*15+i/6,-1.421,2.285),(.083,.058,.135),terracotta)
        gables(wall,3.05,2.707,2.402,.733,plaster,False)
        pitched(top,3.094,2.727,2.438,.721,fired,.183,.18)
        pot(wall,(.873,-1.054,.245),.281,tile)
        pot(wall,(1.279,-.775,.245),.212,terracotta)
    else:
        wing=Batch()
        wing.box((.983,-.85,1.36),(1.103,1.017,2.251),lime)
        window(wing,.975,-1.369,1.506,.451,.695,False)
        wing.into(wall)
        for x in (-1.426,.259):column(wall,x,-1.25,.245,1.956,.075,sandstone)
        wall.box((-.497,-1.243,2.217),(2.067,.179,.148),timber)
        for j in range(6):
            wall.beam((-1.481+.32*j,-1.41,2.24),(-1.481+.32*j,-.351,2.371),.085,oak)
        top.box((0,.444,2.445),(3.255,1.985,.165),lime)
        top.box((.922,-.841,2.465),(1.306,1.161,.14),cream)
        for s in (-1,1):
            top.box((s*1.461,.433,2.643),(.138,1.899,.342),lime)
            top.box((0,s*.904+.444,2.658),(3.055,.137,.319),lime)
        for i in range(9):
            top.rod((-1.51+.208*i,-1.396,2.314),(-1.51+.208*i,-.333,2.431),.079,choice(fired),10)
        pot(wall,(-1.153,-.746,.245),.27,tile)
        pot(wall,(-1.106,-1.147,.245),.17,terracotta)
        pot(top,(1.076,-.977,2.535),.214,terracotta)
        # Paved drying terrace, with the parapet capped to shed rain.
        for i in range(10):
            for j in range(6):
                x=(i-4.5)*.278
                y=.444+(j-2.5)*.278
                top.box((x,y,2.532+uniform(-.003,.003)),(.273,.273,.046),choice((plaster,cream,sandstone)))
        for side in (-1,1):
            for j in range(7):
                top.box((side*1.461,.444+(j-3)*.255,2.829),(.188,.248,.059),cream)
            for i in range(12):
                top.box(((i-5.5)*.262,.444+side*.904,2.848),(.257,.182,.071),cream)
        for i in range(3):
            x=-1.069+.436*i
            pot(top,(x,.944,2.543),.188+i*.03,choice(fired))
        # A reed mat, woven basket and a wooden access hatch.
        for n in range(19):
            x=-1.153+.043*n
            top.rod((x,-.221,2.575),(x,.476,2.575),.021,choice((board,cloth)),8)
        for y in (-.178,.432):
            top.rod((-1.166,y,2.592),(-.36,y,2.592),.011,timber,6)
        for k in range(6):
            top.box((.44+k*.138,.145,2.589),(.134,.86,.078),choice((board,oak,oiled)))
        for y in (-.143,.456):top.box((.805,y,2.64),(.83,.081,.039),timber)
        top.hoop((1.071,.154,2.647),.064,.013,bronze,rot(pi/2,'X'),16,6)
        top.rod((-.003,.076,2.576),(-.003,.076,2.831),.158,oak,24,.266)
        for i in range(7):
            top.hoop((-.003,.076,2.594+i*.039),.17+i*.016,.023,board,n=18,tube=6)
    base.box((-.328,-1.463,.064),(1.744,.461,.19),stone)
    for key,piece in [('base',base),('wall',wall),('top',top)]:w.add(title+'-'+key,piece)


def hall(w):
    w.section('Open hall house')
    b,s,t=Batch(),Batch(),Batch()
    plinth(b,4.1,2.87,.333)
    s.box((0,0,1.454),(4,2.72,2.28),plaster)
    for j in (-1,1):
        f=Batch()
        for x in (-1.96,-.47,.909,1.956):
            f.box((x,-1.363,1.415),(.172,.182,2.285),walnut)
            for z in (.519,2.375):f.rod((x,-1.498,z),(x,-1.419,z),.026,iron,8)
        for z in (.511,2.435):
            f.box((0,-1.371,z),(4.174,.179,.162),timber)
        for mid in (-1.214,.231,1.411):
            if j==-1 and mid<0:
                entrance(f,mid,-1.402,.154,1.006,1.58)
                lantern(f,-.474,-1.471,2.079)
            else:
                window(f,mid,-1.417,1.618,.679 if mid<1 else .55,.963,False)
                for v in (-1,1):
                    f.beam((mid+.447*v,-1.387,.53),(mid,-1.387,1.103),.109,oak,.124)
                if j==-1:planter(f,mid,-1.611,1.052)
        f.into(s,angle=0 if j==-1 else pi)
    for side in (-1,1):
        g=Batch()
        window(g,0,-2.013,1.548,.776,.957)
        for x in (-1.27,1.27):
            g.box((x,-2.019,1.474),(.143,.145,2.285),timber)
            g.beam((x,-2.046,1.67),(x*.493,-2.046,2.47),.124,oak)
        g.into(s,angle=side*pi/2)
    gables(s,4,2.712,2.58,1.797)
    pitched(t,4.07,2.79,2.597,1.777,umber,.225,.183)
    stack(t,.914,.433,3.489,1.338)
    # Projecting covered entry with a carved bargeboard.
    porch=Batch()
    for dx in (-.597,.597):
        porch.box((dx,-.596,1.091),(.117,.124,2.236),oak)
        porch.beam((dx,-.596,1.669),(0,-.596,2.32),.081,walnut)
    cap=Batch()
    pitched(cap,.863,1.29,2.31,.63,cedar,.091,.163)
    cap.into(porch,(0,-.318,0),pi/2)
    porch.into(t,(-1.2,-1.36,0))
    barrel(s,1.836,1.595,.01,.724)
    woodpile(s,-1.22,1.642,0,.82)
    w.add('hall-base',b);w.add('hall-wall',s);w.add('hall-top',t)


def manor(w):
    w.section('Gabled manor')
    b,s,t=Batch(),Batch(),Batch()
    plinth(b,4.85,3.612,.342)
    s.box((0,0,1.275),(4.701,3.447,2.011),mortar)
    # The upper storey overhangs on individual joists above a stone ground floor.
    s.box((0,0,3.271),(4.944,3.717,1.999),lime)
    for a,span,depth in [(0,4.712,3.465),(pi,4.712,3.465),(pi/2,3.461,4.715),(-pi/2,3.461,4.715)]:
        f=Batch()
        y=-depth/2
        blocks(f,0,y,.344,span,1.91,.152,8,.475)
        for i in range(14):
            x=span*(i/13-.5)
            f.box((x,y-.084,2.259),(.129,.451,.154),oak)
        for z in (2.451,3.004,4.179):
            f.box((0,y-.169,z),(span+.323,.146,.122),timber)
        posts=4 if span>4 else 3
        for i in range(posts+1):
            x=(i/posts-.5)*(span+.181)
            f.box((x,y-.133,3.268),(.113,.181,1.978),walnut)
            if i==posts:break
            mid=x+(span+.181)/(2*posts)
            window(f,mid,y-.213,3.567,.697,.893,False)
            for d in (-1,1):
                f.beam((mid+d*.469,y-.154,2.51),(mid,y-.154,2.986),.089,oak)
        if a==0:
            entrance(f,0,y-.078,.192,1.169,1.416,True)
            for x in (-1.557,1.557):
                window(f,x,y-.079,1.437,.653,.873)
                planter(f,x,y-.285,.886)
                lantern(f,x*.508,y-.151,1.971)
        else:
            for x in (-span*.261,span*.261):window(f,x,y-.071,1.439,.613,.882)
        f.into(s,angle=a)
    gables(s,4.943,3.7,4.26,1.765)
    pitched(t,4.994,3.77,4.273,1.825,fired,.217,.212)
    for dx in (-1.53,1.53):
        dormer=Batch();cap=Batch()
        dormer.box((0,0,4.899),(1.019,1.109,.936),plaster)
        window(dormer,0,-.56,4.966,.544,.621,False)
        gables(cap,1.141,1.073,5.371,.578)
        pitched(cap,1.176,1.11,5.4,.567,fired,.097,.151)
        cap.into(dormer,angle=-pi/2)
        dormer.into(t,(dx,-1.185,0))
    stack(t,1.913,.456,5.219,1.681)
    for end in (-1,1):
        t.lathe((end*2.344,0,6.081),[(0,.086),(.131,.084),(.193,.118),(.243,.091),(.426,.008)],bronze,16)
    for i in range(3):
        pot(s,(-2.14+i*.315,-2.002,.04),.154+.06*(1-i),choice(fired))
    w.add('manor-base',b);w.add('manor-wall',s);w.add('manor-top',t)


def make(w):
    classical(w,True)
    classical(w,False)
    hall(w)
    manor(w)
