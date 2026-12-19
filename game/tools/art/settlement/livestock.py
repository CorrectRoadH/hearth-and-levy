"""One articulated fleece sheep. Lambs use the same skeleton and a shorter step."""
from math import cos, sin, pi, sqrt
from random import choice, uniform
from forms import Batch, Vector, rot, material, brass, leather, oak, iron, dark, bronze, cream, shadow, cloth

flock = [material('Fleece '+str(i), colour, 3, 0, .92)
         for i,colour in enumerate(('cebb9d','e5d9c4','cbbfa6','d8c7ac','d5c6af','ded0b9','d8ccb7'))]
hide=material('Sheared coat','bba689',3)
nose=material('Sheep nose','473b32',6)
hoof=material('Cloven horn','362c22',6)
ear=material('Inner ear','a0715c',8)
face=material('Dark face','67503b',6)
eye=material('Amber iris','b6955c',0,.07,.26)


def body(w):
    # The shoulder, breast and loin remain after shearing.
    b=Batch()
    b.lathe((0,0,.655),[(-.507,.137,.163),(-.432,.21,.251),(-.214,.255,.281),
        (.023,.244,.287),(.281,.224,.253),(.464,.173,.216),(.542,.069,.099)],
        hide,31,rot(pi/2,'X'),True)
    b.sweep([(0,-.34,.669),(0,-.411,.736),(0,-.53,.819),(0,-.551,.835)],
            [.232,.212,.162,.126],hide,19)
    b.sweep([(0,.443,.728),(0,.516,.668),(0,.536,.591),(0,.51,.51)], [.072,.081,.079,.039],flock[2],14)
    for q in (-1,1):
        for v in (-1,1):
            b.blob((q*.135,v*.323,.551),(.101,.162,.173),hide,.025,3,smooth=True)
    w.add('ewe',b)
    fleece=Batch()
    # Spiral coverage follows the long axis of the animal. Each soft
    # lock tucks behind the preceding row, leaving no straight seams.
    for i in range(491):
        p=(i+.5)/491
        y=p*2-1
        span=sqrt(1-y*y)
        a=i*2.39996+uniform(-.066,.066)
        x=span*cos(a);z=span*sin(a)
        if y<-.713 and z>.066:continue
        m=choice(flock)
        s=uniform(.056,.079)
        at=(x*.258,y*.52,.655+z*.293)
        fleece.blob(at,(s,s*1.143,s*.932),m,.144,2,rot(a,'Y'),True)
        if i%4==0:
            offset=Vector((x,.47*y,z)).normalized()*s*.866
            fleece.blob(Vector(at)+offset,(s*.387,s*.437,s*.377),m,.15,2,smooth=True)
    w.add('ewe-fleece',fleece)


def head(w):
    b=Batch()
    b.sweep([(0,.173,-.126),(0,.096,-.069),(0,0,0),(0,-.108,.008)],
            [.182,.169,.15,.119],hide,22)
    b.lathe((0,-.142,-.057),[(-.134,.114,.135),(-.096,.15,.161),
        (.019,.164,.171),(.105,.131,.144),(.165,.114,.113),(.245,.088,.094),(.298,.059,.064)],
        face,30,rot(pi*.329,'X'),True)
    b.blob((0,-.351,-.201),(.102,.071,.064),nose,.017,3,rot(-.38,'X'),True)
    b.blob((0,-.263,-.202),(.077,.109,.059),face,.016,3,smooth=True)
    b.sweep([(-.071,-.366,-.222),(0,-.389,-.245),(.071,-.366,-.222)],.006,shadow,7)
    for j in (-1,1):
        b.blob((j*.051,-.404,-.193),(.021,.012,.011),shadow,.02,2,rot(-.271*j,'Y'),True)
        b.blob((j*.139,-.207,-.019),(.024,.04,.034),nose,.01,3,smooth=True)
        b.blob((j*.154,-.222,-.019),(.017,.031,.023),eye,0,3,smooth=True)
        b.blob((j*.169,-.225,-.019),(.008,.027,.009),shadow,0,2,smooth=True)
        b.blob((j*.178,-.232,-.014),(.0029,.003,.003),cream,0,1,smooth=True)
        b.sweep([(j*.106,-.088,.071),(j*.221,-.045,.064),(j*.305,-.004,.091)],
                [.044,.056,.009],face,17)
        b.blob((j*.224,-.083,.087),(.076,.017,.029),ear,0,3,rot(.31*j),True)
    for i in range(35):
        x,y=uniform(-.112,.112),uniform(-.165,-.031)
        b.blob((x,y,.091-x*x),(.046,.046,.048),choice(flock),.135,2,smooth=True)
    # A small bell rests under the jaw.
    b.hoop((0,.034,-.026),.163,.023,leather,rot(1.049,'X'),28,7)
    b.lathe((0,-.027,-.252),[(0,.047),(.015,.048),(.079,.024),(.089,.017)],bronze,15)
    b.blob((0,-.027,-.251),(.015,.015,.019),brass,0,2,smooth=True)
    w.add('ewe-head',b)


def legs(w):
    for rear in (False,True):
        b=Batch()
        y=.076 if rear else -.019
        b.sweep([(0,0,.023),(0,-y*.3,-.112),(0,y,-.208),(0,y*.52,-.309),(0,.01,-.397)],
                [.097 if rear else .076,.064,.046,.029,.036],face,16)
        b.blob((0,y,-.208),(.05,.061,.056),face,.043,2,smooth=True)
        b.blob((0,0,-.077),(.078,.083,.116),hide,.045,3,smooth=True)
        for s in (-1,1):
            b.lathe((.018*s,-.008,-.446),[(0,.023,.058),(.019,.026,.057),(.064,.018,.029,.017)],hoof,11,smooth=True)
        w.add('ewe-hind' if rear else 'ewe-fore',b)


def make(w):
    w.section('Pasture flock')
    body(w)
    head(w)
    legs(w)
