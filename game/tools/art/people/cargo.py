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
        else:b.blob(p,(.059,.052,.058),ore if content=='gold' and i%3==1 else slate,.19,2,smooth=True)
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
        for y in (-.86,-1.27):
            b.blob((s*.149,y,.669),(.15,.172,.215),thatch,.027,3,smooth=True)
            b.hoop((s*.149,y,.845),.061,.008,leather)
    b.rod((-.506,-1.06,.36),(.506,-1.06,.36),.041,iron,24)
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
    workshop.add('logs',logs())
    for label in ('fruit','gold','stone'):workshop.add(label+'-basket',basket(label))
