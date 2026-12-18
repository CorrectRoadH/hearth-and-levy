"""Reusable garments in the common pose space. Bake one fit per body where necessary."""
from .patterns import *
from .model import grip_hand

def hat(b):
    """Concentric sewn rushes and a dipped, frayed brim shade the eyes in the field."""
    def brim(a,t):
        r=.094+.129*t
        dip=.025*cos(2*a-.46)+.009*sin(3*a+1)
        h=.077-.023*t**1.26+.005*sin(a*7)*t**3+dip*t*t
        return Vector((r*sin(a),.002-(r+.017)*cos(a),h))
    b.patch(94,14,lambda u,t:brim(u*pi*2,t),rush,True)
    for i in range(23):
        t=(i+.5)/23
        line=[brim(j*2*pi/91,t)+Z*(.0011*sin(j*2*pi*32/91+i)) for j in range(91)]
        b.sweep(line,.00372 if i<22 else .0054,[bast,rush,rush,rush,braid][i%5] if i<22 else braid,5,close=True)
    def shape(a,t,p):
        p.z+=.003*cos(a*2.08)*sin(t*pi)
        return p
    cap=shell(b,[(.067,.109,.126,.005),(.093,.104,.12,.006),(.132,.091,.107,.012),
            (.147,.069,.086,.014),(.154,.035,.038,.017),(.157,.003,.004,.017)],rush,55,16,shape,True)
    for i in range(16):seam(b,cap,(i+.5)/16,.0037,rush if i%3 else bast)
    binding=shell(b,[(.071,.113,.132,.005),(.079,.116,.132,.006),(.097,.107,.124,.006)],
                  felt,58,6)
    seam(b,binding,.36,.003,team)
    seam(b,binding,.53,.003,team)
    for k in range(12):
        a=1.1+k*.44
        p=brim(a,.992)
        b.sweep([p,p+Vector((.008*sin(a),-.008*cos(a),-.005)),
             p+Vector((.019*sin(a),-.017*cos(a),-.011+.008*sin(9*a)))],[.0026,.0017,.0004],rush,4)


def cap():
    b=Batch()
    cloche=shell(b,[(.04,.094,.117,.009,0),(.062,.109,.127,.009,0),(.106,.13,.138,.014,.026),
              (.144,.117,.129,.019,.039),(.159,.078,.094,.029,.044),(.154,.012,.021,.052,.047)],
              team,47,22,cloth_fold,True)
    trim=shell(b,[(.04,.101,.122,.008),(.056,.108,.131,.009),(.08,.118,.136,.014)],
          felt,48,7)
    seam(b,trim,.16,.0029,dull_brass)
    seam(b,trim,.94,.0038,dull_brass)
    button(b,(-.075,-.092,.069),.013)

    return b

def apron_front(b):
    # Separate halves below the belt give the thighs room to move. Folds are
    # compressed between the shoulder straps, then spread below the waist.
    def bib(u,t):
        a=(u-.5)*2
        w=.164-.043*t+.015*sin(t*pi)
        y=.157+.041*sin(t*pi*.81)
        x=w*a
        return Vector((x,-y+.043*a*a+.003*cos(14*a+1.12*t),.099+.292*t+.009*cos(a*3)*t))
    b.patch(34,29,bib,apron,True)
    for i in (0,1):
        b.sweep([bib(i,n/23) for n in range(24)],.004,apron_dark,7)
        s=i*2-1
        line=[bib(.06 if i==0 else .94,.915)-Y*.012,(s*.116,-.161,.421),(s*.12,-.107,.48),
             (s*.123,-.038,.508),(s*.128,.055,.507),(s*.131,.136,.46),
             (-s*.025,.181-s*.006,.208),(-s*.139,.108,.084)]
        def strap(u,t):
            p=Vector(section(line,t))
            return p+X*((u-.5)*.032)
        b.patch(3,40,strap,leather,True)
        b.sweep([strap(0,n/32) for n in range(33)],.0025,brown,5)
        button(b,bib(.06 if i==0 else .94,.955)-Y*.014,.007,dull_brass)
    for u in range(21):
        b.sweep([bib((u+.1)/21,.963)-Y*.002,bib((u+.72)/21,.963)-Y*.002],.0011,cord,4)
    b.sweep([bib(n/29,1) for n in range(30)],.0045,apron_dark,6)

def blouse(cut,merchant=False):
    b=Batch()
    tone=russet if merchant else linen
    def frame(p):
        x,y,z=p.x*1.027,p.y*1.028,(p.z-.95)*.927
        if y<0 and abs(x)<.181:
            t=min(1,max(0,(z-.095)/.30))
            a=x/(.168-.04*t+.012*sin(t*pi))
            y=max(y,-.146-.041*sin(t*pi*.81)+.036*a*a)
        return Vector((x,y,z))
    def dye(p,c):
        return hemp if p.z>1.435 and abs(p.x)<.114 else tone
    bind(b,cut,frame,dye,lambda p: p.z>1.008 and abs(p.x)<.208)
    def peasant(a,t,p):
        p.z-=.064*(1-t*.36)*max(0,cos(a))**8
        return p
    binding=shell(b,[(.463,.124,.116,.003),(.48,.116,.106,.002),(.503,.097,.099,.005),
                     (.51,.089,.096,.005)],linen,64,8,peasant)
    seam(b,binding,.92,.0046,hemp)
    return b

def belt_layer(belt):
    b=Batch()
    bind(b,belt,lambda v:Vector((v.x*1.126,v.y*1.19,(v.z-.952)*.975)),
          lambda p,c:bronze if c[0]>.28 else brown if c[0]>.104 else leather)
    return b

def cape_layer():
    b=Batch()
    def cape(a,t,p):
        x,y,z=cloth_fold(a,t,p)
        return x,y,z-.081*max(0,cos(a-.68))**5*(1-t)**2
    strip=shell(b,[(.428,.22,.189),(.469,.23,.191),(.502,.193,.155),
        (.523,.137,.116),(.569,.077,.076)],team,62,18,cape)
    seam(b,strip,.041,.0045,dull_brass)
    button(b,(.124,-.16,.423),.018)
    return b

def flap(b,side):
    for s in [side]:
        def panel(u,t):
            a=(u+.008)*1.29
            r=.174+.06*t**.76+.006*sin(16*a+t*3)*t+.014*sin(pi*t)
            z=.076-.351*t+.012*t*sin(a*4)+.052*t*(1-u)**6+.004*sin(21*a)*t
            return Vector((s*((r+.019*sin(pi*t))*sin(a)+.009*t),-r*cos(a)-.014*t,z))
        b.patch(26,32,panel,apron,True)
        for u in (0,1):
            b.sweep([panel(u,i/25) for i in range(26)],.0041,apron_dark,6)
        b.sweep([panel(i/25,1) for i in range(26)],.004,apron_dark,6)
        for i in range(14):
            b.sweep([panel((i+.07)/14,.974)-Y*.002,panel((i+.65)/14,.974)-Y*.002],.0014,cord,4)
        if s<0:
            def pocket(u,t):
                return panel(.22+.62*u,.557-.399*t)-Vector((.009,.012+.024*sin(u*pi)*t,0))
            b.patch(19,11,pocket,brown,True)
            b.sweep([pocket(i/16,1) for i in range(17)],.006,apron_dark,6)
            for i in range(2):
                x,y,z=pocket(.22+.41*i,.87)
                b.rod((x,y,z-.042),(x-.021,y-.017,z+.123-.02*i),.011,oak,12)
                b.rod((x-.02,y-.016,z+.113-.02*i),(x-.021,y-.018,z+.142-.02*i),.0136,lead,12,.005)
    return b

def hem(cut):
    b=Batch()
    def frame(v):
        # Gather the excess fabric under the apron, keeping the full back.
        depth=min(1.,max(0.,(.989-v.z)/.15))
        return Vector((v.x*(1.041-.112*depth),v.y*(1.048-.182*depth),(v.z-.946)*.94))
    bind(b,cut,frame,linen,lambda p:p.z<1.028 and abs(p.x)<.31)

    return b


def sleeve(cut):
    b=Batch()
    def frame(p):
        q=local(p,ARM_JOINT,ELBOW-ARM_JOINT)
        return Vector((q.x*1.051,q.y*1.046,q.z*1.115))
    def cloth_at(p):
        v=frame(p)
        return p.x>.187 and -.224<v.z<.022 and v.x*v.x+v.y*v.y<.093**2
    bind(b,cut,frame,linen,cloth_at)
    # A rolled fabric fold moves with the sleeve, clearing the exposed elbow.
    shell(b,[(-.223,.069,.074),(-.164,.066,.071),(-.079,.074,.079),(.004,.084,.088),
         (.039,.079,.078),(.061,.063,.063),(.081,.031,.029)],linen,36,16,cloth_fold,True)
    shell(b,[(-.266,.061,.061),(-.257,.073,.073),(-.249,.074,.074),(-.242,.071,.073),
             (-.23,.08,.08),(-.215,.074,.076),(-.208,.069,.071)],hemp,40,14,cloth_fold)
    return b


def legs(hose,boots,which):
    b=Batch()
    def leather_at(p,c):
        return sole if p.z<.014 else brown if c[0]>.12 else leather
    if which=='thigh':
        def frame(p):
            taper=max(0.,min(1.,(p.z-.735)/.157))
            return Vector(((p.x-.091)*(1-.43*taper),(p.y-.006)*(1-.47*taper),p.z-.925))
        bind(b,hose,frame,wool,lambda p:p.x>0 and .445<p.z<.937)
        b.blob((0,0,-.107),(.066,.066,.077),wool,0,3,smooth=True)
        b.blob((.003,0,-.416),(.064,.069,.078),wool,0,3,smooth=True)
    if which=='shin':
        def frame(p):return Vector((p.x-.098,p.y-.003,p.z-.49))
        bind(b,hose,frame,wool,lambda p:p.x>0 and .312<p.z<.513)
        bind(b,boots,frame,leather_at,lambda p:p.x>0 and p.z>.068)
        b.blob((0,0,-.062),(.063,.067,.083),wool,0,3,smooth=True)
        shell(b,[(-.421,.051,.054,.017),(-.392,.053,.062,.017),(-.36,.048,.057,.013)],leather,28,6)
    if which=='foot':
        def frame(p):return Vector((p.x-.105,p.y-.019,p.z-.099))
        bind(b,boots,frame,leather_at,lambda p:p.x>0 and p.z<.104)
        b.blob((0,0,.004),(.05,.066,.048),leather,0,3,smooth=True)
    return b



def make(workshop):
    before=set(bpy.data.objects)
    shirt=clothes.tunic()
    linen_cut=period.tailored(shirt,('tunica',.223,.812,clothes.LINEN,(.34,.223,.102)))
    red_cut=period.tailored(shirt,('chiton',.223,.812,clothes.LINEN,(.263,.119,.061)))
    band=clothes.belt()
    boots=clothes.boots()
    hose=clothes.hose()
    parts=[]
    for prefix,female in (('m-',False),('f-',True)):
        bib=Batch()
        apron_front(bib)
        for key,b in [('tunic',blouse(linen_cut)),('doublet',blouse(red_cut,True)),
            ('belt',belt_layer(band)),('cape',cape_layer()),('bib',bib),('apron-l',flap(Batch(),1)),('apron-r',flap(Batch(),-1)),
            ('hem',hem(linen_cut))]:
            parts.append((prefix+key,fit_body_layer(b,female,(0,0,.95))))
        parts.append((prefix+'sleeve',radial(sleeve(linen_cut),.87 if female else 1)))
        parts.append((prefix+'hose',radial(legs(hose,boots,'thigh'),1.043 if female else 1)))
    straw=Batch()
    hat(straw)
    parts.extend([('straw',straw),('cap',cap()),('glove-l',grip_hand(1,True)),('glove-r',grip_hand(-1,True)),
        ('mitten-l',grip_hand(1,True,True)),('mitten-r',grip_hand(-1,True,True)),
        ('gaiter',legs(hose,boots,'shin')),('shoe',legs(hose,boots,'foot'))])
    discard_sources(before)
    workshop.section('Tailoring')
    for key,b in parts:workshop.add(key,b)
