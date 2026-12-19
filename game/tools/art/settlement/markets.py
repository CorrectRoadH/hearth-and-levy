"""Merchant quarter. Faces run along local X, goods stacked on real counters."""
from math import sin, cos, pi, sqrt
from random import choice, uniform
from forms import (Batch, rot, material, cloth, cream, leather, grain, honey, plaster, oak, timber,
                   board, dark, iron, brass, copper, tile, shadow, bronze, stone, limestone)
from .joinery import (oiled, walnut, ashlar, plinth, blocks, lantern, window, entrance, pitched,
                      pot, umber, fired, cedar, lime)
from .yard import barrel, crate, pennant, hemp
from .estates import gables

madder=material('Madder bunting','a24131',3)
weld=material('Weld and alum','dbac51',3)
russet=material('Fulled russet','97563e',3)
woad=material('Indigo woad','37545c',3)
sage=material('Overdyed weld','55634b',3)
plum=material('Mordant purple','654051',3)
crust=material('Bread crust','bf753c',8)
meal=material('Flour dust','e2bf84',8)
fabrics=[madder,woad,weld,sage,russet,plum,cloth]


def counter(b,x,y,h=1.,w=2.05,d=.66):
    for s in (-1,1):
        for v in (-1,1):
            b.box((x+s*(w*.5-.068),y+v*(d*.5-.065),h*.47),(.11,.12,h+.19),oak)
        b.box((x,y+s*(d*.5-.059),h*.266),(w,.085,.087),walnut)
    for i in range(4):
        b.box((x,y+(i-1.5)*d/4,h-.034),(w+.12,d/4-.003,.066),choice([board,oak,oiled]))


def awning(b,x,y,eave,span,depth,rise,colour,bands=9):
    """A sewn flysheet with sag between the tension ropes and a scalloped valance."""
    for s in (-1,1):
        for i in range(bands):
            m=colour if i%2==0 else cloth
            def canopy(u,v):
                a=(i+u)/bands
                z=eave+rise*v-.082*sin(v*pi)+.012*sin(u*pi)-.054*sin(a*pi)
                return (x+(a-.5)*span,y+s*(1-v)*depth/2,z)
            b.patch(4,7,canopy,m,True)
            def valance(u,v):
                X,Y,Z=canopy(u,0)
                return (X,Y+s*v*(.02+.018*cos(2*u*pi)),Z-(.094+.093*sin(pi*u))*v)
            b.patch(8,3,valance,m,True)
            if i%2==0:
                b.sweep([valance(j/8,.928) for j in range(9)],.007,weld,5)
        for j in range(2):
            b.rod((x-span*.49,y+j*s*depth*.46,eave+(1-j)*rise-.062),
                  (x+span*.49,y+j*s*depth*.46,eave+(1-j)*rise-.062),.043,walnut,10)
        for v in (-1,1):
            X=x+span*v*.461
            Y=y+s*depth*.419
            b.box((X,Y,eave*.473),(.076,.079,eave+.076),oak)
            b.beam((X,Y,eave-.04),(X,y,eave+rise-.069),.067,timber)
            b.beam((X,Y,eave-.378),(X-v*.318,Y,eave-.057),.057,timber)
            for n in range(3):
                b.hoop((X,Y,eave-.13+n*.022),.055,.013,hemp,n=10,tube=4)
        b.lathe((x+s*.462*span,y,eave+rise-.18),
                [(0,.058),(.243,.056),(.296,.091),(.326,.083),(.437,.005)],bronze,12)


def bolt(b,x,y,z,m,r=.101,angle=0):
    roller=Batch()
    roller.lathe((0,0,0),[(-.267,r*.96),(-.235,r),(.245,r),(.267,r*.946)],m,18,rot(pi/2,'X'),True)
    for i in (-1,1):
        roller.rod((0,i*.281,0),(0,i*.262,0),.029,timber,10)
        for j in (1,2):
            roller.hoop((0,i*.269,0),r*(j*.285+.212),.0037,cloth,rot(pi/2,'X'),16,4)
    for j in (-.133,.133):roller.hoop((0,j,0),r,.009,hemp,rot(pi/2,'X'),16,5)
    roller.into(b,(x,y,z),angle)


def loaves(b,x,y,z):
    for i in range(4):
        for j in range(2):
            loaf=Batch()
            loaf.lathe((0,0,0),[(0,.101,.058),(.019,.124,.076),(.061,.114,.071),
                                (.088,.071,.049),(.097,.031,.019)],choice([crust,grain]),14,smooth=True)
            for n in (-1,0,1):
                loaf.blob((n*.044,0,.094-.009*abs(n)),(.008,.031,.005),meal,0,1,rot(-.409),True)
            loaf.into(b,(x+(i-1.5)*.253,y+(j-.5)*.21,z),uniform(-.17,.17))


def amphora(b,x,y,z,size,m):
    p=Batch()
    p.lathe((0,0,0),[(0,.094),(.038,.123),(.153,.201),(.312,.207),(.381,.162),
                     (.437,.077),(.557,.073),(.573,.094),(.607,.098),(.607,.069),(.521,.063)],m,20,smooth=True,caps=False)
    for v in (-1,1):
        p.sweep([(v*.066,0,.547),(v*.153,0,.533),(v*.176,0,.482),(v*.149,0,.371)],.018,m,8)
    for h in (.277,.312,.344):
        p.hoop((0,0,h),.211-.006*(h>.33),.009,cream,n=20,tube=4)
    p.lathe((0,0,.504),[(0,.072),(.004,.072)],shadow,14)
    p.verts=[v*size for v in p.verts]
    p.into(b,(x,y,z),uniform(-.4,.4))


def balance(b,x,y,z):
    b.lathe((x,y,z),[(0,.12),(.046,.125),(.078,.047),(.6,.032),(.658,.061),(.742,.009)],bronze,16)
    b.beam((x-.399,y-.039,z+.589),(x+.399,y-.039,z+.673),.029,brass)
    for s in (-1,1):
        X=x+s*.361
        h=z+.217+s*.041
        b.lathe((X,y-.04,h),[(0,.044),(.034,.122),(.068,.154),(.073,.15),(.018,.06)],brass,18,smooth=True)
        for j in range(3):
            a=2*pi*j/3
            b.rod((X+.144*cos(a),y-.04+.144*sin(a),h+.059),(X,y-.04,h+.41),.006,iron,6)


def market(w):
    w.section('The cloth fair')
    b,t=Batch(),Batch()
    for k,(x,y,a,colour) in enumerate([(-1.243,.969,-.067,madder),(1.156,1.108,.093,weld),
                                        (-1.221,-1.319,.242,woad)]):
        stall,cover=Batch(),Batch()
        counter(stall,0,-.259,.908,1.953,.645)
        for i in range(9):
            stall.box(((i-4)*.213,-.572,.461),(.203,.069,.827),choice([oak,board,oiled]))
        for z in (.164,.813):
            stall.box((0,-.607,z),(2.014,.067,.069),timber)
        awning(cover,0,0,2.036,2.249,1.638,.569,colour)
        if k==0:
            loaves(stall,-.321,-.319,.916)
            for i in range(3):
                stall.lathe((.556,-.346,.91+i*.079),[(0,.151),(.069,.158),(.081,.147)],honey,18)
            for i in range(3):barrel(stall,-.612+i*.57,.428,0,.898)
        elif k==1:
            for i in range(5):amphora(stall,(i-2)*.361,-.274,.914,uniform(.598,.88),choice(fired))
            crate(stall,.391,.42,.041,.967)
            barrel(stall,-.69,.391,.056)
        else:
            for i in range(7):
                m=fabrics[i]
                X=(i-3)*.247
                stall.patch(5,12,lambda u,v:(X+.237*(u-.5),-.296-min(.396,v*.863)-.021*sin(pi*u),
                                    .921-max(0,v*.863-.392)+.015*sin(u*pi*3)),m,True)
                bolt(stall,X,-.269,1.027,m)
            for i in range(3):bolt(stall,(i-1)*.244-.104,-.229,1.206,choice(fabrics))
        stall.into(b,(x,y,0),a)
        cover.into(t,(x,y,0),a)
    counter(b,1.392,-.679,.937,1.234,.624)
    balance(b,1.294,-.686,.942)
    for k in range(7):
        b.lathe((1.786,-.83,.953+k*.02),[(0,.055),(.019,.055)],brass,12)
    for x in (.69,1.284):
        crate(b,x,-1.446,.031,.505,.459,.421)
        pot(b,(x,-1.432,.224),.189,choice(fired))
    barrel(b,1.933,-1.359)
    pennant(t,2.148,-.257,.019,3.519,.877)
    w.add('stalls',b)
    w.add('market-roofs',t)


def post(w):
    w.section('Caravan exchange')
    b,t=Batch(),Batch()
    hall=Batch()
    plinth(hall,4.216,2.554,.28)
    hall.box((0,0,1.531),(4.201,2.527,2.534),plaster)
    for j in (-1,1):
        end=Batch()
        for x in (-1.991,-.777,.777,1.991):
            end.box((x,-1.289,1.509),(.155,.161,2.591),walnut)
        for z in (.467,2.216,2.704):end.box((0,-1.303,z),(4.278,.152,.133),timber)
        for x in (-1.356,1.356):window(end,x,-1.312,1.426,.723,.912,False)
        if j==1:entrance(end,0,-1.304,.236,1.133,1.511,True)
        else:window(end,0,-1.312,1.5,.831,1.)
        end.into(hall,angle=pi*(j<0))
        wing=Batch()
        window(wing,0,-2.148,1.457,.814,.891)
        for z in (.461,2.189,2.69):wing.box((0,-2.128,z),(2.674,.139,.122),timber)
        wing.into(hall,angle=j*pi/2)
    hall.into(b,(0,1.154,0))
    roof=Batch()
    gables(roof,4.238,2.575,2.799,1.213,lime)
    pitched(roof,4.351,2.637,2.81,1.246,umber)
    roof.into(t,(0,1.154,0))
    for s in (-1,1):
        X=s*1.829
        b.box((X,-1.985,1.147),(.151,.168,2.593),oak)
        b.beam((X,-1.976,1.82),(X-s*.563,-1.992,2.264),.129,timber)
        b.beam((X,-1.979,2.319),(X,-.182,2.721),.106,timber)
        lantern(b,X,-1.978,1.996)
    b.box((0,-1.987,2.284),(4.03,.159,.148),walnut)
    for i in range(13):
        x=(i-6)*.309
        t.patch(5,9,lambda u,v:(x+.309*(u-.5),-2.189+v*2.013,2.33+v*.461+
                                 .015*sin(pi*u)-.082*sin(pi*v)),cloth if i%2 else madder,True)
    barrel(b,-1.456,-1.227)
    barrel(b,-.893,-1.366,0,.811)
    counter(b,1.218,-1.362,.95,1.147)
    balance(b,1.178,-1.39,.961)
    for i in range(3):
        crate(b,-2.373,.415+.512*i,0,.531)
        crate(b,2.432,.201+.553*i,0,.518)
    w.add('exchange',b)
    w.add('exchange-roof',t)


def make(w):
    market(w)
    post(w)
