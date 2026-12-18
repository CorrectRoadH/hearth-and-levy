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
        else:b.blob(p,(.059,.052,.058),ore if content=='gold' and i%3==1 else slate,.19,2,smooth=True)
    return b

def make(workshop):
    workshop.section('Cargo')
    workshop.add('logs',logs())
    for label in ('fruit','gold','stone'):workshop.add(label+'-basket',basket(label))
