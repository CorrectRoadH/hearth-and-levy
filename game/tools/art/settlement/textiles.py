"""Wool, leather and tailoring workshops. The open street frontage reveals the actual tools."""
from math import cos, sin, pi, sqrt
from random import choice, uniform
from forms import (Batch, rot, material, cloth, shirt, shadow, oak, board, timber, dark, tile,
                   cream, leather, iron, bronze, brass, plaster, bark, clay, stone, steel)
from .joinery import (oiled, walnut, plinth, blocks, lantern, pot, entrance, window, fired, cedar,
                      umber, pitched, lime, ashlar)
from .yard import barrel, crate, hemp, band, woodpile
from .estates import gables
from .markets import bolt, awning, counter, fabrics, weld, madder, woad, sage, plum, russet

bath=material('Bark liquor','48291a',0,.17,.32)
crust=material('Grain side','a26940',6)
buff=material('Flesh side','c18d5e',6)
flax=material('Flax yarn','e1d5b1',3)
soap=material('Washed fleece','c0b09b',3)


def shop(b,t,colour,tiles,rise,style):
    """Street-front premises, back chamber, open working platform and sign bracket."""
    sill=Batch()
    plinth(sill,3.485,2.072,.248)
    sill.box((0,0,1.279),(3.464,2.046,2.177),colour)
    for i in (-1,1):
        face=Batch()
        for x in (-1.661,-.243,1.658):
            face.box((x,-1.055,1.351),(.128,.138,2.242),walnut)
        for z in (.352,2.19,2.375):
            face.box((0,-1.053,z),(3.543,.143,.098),timber)
        window(face,.69,-1.082,1.392,.743,.826,True)
        if i==1:
            entrance(face,-.956,-1.104,.217,.871,1.429)
            lantern(face,-.277,-1.091,1.832)
        else:window(face,-.991,-1.081,1.333,.585,.743,False)
        face.into(sill,angle=0 if i==1 else pi)
        end=Batch()
        for s in (-1,1):
            end.beam((s*.826,-1.756,.428),(s*.278,-1.756,.988),.11,timber)
        for z in (.351,2.253):end.box((0,-1.756,z),(2.124,.154,.121),walnut)
        window(end,0,-1.772,1.495,.634,.763,False)
        end.into(sill,angle=i*pi/2)
    sill.into(b,(0,.741,0))
    roof=Batch()
    gables(roof,3.526,2.134,2.422,rise,colour)
    pitched(roof,3.61,2.206,2.447,rise,tiles,.163,.181)
    roof.into(t,(0,.741,0))
    if style=='tailor':
        awning(t,.716,-1.089,1.976,1.963,1.525,.384,plum,7)
    elif style=='weaver':
        for x in (-1.611,1.578):
            t.box((x,-1.516,1.022),(.097,.096,2.272),timber)
            t.beam((x,-1.531,2.089),(x,-.365,2.43),.095,oak)
        t.box((0,-1.556,2.122),(3.43,.116,.09),walnut)
        for i in range(11):
            x=(i-5)*.313
            t.patch(4,7,lambda u,v:(x+.313*(u-.5),-1.69+v*1.352,2.135+v*.365+
                                     .014*cos(2*pi*u)-.064*sin(pi*v)),cloth if i%2 else sage,True)
    else:
        for i in range(7):
            t.box((-1.413+i*.185,-.389,2.562),(.167,.072,.309),choice((board,oak,timber)))
    for j in range(8):
        b.box((.062,-.528-j*.17,.057),(3.421,.161,.169),choice((oak,board,oiled)))
    for x in (-1.52,1.587):b.box((x,-1.049,-.032),(.143,1.541,.376),dark)


def loom(b,x,y,z):
    a=Batch()
    for s in (-1,1):
        X=s*.733
        a.box((X,0,.052),(.145,.639,.103),walnut)
        a.box((X,.073,.82),(.106,.103,1.529),oak,rot(-.146,'X'))
        a.beam((X,.046,.731),(X,-.24,.128),.069,timber)
    for Y,Z in ((.179,1.514),(.107,1.053),(-.185,.592)):
        a.rod((-.88,Y,Z),(.88,Y,Z),.065,oiled,13)
        for s in (-1,1):
            a.rod((s*.819,Y,Z),(s*.844,Y,Z),.093,bronze,13)
    for i in range(43):
        X=(i-21)*.027
        a.sweep([(X,.198,1.468),(X,.114+(i%2)*.042,1.016),(X,-.074,.838),(X,-.196,.611)],
                .005,flax if i%6 else madder,5)
    # Woven panel passes around the cloth beam, with a coloured selvedge.
    for i in range(11):
        a.patch(3,9,lambda u,v:((i+u-5.5)*.109,-.281+.201*max(0,v-.504)-.02*sin(pi*v),
              .188+.718*v+.015*sin(u*pi)),woad if i in (0,2,8,10) else weld if i in (1,9) else madder,True)
    for z1 in (.238,.269,.538,.575):a.box((0,-.309,z1),(1.21,.015,.018),flax)
    for i in range(8):
        X=(i-3.5)*.15
        a.rod((X,.197,1.459),(X,.238,.515),.006,hemp,5)
        a.lathe((X,.239,.372),[(0,.046),(.059,.064),(.168,.032)],tile,8)
    a.into(b,(x,y,z),-.086)


def spinning(b,x,y,z):
    hub=(x,y,z+.496)
    for r,m in ((.356,board),(.384,walnut)):
        b.hoop(hub,r,.021,m,rot(pi/2,'X'),32,6)
    for i in range(12):
        t=pi*i/6
        b.rod(hub,(x+.36*cos(t),y,z+.496+.36*sin(t)),.009,oak,6,.016)
    b.rod((x,y-.12,z+.496),(x,y+.132,z+.496),.059,walnut,12)
    b.rod((x-.632,y-.008,z+.433),(x-.47,y-.008,z+.433),.033,bronze,11)
    for j in (-1,1):
        b.beam((x,y+.059*j,z+.472),(x,y+.139*j,z+.034),.053,oak)
        b.rod((x-.55,y,z+.431),(x-.196,y,z+.495+j*.317),.006,flax,6)
    b.box((x-.264,y,z+.046),(.894,.271,.072),oak)
    b.box((x-.59,y+.048,z+.229),(.068,.071,.431),timber)


def weaver(w):
    w.section('Weaver')
    b,t=Batch(),Batch()
    shop(b,t,lime,cedar,1.301,'weaver')
    loom(b,.773,-1.182,.148)
    spinning(b,-.741,-1.291,.153)
    c=Batch()
    c.lathe((0,0,0),[(0,.18),(.328,.312),(.368,.32),(.365,.288),(.134,.228)],oiled,18)
    for i in range(6):c.hoop((0,0,.061+i*.051),.202+.019*i,.014,hemp,n=16,tube=4)
    for i in range(23):
        a=i*2.39996
        r=.052*sqrt(i)
        c.blob((r*cos(a),r*sin(a),.401-r*.429),(.095,.086,.114),choice((soap,flax,cloth)),.188,1,smooth=True)
    c.into(b,(1.726,-1.811,0))
    for i in range(2):pot(b,(-1.783,-.61-i*.362,.037),.192,choice(fired))
    w.add('loom-house',b)
    w.add('loom-canopy',t)


def hide(b,x,y,z,angle):
    """A raw hide is pegged from its shoulders, flanks and haunches."""
    c=Batch()
    for i in (-1,1):
        c.box((i*.572,0,.889),(.069,.081,1.991),oak)
    for h in (.192,1.737):
        c.box((0,.033,h),(1.321,.079,.078),timber)
    def edge(v):
        return .357+.123*cos(4*pi*v)*(.5+abs(v-.5))+.019*sin(11*pi*v)
    def skin(u,v):
        return ((u*2-1)*edge(v),-.018+.03*sin(9*u+v*5),.346+v*1.194-.081*(2*v-1)*cos(pi*(u-.5)))
    c.patch(18,19,skin,buff,True)
    for j in range(9):
        v=j/8
        for i in (0,1):
            c.rod(skin(i,v),((i*2-1)*.575,0,.291+v*1.347),.008,hemp,6)
            if j%2==0:c.rod(skin(v,i),((2*v-1)*.45,.032,.184+1.556*i),.009,hemp,6)
    c.into(b,(x,y,z),angle)


def tannery(w):
    w.section('The bark pits')
    b,t=Batch(),Batch()
    shop(b,t,clay,umber,.884,'tannery')
    hide(b,-1.026,-1.428,.152,.194)
    for i in range(2):
        x=.236+.895*i
        y=-1.497+i*.416
        b.lathe((x,y,.125),[(0,.326),(.581,.428),(.631,.437),(.631,.383),(.168,.297)],timber,22)
        for j in range(22):
            a=2*pi*j/22
            b.beam((x+.325*cos(a),y+.325*sin(a),.124),(x+.426*cos(a),y+.426*sin(a),.747),
                   .103,choice((oak,board,timber)),.043)
        for h,r in ((.204,.378),(.648,.446),(.709,.456)):b.hoop((x,y,h),r,.021,band,n=22,tube=6)
        b.lathe((x,y,.636),[(0,.387),(.014,.39)],bath,20)
        b.rod((x,y,.641),(x+.336,y+.154,1.42),.024,board,10)
        b.patch(6,13,lambda u,v:(x+.416*(u-.5),y-.197-.328*v,.397+.349*sin((v+.31)*pi)
                                 +.087*v+.026*sin(u*19)),crust,True)
    woodpile(b,1.745,-.161,0,.582)
    w.add('hide-yard',b)
    w.add('hide-roof',t)


def dummy(b,x,y,z):
    b.lathe((x,y,z),[(0,.231),(.068,.222),(.121,.065),(.966,.042)],oak,16)
    b.lathe((x,y,z),[(.663,.284,.173),(.787,.237,.159),(.98,.176,.129),
                      (1.181,.237,.162),(1.324,.284,.142),(1.36,.124,.097),(1.456,.078)],madder,24,smooth=True)
    for h,r in ((1.443,.087),(1.506,.076),(.967,.178)):
        b.lathe((x,y,z+h),[(0,r,r*.78),(.031,r+.011,r*.781)],weld,20)
    for s in (-1,1):
        b.sweep([(x+s*.11,y-.11,z+1.359),(x+s*.19,y-.095,z+1.214),
                 (x+s*.144,y-.092,z+.98),(x+s*.21,y-.12,z+.67)],.008,weld,6)
    for i in range(7):
        b.blob((x,y-.161,z+1.021+i*.044),(.015,.015,.015),brass,0,1,smooth=True)


def tailor(w):
    w.section('Tailor')
    b,t=Batch(),Batch()
    shop(b,t,plaster,fired,1.116,'tailor')
    counter(b,.777,-1.14,.947,1.439)
    for i in range(6):bolt(b,.155+.241*i,-1.155,1.068,fabrics[i])
    for i in range(4):bolt(b,.294+.239*i,-1.15,1.248,choice(fabrics))
    dummy(b,-1.326,-1.21,.174)
    for j in range(3):
        for k in range(2):
            b.box((.536+.555*k,-1.275,.243+j*.098),(.524,.453,.094),choice(fabrics),rot(uniform(-.122,.122)))
    # Shears suspended from a projecting iron shop sign.
    b.beam((-1.783,-.342,2.044),(-2.314,-.342,2.044),.043,iron)
    b.beam((-1.768,-.342,1.827),(-2.13,-.342,2.053),.037,iron)
    for s in (-1,1):
        b.hoop((-2.078+s*.099,-.342,1.848),.085,.016,brass,rot(pi/2,'X'),17,6)
        b.beam((-2.078+s*.081,-.342,1.759),(-2.078-s*.116,-.342,1.419),.046,steel,.02)
        b.rod((-2.078+s*.093,-.342,1.941),(-2.078+s*.093,-.342,2.048),.011,iron,6)
    w.add('tailor-shop',b)
    w.add('tailor-shade',t)


def make(w):
    weaver(w)
    tannery(w)
    tailor(w)
