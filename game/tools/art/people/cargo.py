"""Hand-carried goods in the space between the palms."""
from forms import Batch, Vector, X, Z, cos, sin, pi, random, bark, timber, oak, board, rot, thatch, fruit, green, ore, slate

def logs():
    b=Batch()
    for i,(y,z,r) in enumerate([(-.075,-.01,.078),(.075,-.01,.073),(0,.119,.072)]):
        length=.364+random.random()*.144
        line=[Vector((x*length,y+.012*sin(4*x+i),z+.013*x+.006*cos(5*x+i)))
              for x in [j/5-1 for j in range(11)]]
        b.sweep(line,[r*(1-.013*j) for j in range(11)],bark,18)
        for j in range(15):
            a=j*pi*2/15
            b.sweep([p+Vector((0,cos(a),sin(a)))*r*(.98-.013*k) for k,p in enumerate(line)],
                .004+random.random()*.003,timber if j%4==0 else bark,5)
        for p,s in [(line[0],-1),(line[-1],1)]:
            size=r*(.94 if s<0 else .813)
            b.rod(p,p+X*s*.008,size,board,23)
            for m in range(3):b.hoop(p+X*s*.008,size*(.232+.211*m),.0018,oak,rot(pi*.5,'Y'),23,4)
    for s in (-1,1):
        for j in range(3):
            b.sweep([(s*(.214+j*.011),.152*sin(a),.026-.158*cos(a)+.008*cos(3*a))
              for a in [2*pi*i/42 for i in range(42)]],.006,thatch,7,close=True)
    return b

def broken_rock(b, centre, i, gold):
    """Flake a tilted piece of slate along two irregular fracture planes."""
    from forms import stone
    rng = random.Random(543 + i * 818)
    n = 6 + i % 3
    rotate = rot(i * 2.39) @ rot(rng.uniform(-.69, .69), 'Y') @ rot(rng.uniform(-.4, .35), 'X')
    size = rng.uniform(.049, .071)
    width, height = rng.uniform(.59, .94), rng.uniform(.48, .88)
    pts, faces = [], []
    for j in range(n):
        a = 2*pi*(j + rng.uniform(-.22, .22))/n
        r = size * rng.uniform(.83, 1.15)
        x, y = r*cos(a), r*width*sin(a)
        # Heavier chips bite into the upper and lower edges.
        for scale, z in ((.59, -1.), (.96, -.6), (1., .41), (rng.uniform(.47, .89), .84)):
            p = Vector((scale*x, scale*y, size*height*(z+rng.uniform(-.155, .155))))
            pts.append(Vector(centre) + rotate @ p)
        for k in range(3):
            a0, a1 = j*4+k, ((j+1)%n)*4+k
            faces.append((a0, a1, a1+1, a0+1))
    faces.extend([tuple(reversed(range(0, 4*n, 4))), tuple(range(3, 4*n, 4))])
    b.add(pts, faces, stone if i%5 == 1 else slate)
    # A mineral seam follows a broken edge rather than a solid gold nugget.
    if gold and i%3 == 1:
        b.sweep([pts[4*q+3] for q in range(4)], [.002, .006, .004, .001], ore, 5)


def basket(content):
    b=Batch()
    def side(a,t):
        return Vector(((.152+.068*t)*cos(a),(.119+.04*t)*sin(a),-.162+.247*t))
    b.lathe((0,0,0),[(-.164,.152,.119),(.077,.217,.157),(.075,.196,.14),(-.122,.142,.106)],oak,40,smooth=True)
    for j in range(18):
        b.sweep([side(i*pi/44,j/17)*(1+.009*sin(i*pi/2+pi*j)) for i in range(88)],.0085,
           thatch if j%3 else board,5,close=True)
    for i in range(22):
        b.sweep([side(i*pi/11,k/19) for k in range(20)],.0095,board,6)
    for i in range(28):
        a=i*2.4
        d=.029*(i**.5)
        p=(cos(a)*1.16*d,sin(a)*.85*d,.139-.0032*i)
        if content=='fruit':
            b.blob(p,(.048,.048,.05),fruit if i%3 else green,.045,3,smooth=True)
            b.rod(p,Vector(p)+Z*.059,.003,timber,5)
        elif content=='wool':
            from forms import cloth
            b.blob(p,(.066,.064,.071),cloth,.11,2,smooth=True)
        else:
            broken_rock(b, p, i, content == 'gold')
    return b

def handcart():
    from forms import iron, brass, leather
    b=Batch()
    # A pegged bed on a cross axle. The handles line up with the palm sockets.
    for i in range(9):
        b.box(((i-4)*.079,-1.06,.48),(.076,.93,.04),board if i%2 else timber)
    for y in (-.68,-1.39):b.box((0,y,.43),(.78,.094,.068),oak)
    for s in (-1,1):
        x=.315*s
        b.beam((x,-.38,.87),(x,-1.38,.404),.049,oak)
        b.rod((x,-.268,.88),(x,-.438,.88),.024,leather,20)
        for y in (-.29,-.415):
            b.rod((x,y,.88),(x,y-.009,.88),.026,brass,20)
        for y in (-.63,-1.065,-1.48):
            b.box((s*.349,y,.65),(.04,.045,.44),oak)
            for j in range(3):
                b.blob((s*.381,y,.561+.117*j),(.008,.01,.01),iron,0,2,smooth=True)
        for j in range(3):
            z=.561+.117*j
            b.box((s*.364,-1.06,z),(.022,.921,.105),timber if j%2 else board)
            b.box((0,-1.06+s*.455,z),(.723,.023,.105),board)
        # The bed is empty. The driver loads individual baskets, bundled
        # timber or a closed strongbox, all fitted inside these top rails.
        b.box((s*.364,-1.06,.867),(.047,.976,.027),oak)
        b.box((0,-1.06+s*.455,.866),(.687,.039,.026),timber)
        for y in (-.652,-1.468):
            b.box((s*.367,y,.876),(.05,.068,.014),iron)
            b.blob((s*.369,y,.885),(.009,.01,.004),brass,0,2,smooth=True)
        for i in range(12):
            b.hoop((x,-.3-i*.0094,.88),.024,.0014,timber,rot(pi*.5,'X'),18,5)
        for t in (-.283,.277):
            for j in range(3):
                b.blob((t,-1.06+s*.469,.561+.117*j),(.007,.004,.007),iron,0,2,smooth=True)
            b.box((t,-1.06+s*.467,.674),(.033,.009,.338),iron)
    b.rod((-.506,-1.06,.36),(.506,-1.06,.36),.041,iron,24)
    return b

def strongbox():
    """Lidded travelling chest, in local bed coordinates. Hide the manifest
    from an observer. The lock and hasp face the driver."""
    from forms import brass, iron, leather, dark
    b = Batch()
    b.box((0,0,.147),(.543,.316,.279),dark)
    for i in range(5):
        b.box(((i-2)*.109,0,.151),(.106,.324,.285),timber if i%2 else oak)
    for side in (-1,1):
        b.box((side*.276,0,.145),(.02,.335,.29),board)
        b.box((side*.292,.012,.176),(.022,.132,.074),iron)
        b.hoop((side*.305,.012,.151),.043,.0065,iron,rot(.5*pi,'Y'),18,7)
        for x in (-.19,.19):
            b.box((x,side*.167,.146),(.031,.012,.287),iron)
            for z in (.026,.119,.244):
                b.blob((x,side*.175,z),(.004,.003,.004),brass,0,2,smooth=True)
    # Narrow curved lid slats inside blackened iron straps.
    for i in range(-4,5):
        angle=i*.148
        b.box((0,.255*sin(angle),.083+.256*cos(angle)),(.58,.0366,.024),
              board if i%2 else oak,rot(-angle,'X'))
    for x in (-.19,.19):
        for i in range(-4,5):
            a=i*.148
            b.box((x,.269*sin(a),.083+.269*cos(a)),(.031,.041,.012),iron,rot(-a,'X'))
            if i%2==0:
                b.blob((x,.277*sin(a),.083+.277*cos(a)),(.005,.005,.004),brass,0,2,smooth=True)
    b.box((0,.173,.246),(.082,.017,.08),leather)
    b.box((0,.184,.268),(.046,.019,.09),brass)
    b.rod((-.036,.195,.231),(.036,.195,.231),.009,iron,12)
    b.hoop((0,.205,.218),.019,.004,brass,rot(.5*pi,'X'),18,7)
    b.box((0,.206,.196),(.05,.023,.042),iron)
    b.rod((0,.219,.201),(0,.222,.201),.006,brass,12)
    return b


def wheel():
    from forms import iron, brass
    b=Batch()
    for i in range(14):
        a=2*pi*i/14
        b.rod((0,0,0),(0,.338*cos(a),.338*sin(a)),.017,oak,14,.012,True)
    b.rod((-.061,0,0),(.061,0,0),.073,timber,32)
    for s in (-1,1):
        b.hoop((s*.047,0,0),.073,.007,iron,rot(pi*.5,'Y'))
        b.hoop((s*.019,0,0),.33,.022,oak,rot(pi*.5,'Y'),64)
        for i in range(14):
            a=2*pi*i/14
            b.blob((s*.039,.33*cos(a),.33*sin(a)),(.008,.009,.009),brass,0,1,smooth=True)
    b.hoop((0,0,0),.334,.027,iron,rot(pi*.5,'Y'),64,12)
    return b

def make(workshop):
    workshop.section('Cargo')
    workshop.add('handcart',handcart())
    workshop.add('wheel',wheel())
    workshop.add('strongbox',strongbox(),.0012)
    workshop.add('logs',logs())
    for label in ('fruit','gold','stone'):workshop.add(label+'-basket',basket(label))
