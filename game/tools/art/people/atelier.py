"""Interchangeable civilian layers. Woven motifs follow each folded panel.
A single dyable cloth material lets the runtime colour individual garments.
"""
from math import sqrt
from .patterns import *
from .clothing import legs
from .cargo import basket

weft=material('Warm undyed weft','d4c197',3)
floss=material('Ivory silk floss','e5d6ad',3,0,.51)
madder=material('Madder yarn','913d32',3)
storm=material('Dark checks','394746',3)
warp=material('Dyed wool warp','ffffff',3,-1)
wax=material('Dyed waxed leather','d3b8a1',6,-1,.55)
welt=material('Burnished welts','523624',6,.0,.58)


def cloth(b,profiles,pattern,fold=cloth_fold,cols=64,rows=32):
    """Alternate the weft on the bent grid without slicing the silhouette."""
    first=len(b.faces)
    shape=shell(b,profiles,warp,cols,rows,fold,True)
    if pattern in (1,2):
        for yarn in (weft,storm,floss):
            if yarn not in b.palette:b.palette.append(yarn)
        for j in range(rows):
            for i in range(cols):
                yarn=None
                if pattern==1:
                    if i%8==0:yarn=weft
                    if i%8==2:yarn=storm
                else:
                    # Dark overcheck, with a lighter pick along the seam.
                    u,v=i%12,j%10
                    if u in (0,1) or v in (0,1):yarn=storm
                    if u==3 or v==3:yarn=weft
                    if u in (0,1) and v in (0,1):yarn=floss
                if yarn:b.surface[first+j*cols+i]=b.palette.index(yarn)
    if pattern==3:
        for row in (.082,.159):
            seam(b,shape,row,.0029,floss,cols)
        for i in range(18):
            a=i*2*pi/18
            loop=[shape(a+t,.12+h) for t,h in ((-.153,0),(0,.03),(.153,0),(0,-.03))]
            b.sweep(loop,.0033,bast,5,close=True)
        for a in [-.11,.11]:
            b.sweep([shape(a+.039*cos(j*pi*.29),.17+.7*j/53) for j in range(54)],.0035,floss,6)
    return shape


def shirt(pattern):
    b=Batch()
    def gather(a,t,p):
        p=cloth_fold(a,t,p)
        p.z+=.007*sin(17*a+.23)*sin(pi*t)
        if cos(a)>.4:p.y=max(p.y,-.174+.018*sin(t*5))
        return p
    mesh=cloth(b,[(-.014,.183,.151),(.046,.186,.142),(.098,.168,.129),
                  (.158,.173,.136),(.244,.197,.146),(.342,.224,.151),
                  (.419,.234,.132),(.46,.181,.106),(.494,.084,.083)],pattern,gather,72,40)
    for i in (-1,1):
        b.sweep([mesh(i*(.075+.133*t/18),.716+.237*t/18) for t in range(19)],.0041,hemp,6)
    for i in range(4):
        button(b,mesh(0,.679+i*.054)-Y*.005,.0069)
    return b


def bodice(cut):
    b=Batch()
    if cut==2:
        def sculpt(a,t,p):
            p.z+=t*t*.051*(1-max(0,cos(a))**4)
            return p
        surface=shell(b,[(.05,.187,.155),(.131,.172,.143),(.244,.21,.162),
                         (.326,.225,.162)],leather,68,20,sculpt)
        for t in (.04,.96):seam(b,surface,t,.0068,brown)
        for s in (-1,1):
            b.sweep([surface(.184*s,j/24)-Y*.004 for j in range(25)],.007,brown,7)
            for i in range(6):
                a=surface(.172*s,.065+i*.14)-Y*.011
                d=surface(-.172*s,.19+i*.14)-Y*.011
                b.sweep([a,(a+d)*.5-Y*.005,d],.0028,cord,6)
                button(b,a,.0052)
            ribbon=[(s*.153,-.141,.344),(s*.163,-.12,.439),(s*.149,-.071,.48),
                    (s*.147,-.012,.49),(s*.143,.086,.475),(s*.153,.132,.329)]
            b.patch(4,24,lambda u,t:Vector(section(ribbon,t))+X*(u-.5)*.044,leather,True)
    def neck(a,t,p):
        p.z-=(.086 if cut==1 else .048)*max(0,cos(a))**6*(1-t*.29)
        if cut==1:
            p+=Vector((sin(a),-cos(a),.19))*(.009*sin(28*a)*(1-t))
        return p
    collar=shell(b,[(.448,.149,.135),(.481,.125,.122),(.507,.103,.103),(.527,.086,.087)],
                 weft if cut==1 else warp,80,13,neck)
    seam(b,collar,.028,.0055,hemp if cut==1 else walnut_tone)
    seam(b,collar,.91,.004,floss)
    if cut==0:
        b.sweep([collar(-.38,.21),(0,-.157,.378),collar(.38,.21)],.0045,cord,7)
    if cut==1:
        for i in range(16):
            button(b,collar(i*pi/8,.18),.0056,floss)
    return b


walnut_tone=material('Walnut binding','64422d',3)


def sleeve(pattern):
    b=Batch()
    shape=cloth(b,[(-.266,.063,.065),(-.222,.076,.079),(-.189,.078,.079),
                  (-.155,.081,.084),(-.082,.079,.082),(-.006,.09,.092),
                  (.044,.074,.074),(.082,.033,.031)],pattern,cols=48,rows=26)
    seam(b,shape,.141,.0056,cord)
    seam(b,shape,.096,.0047,weft)
    return b


def puff():
    b=Batch()
    shape=shell(b,[(-.232,.069,.071),(-.189,.082,.086),(-.126,.092,.097),
              (-.035,.09,.098),(.031,.081,.092),(.083,.037,.038)],warp,60,25,cloth_fold,True)
    for j in range(15):
        b.sweep([shape(j*pi*2/15+.04*k/15,.103+.789*k/15) for k in range(16)],.0029,weft,5)
    for t in (.089,.125):seam(b,shape,t,.0057,bast)
    return b


def leg(pattern):
    b=Batch()
    cloth(b,[(-.499,.038,.038),(-.454,.066,.072),(-.415,.073,.078),
             (-.355,.067,.069),(-.286,.073,.078),(-.153,.086,.092),
             (-.075,.085,.091),(.017,.055,.06)],pattern,cols=48,rows=30)
    return b


def breeches():
    b=Batch()
    knee=shell(b,[(-.399,.067,.071),(-.35,.073,.081),(-.321,.101,.108),
               (-.268,.11,.118),(-.127,.084,.089),(-.07,.066,.065)],warp,54,30,cloth_fold,True)
    seam(b,knee,.193,.008,welt)
    seam(b,knee,.139,.004,bast)
    return b


def skirt(pattern):
    b=Batch()
    # The gradual flare leaves room for the stride. A second wrap can
    # sit above this layer without cutting off its curved lower border.
    def folds(a,t,p):
        amount=(.023*sin(a*19+1.21*t)+.006*cos(a*31+.75*t))*(1-.69*t)
        p+=Vector((sin(a)*amount,-cos(a)*amount,.008*cos(a*16)*(1-t)))
        p.z+=.069*max(0,cos(a))**9*(1-t)
        return p
    skirt=cloth(b,[(-.686,.369,.337),(-.533,.333,.309),(-.29,.278,.242),
                   (-.112,.229,.201),(.025,.199,.174),(.079,.182,.159)],pattern,folds,96,32)
    for t in (.021,.066,.968):seam(b,skirt,t,.0053,hemp,96)
    return b

def kerchief():
    b=Batch()
    def fold(a,t,p):
        p.z-=(1-t)**2*(.16*max(0,-cos(a))**2+.033)
        p.x+=.012*t*cos(a*3)*sin(pi*t)
        p.y+=.033*t*t+.004*sin(17*a)
        return p
    hood=shell(b,[(.074,.105,.129,.007),(.086,.113,.133,.009),(.126,.111,.13,.016),
                  (.151,.086,.107,.02),(.163,.043,.054,.023),(.161,.007,.009,.024)],warp,68,23,fold,True)
    for t in (.011,.069):seam(b,hood,t,.0039,weft)
    for i in (-1,1):
        b.blob((i*.03,.144,-.012),(.043,.034,.031),warp,.086,3,smooth=True)
        def tail(u,t):
            return (i*(.031+.062*t)+.056*(u-.5),.141+.045*sin(t*pi)+.009*sin(6*u+t),-.023-.144*t+.029*u)
        b.patch(10,15,tail,warp,True)
        b.sweep([tail(0,j/13) for j in range(14)],.0026,weft,6)
    return b


def band(pattern):
    b=Batch()
    def wave(a,t,p):
        p.z+=.006*sin(a*2)
        return p
    r=shell(b,[(.065,.117,.136,.009),(.08,.12,.138,.009),(.097,.117,.137,.009)],warp,72,8,wave)
    for t in (.04,.972):seam(b,r,t,.0026,hemp)
    if pattern==1:
        for i in range(28):
            b.sweep([r((i+.2*j/4)*pi/14,j/4) for j in range(5)],.0022,weft,5)
    if pattern==2:
        for i in range(24):
            for j in (0,1):
                if (i+j)%2:
                    b.patch(3,2,lambda u,v:r((i+u)*pi/12,(j+v)*.5)*1.009,hemp,True)
    if pattern==3:
        b.sweep([r(pi*i/92,.49+.34*sin(pi*i/4)) for i in range(184)],.0026,floss,6,close=True)
    return b


def stocking():
    b=Batch()
    shaft=shell(b,[(-.439,.05,.059,.005),(-.361,.049,.06,.003),(-.266,.051,.061,.012),
               (-.143,.067,.078,.013),(-.08,.068,.072,.008),(.035,.063,.066,0)],warp,44,27,cloth_fold,True)
    seam(b,shaft,.89,.0045,hemp)
    return b


def boot(cut):
    b=Batch()
    h=[-.295,-.186,-.068][cut]
    def creases(a,t,p):
        p.x+=sin(a)*.0036*cos(32*t+2.33*cos(a))
        p.y-=cos(a)*.005*cos(29*t+2.1*cos(a+.63))
        return p
    shape=shell(b,[(-.423,.054,.065,.013),(-.376,.059,.068,.013),
                   (-.346,.061,.066,.01),((h-.35)*.5,.073,.078,.009),
                   (h-.026,.081,.089,.014),(h,.078,.087,.013)],wax,48,32,creases)
    seam(b,shape,.03,.004,welt)
    seam(b,shape,.96,.0052,welt)
    if cut==1:
        for j in range(6):
            t=.314+j*.096
            for s in (-1,1):
                a=shape(s*.41,t)-Y*.004
                end=shape(-s*.41,t+.106)-Y*.004
                b.sweep([a,(a+end)*.5-Y*.009,end],.0029,cord,6)
                button(b,a,.0051,bronze)
    elif cut==2:
        cuff=shell(b,[(h-.082,.093,.101,.012),(h-.051,.091,.098,.012),
                       (h-.002,.084,.096,.012),(h+.019,.074,.085,.011)],brown,49,12,creases)
        seam(b,cuff,.087,.004,bast)
        seam(b,cuff,.132,.0035,cord)
        b.box((.071,-.046,h-.025),(.027,.026,.032),bronze,rot(.363))
    else:
        for s in (-1,1):
            b.sweep([shape(s*(i/30-.5)*2*pi,.39+.45*i/30) for i in range(31)],.0041,leather,6)
    return b


def boot_ornament(pattern):
    b=Batch()
    def line(a,t):
        return Vector((.069*sin(a),.006-.078*cos(a),-.353+t*.041))
    for t in (.094,.875):b.sweep([line(i*pi/28,t) for i in range(56)],.0039,welt,6,close=True)
    if pattern==1:
        for i in range(22):b.sweep([line(i*pi/11,.1),line((i+.21)*pi/11,.87)],.0026,hemp,5)
    elif pattern==2:
        for i in range(16):button(b,line(i*pi/8,.48),.006,brass if i%2 else leather)
    elif pattern==3:
        b.sweep([line(i*pi/70,.48+.33*sin(i*pi/5)) for i in range(140)],.0034,dull_brass,6,close=True)
    return b


def pin():
    b=Batch()
    b.hoop((0,0,0),.021,.004,brass,rot(pi*.5,'X'),24,6)
    b.rod((-.024,-.005,.015),(.026,-.005,-.014),.0024,bronze,8)
    button(b,(0,-.004,0),.0136,madder)
    return b


def shears(side):
    b=Batch()
    # Each bow half pivots around the common back of the spring.
    band=[(side*.016*sin(j*pi/18),0,.016*(1-cos(j*pi/18))) for j in range(10)]
    band+=[(side*.011,0,.052),(side*.011,0,.117),(side*.017,0,.145)]
    b.sweep(band,.005,steel,7)
    b.rod((side*.011,0,.023),(side*.011,0,.107),.008,welt,10)
    for z in (.026,.098):b.rod((side*.011,0,z),(side*.011,0,z+.004),.009,brass,10)
    for s in (-1,1):
        def blade(u,t):
            x=side*((.026*(1-u)+.001)*(1-.98*t*t))
            return (x,s*.0027*(1-u)+.002*side,.132+.149*t)
        b.patch(4,13,blade,steel,False)
    b.rod((side*.015,-.005,.142),(side*.015,.005,.142),.004,brass,10)
    return b


def sickle():
    b=Batch()
    b.lathe((0,0,0),[(-.117,.019),(-.107,.024),(-.085,.021),(.103,.018),(.128,.021)],oak,17,smooth=True)
    for z in (-.109,.092,.113):
        b.lathe((0,0,z),[(0,.022),(.012,.022)],bronze,16)
    def edge(t,band,face):
        a=t*3.67-.36
        r=.138-.035*band*(1-t*t*t)
        return (.126-r*cos(a),.004*face*(1-.88*band),.191+r*sin(a))
    for face in (-1,1):
        b.patch(26,3,lambda u,v:edge(u,v,face),steel,True)
    b.patch(26,1,lambda u,v:edge(u,0,2*v-1),iron)
    b.rod((0,0,.118),(-.003,0,.191),.011,iron,10)
    return b


def seedbag():
    from forms import cloth, grain, honey
    b=Batch()
    b.lathe((0,0,0),[(-.192,.094,.067),(-.161,.149,.11),(-.066,.173,.119),
        (.009,.172,.118),(.022,.166,.117),(.023,.151,.107),(-.016,.152,.114)],cloth,28,smooth=True)
    b.lathe((0,0,0),[(-.009,.149,.105),(.002,.156,.104)],grain,24)
    for i in range(72):
        a=i*2.39996
        d=.0158*sqrt(i)
        b.blob((cos(a)*d,sin(a)*d*.671,.011-.000098*i),(.014,.008,.006),honey if i%3 else grain,.05,1,rot(a),True)
    for z in (-.031,-.049):
        b.sweep([(.171*cos(i*pi/18),.117*sin(i*pi/18),z) for i in range(36)],.007,welt,6,close=True)
    return b


def grain_sack():
    from forms import cloth
    b=Batch()
    b.lathe((0,0,0),[(-.178,.127,.096),(-.141,.186,.128),(-.056,.204,.137),(.047,.208,.132),
        (.139,.169,.108),(.191,.057,.051),(.207,.048),(.246,.071),(.267,.042)],cloth,36,smooth=True)
    for i in range(3):b.hoop((0,0,.194+i*.009),.055,.007,welt,n=22,tube=6)
    for j in (-1,1):
        b.sweep([(j*.13,0,-.167),(j*.196,0,-.109),(j*.214,0,.027),(j*.169,0,.139),(j*.042,0,.208)],.006,weft,6)
    return b


def make(w):
    before=set(bpy.data.objects)
    shoe=legs(clothes.hose(),clothes.boots(),'foot')
    shoe.palette=[m if m==sole else wax for m in shoe.palette]
    discard_sources(before)
    w.section("Women's tailoring")
    for i in range(4):w.add('f-shirt'+str(i),fit_body_layer(shirt(i),True,(0,0,.95)))
    for i in range(3):w.add('f-yoke'+str(i),fit_body_layer(bodice(i),True,(0,0,.95)))
    w.section("Sleeves and legwear")
    for i in range(4):
        w.add('arm'+str(i),sleeve(i))
        w.add('trouser'+str(i),leg(i))
        w.add('skirt'+str(i),skirt(i))
    w.add('puffs',puff())
    w.add('breeches',breeches())
    w.section("Hats, hosiery and boots")
    w.add('kerchief',kerchief())
    w.add('stocking',stocking())
    w.add('turnshoe',shoe)
    w.add('pin',pin())
    for i in range(3):w.add('boot'+str(i),boot(i))
    for i in range(4):
        w.add('hatband'+str(i),band(i))
        w.add('bootband'+str(i),boot_ornament(i))
    w.section("Raw fleece")
    fleece=basket('wool')
    w.add('wool-basket',fleece)
    w.add('shear-l',shears(1))
    w.add('shear-r',shears(-1))
    w.section('Field work')
    w.add('sickle',sickle())
    w.add('seed-pouch',seedbag())
    w.add('grain-sack',grain_sack())
