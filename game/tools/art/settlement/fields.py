"""Cultivated land. Individual strips are planted, mature, and are cut in order."""
from random import choice, uniform
from math import cos, sin, pi
from forms import (Batch, board, rot, dark, oak, grain, honey, bark, earth, iron,
                   timber, cloth, material, plaster, cream, leather, brass, bronze, shadow, stone)
from .joinery import pitched, pot, fired, oiled, walnut
from .yard import barrel, crate, hemp, damp

clod=material('Harrowed earth','61432f',7)
straw=material('Barley awns','d5b776',9)
loam=material('Seedbed','835d40',7)


def fence(b,x,y,span,angle,h=1.04,sections=4):
    rail=Batch()
    for i in range(sections+1):
        at=span*(i/sections-.5)
        z=h*uniform(.946,1.044)
        rail.box((at,0,(z-.28)/2),(.118,.133,z+.28),choice((walnut,oak,timber)),rot(uniform(-.023,.023),'Y'))
        rail.box((at,0,z),(.129,.139,.047),board)
        for j in (-1,1):
            rail.rod((at,-.119,h*(.539+j*.221)),(at,-.08,h*(.539+j*.221)),.016,iron,7)
    for i in range(sections):
        for z in (.318,.76):
            rail.box((span*((i+.5)/sections-.5),-.071,h*z),(span/sections-.01,.069,.111),choice((oak,board,timber)),rot(uniform(-.032,.032),'Y'))
    rail.into(b,(x,y,0),angle)


def beds(w):
    w.section("Tilled plots")
    b,t=Batch(),Batch()
    b.box((0,.188,-.114),(4.195,3.879,.31),earth)
    for j in range(6):
        y=1.749-.615*j
        b.patch(16,10,lambda u,v:(4.12*u-2.06,y+v*.598-.299,.035+.089*sin(v*pi)+uniform(-.015,.015)),choice((earth,clod,loam)),True)
        for n in range(45):
            x=uniform(-2.03,2.03)
            b.blob((x,y+uniform(-.292,.292),uniform(.032,.085)),(.072,.064,.043),choice((earth,clod,loam)),.33,1)
    for dx in (-1,1):
        fence(b,dx*2.085,1.367,1.572,dx*pi/2,.773,2)
        fence(b,dx*2.085,-1.372,1.371,dx*pi/2,.773,2)
        fence(b,dx*1.302,-2.051,1.464,0,.739,2)
    fence(b,0,2.14,4.082,pi,.827,5)
    for x in (-1.383,-.41):
        for y in (1.818,2.221):
            t.box((x,y,.696),(.078,.081,1.717),timber)
    cap=Batch()
    pitched(cap,1.234,.713,1.486,.318,fired,.116,.156)
    cap.into(t,(-.896,2.028,0))
    t.box((-.898,2.182,.813),(1.196,.061,1.382),board)
    crate(t,-.965,1.899,.057,.69,.43,.39)
    barrel(t,-1.786,1.761,.061,.8,False)
    for x in (-.756,-.554):
        t.rod((x,1.858,.217),(x+.024,2.065,1.292),.022,oak,10)
        t.box((x,1.871,.444),(.185,.065,.113),iron,rot(-.281,'X'))
    # Dry sheaves, tied at the waist and splayed over the stubble.
    for j in range(2):
        x,y=.538+j*.515,1.935
        t.lathe((x,y,.057),[(0,.169),(.336,.102),(.51,.121),(.638,.165)],straw,16)
        for i in range(37):
            a=2.39996*i
            radius=.128+.069*(i%9)/9
            height=uniform(.689,.873)
            def point(r,z):return x+cos(a)*r,y+sin(a)*r,z
            t.sweep([point(.186,.065),point(.111,.37),point(radius,height-.119),point(radius*1.162,height)],
                    [.014,.012,.018,.006],choice((grain,honey,straw)),5)
        for z in (.343,.369,.398):t.hoop((x,y,z),.124,.015,hemp,n=17,tube=5)
    w.add('farm-fence',b)
    w.add('farm-shed',t)


def pen(w):
    w.section('Shepherds yard')
    b,t=Batch(),Batch()
    for s in (-1,1):
        fence(b,s*2.374,0,4.758,s*pi/2,1.044,5)
        fence(b,s*1.548,-2.367,1.43,0,.998,2)
    fence(b,0,2.373,4.759,pi,1.104,6)
    # Half-open gate frame. Cross rails, strap hinges and an iron latch.
    gate=Batch()
    for z in (.247,.464,.698,.936):
        gate.box((.626,0,z),(1.324,.058,.098),oiled)
    for x in (.023,1.234):gate.box((x,.051,.583),(.098,.091,.979),oak)
    gate.beam((0,.064,.231),(1.243,.064,.911),.075,timber)
    for z in (.247,.936):gate.box((.128,-.045,z),(.311,.033,.051),iron)
    gate.into(b,(.815,-2.395,0),-pi*.671)
    for x in (-1.994,-.067):
        for y in (1.239,2.259):t.box((x,y,.732),(.135,.134,1.978),timber)
    for i in range(11):
        t.box((-1.989+i*.196,2.324,.854),(.187,.052,1.906),choice((oak,board,timber)))
    for j in range(2):
        t.beam((-1.992,2.306,.19+j*1.334),(-.068,2.306,1.537-j*1.33),.097,oak)
    roof=Batch()
    pitched(roof,2.162,1.284,1.841,.584,fired,.149,.172)
    roof.into(t,(-1.044,1.687,0))
    # Slatted manger with hay, and a hollowed-out drinking trough.
    for i in range(10):
        x=.266+i*.184
        t.beam((x,1.815,.059),(x,1.514,.763),.052,oak)
        t.beam((x,1.716,.069),(x,2.025,.758),.052,board)
    for y in (1.537,2.024):
        t.box((1.072,y,.767),(1.807,.091,.085),walnut)
    for i in range(69):
        t.blob((uniform(.335,1.849),uniform(1.647,1.883),uniform(.493,.764)),(.128,.099,.161),choice((grain,honey,straw)),.29,1)
    for x in (1.788,2.095):t.box((x,-.513,.184),(.078,1.397,.476),board)
    for y in (-1.19,.158):t.box((1.942,y,.187),(.391,.087,.479),timber)
    t.box((1.942,-.519,.357),(.304,1.263,.036),damp)
    w.add('pasture-fence',b)
    w.add('pasture-shelter',t)


def make(w):
    beds(w)
    pen(w)
