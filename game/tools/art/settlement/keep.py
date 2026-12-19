"""The upper ward of the medieval town centre. Local fronts face -Y."""
from math import cos, pi, sin
from random import getstate, seed, setstate, choice

from forms import Batch, brass, bronze, cloth, cream, dark, glass, iron, limestone, oak, shadow, stone, team
from .joinery import arch, ashlar, blocks, lead, mortar, pitched, sandstone, umber
from .estates import stack
from .yard import pennant


def lights(b,x,face,z):
    """Paired leaded lights with stone mullions and individual arch stones."""
    w=.132
    spring=z+.556
    for s in (-1,1):
        centre=x+s*.175
        b.box((centre,face-.031,z+.268),(.281,.072,.592),shadow)
        head=[(centre+w*cos(i*pi/10),face-.053,spring+w*sin(i*pi/10)) for i in range(10,-1,-1)]
        b.pierce(head,(0,.084,0),dark)
        b.box((centre,face-.069,z+.276),(.225,.034,.535),glass)
        for direction in (-1,1):
            for j in range(-1,6):
                intercept=z+.006+j*.129
                left=max(-.108,z+.016-intercept)
                right=min(.108,z+.536-intercept)
                if left<right:
                    b.rod((centre+direction*left,face-.091,intercept+left),
                          (centre+direction*right,face-.091,intercept+right),.008,lead,5)
        arch(b,centre,face-.145,spring,w,.069,limestone,.183,7)
    for dx in (-.344,0,.344):
        b.box((x+dx,face-.068,z+.274),(.082,.169,.572),limestone)
        for h in (.018,.543):
            b.box((x+dx,face-.074,z+h),(.115,.194,.059),cream)
    b.box((x,face-.047,z-.047),(.948,.242,.099),stone)
    b.box((x,face-.065,z+.832),(.909,.199,.067),limestone)


def standard(b,x,y,top):
    """A split-tail banner hung from two projecting iron brackets."""
    for s in (-1,1):
        b.beam((x+.281*s,y+.186,top-.131),(x+.281*s,y,top),.042,iron)
        b.lathe((x+s*.373,y,top-.045),[(0,.027),(.027,.045),(.067,.046),(.094,.025)],brass,9)
    b.rod((x-.36,y,top),(x+.36,y,top),.032,bronze,10)
    def point(u,v,offset=0):
        return (x+.534*(u-.5), y-.045-.041*sin(8*u+v)*v-.018*cos(u*18)-offset,
                top-.011-v*(.884+.155*abs(u*2-1)))
    b.patch(18,12,point,team,True)
    for x0 in (0,.927):
        b.patch(2,12,lambda u,v:point(x0+.073*u,v,.008),brass,True)
    b.patch(18,2,lambda u,v:point(u,.916+.084*v,.008),brass,True)
    # Central four-point device follows the folds rather than floating
    # on a flat plane in front of the cloth.
    for s in (-1,1):
        b.patch(4,6,lambda u,v:point(.5+s*(.016+.26*(1-abs(2*v-1))**3)*u,.119+.601*v,.012),cream,True)


def gallery(b):
    """Load-bearing stone hall, oversailing parapet and four projecting corners."""
    b.box((0,0,3.87),(4.822,4.817,.157),stone)
    b.box((0,0,4.663),(3.362,3.31,1.555),mortar)
    for quarter in range(4):
        f=Batch()
        half=1.724 if quarter%2==0 else 1.749
        depth=1.749 if quarter%2==0 else 1.724
        blocks(f,0,-depth+.092,3.92,2*half,1.566,.194,7,.463)
        for dx in (-.707,.707):
            lights(f,dx,-depth-.014,4.219)
        # Recessed openings and continuous courses share the local wall
        # plane, including the back and both ends of the great hall.
        f.box((0,-depth+.023,4.018),(2*half+.06,.175,.158),sandstone)
        for s in (-1,1):
            for i in range(7):
                f.box((s*(half-.125),-depth+.064,4.037+i*.222),
                      (.307 if i%2==0 else .252,.217,.21),choice(ashlar))
        for i in range(-4,5):
            x=i*(half-.102)/4
            for j in range(3):
                f.box((x,-depth-.023-.057*j,5.163+.086*j),(.154+.026*j,.171+.084*j,.099),
                      limestone if j==2 else stone)
        for h,d,m in ((5.398,.191,stone),(5.472,.266,limestone),(5.55,.206,sandstone)):
            f.box((0,-depth-d/2+.01,h),(2*half+2*d-.022,d+.04,.083),m)
        # Shared breastwork, capstones and stone teeth. The corners belong
        # to the adjoining longer wall only, avoiding coincident faces.
        front=-depth-.086
        f.box((0,front,5.696),(2*half+(.396 if quarter%2==0 else -.066),.241,.255),mortar)
        for i in range(-4,5):
            f.box((i*(half+.047)/4,front-.026,5.704),((half+.047)/4-.012,.268,.234),choice(ashlar))
        f.box((0,front,5.853),(2*half+(.446 if quarter%2==0 else -.13),.302,.076),limestone)
        for i in range(-2,3):
            if abs(i)==2 and quarter%2:continue
            x=i*(half+.025)/2
            dx=.478 if abs(i)==2 else .449
            for j in range(2):
                f.box((x,front,5.996+.204*j),(dx,.39 if abs(i)==2 else .277,.199),choice(ashlar))
            f.box((x,front,6.346),(dx+.062,.443 if abs(i)==2 else .317,.086),limestone)
            if not i:
                f.box((x,front-.14,6.105),(.044,.035,.268),shadow)
                f.box((x,front-.145,6.137),(.115,.038,.041),shadow)
        if quarter%2==0:standard(f,0,-depth-.217,5.121)
        f.into(b,angle=quarter*pi/2)


def upper_ward(b):
    # Keep colour variation in the new stonework independent of the roof,
    # the adjacent forum and temple. Rebuilding a battlement must not
    # reshuffle their stones.
    state=getstate()
    try:
        seed(3476)
        gallery(b)
    finally:
        setstate(state)
    # The original slate courses now make a low weather roof entirely
    # behind the parapet. The flues emerge through its rear slope.
    roof=Batch()
    pitched(roof,4.041,3.689,0,1.787,umber,.194,.225)
    roof.verts=[(.711*x,.766*y,.215*z) for x,y,z in roof.verts]
    roof.into(b,(0,0,5.413))
    stack(b,1.026,.661,4.456,1.657)
    b.lathe((-.289,0,5.667),[(0,.233),(.111,.232),(.17,.17),(.269,.141),(.316,.111)],stone,12)
    for height in (5.96,6.215,7.345):
        b.lathe((-.289,0,height),[(0,.066),(.041,.066),(.068,.049)],brass,12)
    pennant(b,-.289,0,5.891,2.316,1.586)
    for x in (-2.368,2.368):
        pennant(b,x,-2.063,4.389,1.614,.902)
