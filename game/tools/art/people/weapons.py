"""All handles use the same pivot, the centre of a closed hand. Metres, +Z to the point."""
from forms import *
from math import sqrt

ash=material('Waxed ash','906542',2,0,.51)
raw=material('Rawhide','955d36',6)
wrap=material('Bowstring','e8d2a7',3)
blue=material('Blued steel','414a4e',1,.83,.38)
worn=material('Age-darkened brass','9d6e39',1,.78,.41)

def binding(b,z,h,r,n=12,m=leather):
    b.rod((0,0,z),(0,0,z+h),r,m,20,smooth=True)
    b.sweep([((r-.0003)*cos(i*pi/6),(r-.0003)*sin(i*pi/6),z+h*i/(12*n))
        for i in range(12*n+1)],.0016,raw,5)

def haft(b,end):
    b.lathe((0,0,0),[(-.16,.022,.021),(-.15,.024,.021),(-.127,.019,.018),
          (.055,.017,.016),(.23,.015,.016),(end-.092,.018,.017),(end,.021,.02)],ash,24,smooth=True)
    binding(b,-.117,.165,.018)
    for z in [-.122,.053]:
        b.hoop((0,0,z),.018,.0025,worn)
    binding(b,end-.147,.072,.019,5)

def pick():
    b=Batch()
    haft(b,.754)
    b.lathe((0,0,.674),[(-.041,.022),(-.028,.04),(.031,.041),(.051,.023)],iron,24,smooth=True)
    for s in (-1,1):
        def edge(u,v):
            a=2*pi*v
            r=.033-.031*u**1.4
            return (s*(.019+.29*u),cos(a)*(r if s==1 else .023+.022*u),
                     .693-.114*u*u+r*sin(a))
        b.patch(23,16,edge,iron,True)
        b.patch(4,16,lambda u,v:Vector(edge(.874+.126*u,v))+Z*.0006,steel,True)
    return b

def hammer():
    b=Batch()
    haft(b,.473)
    b.lathe((0,0,.41),[(-.119,.044),(-.099,.047),(-.089,.047),(-.062,.037),
       (0,.044),(.05,.036),(.099,.019),(.118,.011)],iron,10,rot(pi/2,'Y'))
    b.lathe((0,0,.41),[(-.126,.042),(-.12,.047),(-.112,.047)],steel,10,rot(pi/2,'Y'))
    return b

def spear():
    b=Batch()
    b.lathe((0,0,0),[(-.866,.017),(-.26,.02),(.42,.018),(1.17,.014)],ash,24,smooth=True)
    binding(b,-.151,.295,.021,20)
    b.lathe((0,0,0),[(-.989,.001),(-.879,.018),(-.794,.02)],iron,18)
    for z in [-.8,-.16,.144,1.031,1.115]:b.hoop((0,0,z),.018,.0036,brass)
    b.lathe((0,0,0),[(1.028,.02),(1.091,.021),(1.162,.015),(1.182,.021)],iron,20,smooth=True)
    b.lathe((0,0,0),[(1.155,.018,.011),(1.211,.043,.012),(1.244,.046,.011),
        (1.306,.035,.008),(1.415,.0004,.0004)],steel,4)
    for s in (-1,1):
        b.sweep([(0,s*.0125,1.184),(0,s*.0116,1.246),(0,s*.0081,1.31),(0,s*.001,1.395)],
            [.004,.005,.004,.0006],blue,8)
    return b

def bow():
    b=Batch()
    binding(b,-.1,.2,.019)
    for sign in (-1,1):b.hoop((0,0,sign*.092),.017,.0038,brass)
    return b

def stave(i):
    # Matched tapers on overlapping sections allow the stave to flex under load.
    b=Batch()
    r=.017-.0015*i
    b.lathe((0,0,0),[(-.003,r,r*.79),(.06,r-.00075,(r-.00075)*.79),
        (.123,r-.0015,(r-.0015)*.79)],ash,20,smooth=True)
    b.sweep([(0,-.011+.001*i,-.002),(0,-.010+.001*i,.122)],.0038,raw,9)
    if i==5:
        b.lathe((0,0,0),[(.084,.009),(.103,.012),(.117,.009),(.128,.011),(.135,.002)],iron,18,smooth=True)
        for j in range(7):b.hoop((0,0,.047+.0045*j),.009,.0018,wrap)
    return b


def arrow():
    b=Batch()
    b.rod((0,0,-.731),(0,0,.023),.0058,board,10)
    b.lathe((0,0,0),[(-.045,.008),(.022,.012),(.06,.0002)],steel,5)
    for k in range(3):
        r=rot(k*2*pi/3)
        b.pierce([r@Vector(p) for p in ((.003,0,-.707),(.028,0,-.702),(.021,0,-.652),(.005,0,-.601))],
             r@Y*.0017,cloth)
    return b

def quiver():
    b=Batch()
    b.lathe((0,0,0),[(-.306,.08,.057),(-.28,.083,.061),(.249,.087,.072),
         (.25,.078,.065),(.14,.069,.06)],leather,30,smooth=True)
    for z in [-.26,.14,.243]:
        b.lathe((0,0,z),[(-.01,.089,.073),(0,.092,.075),(.01,.089,.073)],worn,32,smooth=True)
    for i in range(9):
        a=2.4*i
        p=Vector((.017*sqrt(i)*cos(a),.017*sqrt(i)*sin(a),.19))
        q=p*1.54+Z*(.126+.061*random.random())
        b.rod(p,q,.006,ash,9)
        for j in (-1,1):
            b.sweep([q-Z*.115,q+Y*.013*j-Z*.04,q-Z*.016],[.006,.013,.006],cloth,6)
    return b

def shield(round):
    b=Batch()
    def face(x,z,d=0):
        y=-.119+.31*x*x
        if round:y+=.31*z*z
        return Vector((x,y-d,z))
    def surface(u,v,d=0):
        if round:
            return face(.457*v*cos(2*pi*u),.457*v*sin(2*pi*u),d)
        return face((u-.5)*.682,(v-.5)*1.046*(1-.064*(2*u-1)**8),d)
    for d,m in ((0,paint),(-.026,timber)):
        b.patch(76 if round else 40,24,lambda u,v:surface(u,v,d),m,True)
    if round:
        edges=[[surface(i/92,1) for i in range(93)]]
        for r in (.838,.932):
            b.sweep([surface(i/92,r,.004) for i in range(92)],.006,brass,7,close=True)
    else:
        edges=[[surface(t/40,q) for t in range(41)] for q in [0,1]]
        edges.extend([[surface(q,t/40) for t in range(41)] for q in [0,1]])
    for edge in edges:
        b.sweep([v+Y*.012 for v in edge],.019,bronze,10)
        b.sweep([v-Y*.003 for v in edge],.006,brass,7)
        for p in edge[2::5]:b.blob(p-Y*.007,(.009,.009,.009),brass,0,2,smooth=True)
    for s in (-1,1):
        if round:
            b.patch(8,32,lambda u,t:face(s*(.021+.208*t+.052*(u-.5)),.266-.442*t,.005),brass)
            b.sweep([face(s*(.073+.211*t/30),.268-.448*t/30,.005) for t in range(31)],.004,cream,6)
        else:
            for side in (-1,1):
                for j in range(7):
                    def feather(u,v):
                        x=.029+.263*v-.012*j*v
                        z=.09+.037*j+.109*v+.019*sin(v*pi)+.016*(2*u-1)*sin(pi*v)**.44
                        return face(s*x,side*z,.006)
                    b.patch(4,13,feather,brass,True)
                b.sweep([face(s*x,side*z,.005) for x,z in
                   ((.098,.034),(.224,.101),(.184,.048),(.29,.104))],.009,brass,6)
        b.rod((0,0,s*.095),(0,-.103,s*.095),.015,iron,12)
    b.rod((0,0,-.113),(0,0,.113),.021,leather,16)
    if not round:
        b.lathe((0,-.121,0),[(0,.13),(.008,.123),(.012,.096),(.048,.078),(.07,.053),(.077,.004)],
           blue,44,rot(pi/2,'X'),True)
        b.hoop((0,-.13,0),.111,.006,brass,rot(pi/2,'X'),40)
    return b

def make(workshop):
    workshop.section('Hand equipment')
    for key,part in [('scutum',shield(False)),('aspis',shield(True)),('bow',bow()),('quiver',quiver()),
          ('arrow',arrow()),('pick',pick()),('hammer',hammer()),('spear',spear())]:
        workshop.add(key,part)
    for i in range(6):workshop.add('stave-'+str(i),stave(i))
    string=Batch()
    string.rod((0,0,0),(0,0,1),.002,wrap,7)
    workshop.add('string',string)
