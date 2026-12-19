"""Men's coat block, fitted sleeves, joined hose, field breeches and high boots.

Pivots are anatomical joints. Most decoration is attached to the folded
surface so that the rows of stitches and toggles follow the shaped coat.
"""
from .patterns import *
from .atelier import warp, welt, weft, floss, wax, storm

lining=material('Undyed shirt collar','dac7a2',3)
shoe_sole=material('Stacked leather heel','31241e',6,.0,.73)
reed=material('Horn buttons','604833',6,.04,.5)
lead_grey=material('Honed buckle','898376',1,.63,.42)
upper=material('Chestnut leather','73462c',6,.0,.51)
lining_dark=material('Dyed leather edges','39241b',6,.0,.61)
twill=material('Doublet seam','453b2d',3)


def crease(a,t,p):
    k=.004*sin(9*a+sin(t*pi*3))+.003*cos(17*a-3.21*t)+.0016*sin(32*a+t)
    k+=.006*max(0,1-abs(t-.23)*4.2)*sin(59*t+2.93*cos(4*a+.3))
    p+=Vector((sin(a)*k,-cos(a)*k,.0024*sin(11*a+2*t)))
    return p


def edging(b,mesh,pattern,base=0):
    # Embellishments sewn to the body, away from the central opening.
    if pattern in (1,2):
        for i in range(16):
            a=(i+.5)*pi/8
            b.sweep([mesh(a,.142+u*.022) for u in range(31)],.0032,twill,5)
            if pattern==1:b.sweep([mesh(a+.042,.142+u*.022) for u in range(31)],.002,hemp,5)
        if pattern==2:
            for t in (.231,.37,.509,.648,.787):seam(b,mesh,t,.0025,twill,68)
    if pattern==3:
        for t in (.758,.825):seam(b,mesh,t,.0042,bast,72)
        b.sweep([mesh(i*pi/96,.791+.032*sin(i*pi*.25)) for i in range(192)],.0032,floss,5,close=True)
    if base:
        for t in (.032,.094):seam(b,mesh,t,.004,lining_dark if base==2 else brown,72)


def coat(cut,pattern):
    b=Batch()
    def shape(a,t,p):
        p=crease(a,t,p)
        # Extend the front, square off the shoulder, pull the coat in
        # over the hips and leave ease over the shoulder blades.
        p.y-=.019*max(0,cos(a))**3*sin(t*pi)**1.43
        p.y+=.009*min(0,cos(a))**2*t
        p.x*=1+.041*sin(a)**2*sin(t*pi)**2
        p.z-=.082*t**5*max(0,cos(a))**8
        p.z-=.017*(1-t)**3*max(0,cos(a))**3
        if cut==1:p+=Vector((sin(a),-cos(a),0))*(.003*cos(22*a+.36*t)*sin(pi*t))
        return p
    if cut==0:
        stations=[(-.048,.193,.164),(.03,.202,.16),(.079,.191,.15),
                  (.152,.189,.145),(.267,.215,.153),(.374,.239,.149),
                  (.429,.241,.133),(.47,.186,.104),(.505,.099,.096)]
    elif cut==1:
        stations=[(-.035,.185,.156),(.028,.19,.153),(.099,.173,.134),
                  (.18,.191,.14),(.288,.218,.164),(.358,.226,.162),
                  (.428,.242,.141),(.476,.193,.115),(.522,.099,.096)]
    else:
        stations=[(-.039,.195,.164),(.04,.192,.155),(.121,.182,.15),(.219,.204,.16),
                  (.334,.223,.163),(.403,.241,.156),(.455,.229,.134),
                  (.481,.176,.122),(.52,.108,.099)]
    torso=shell(b,stations,upper if cut==2 else warp,76,39,shape,True)
    edging(b,torso,pattern,cut)
    for s in (-1,1):
        def strip(a,start,stop,r,m):
            b.sweep([torso(s*a,start+(stop-start)*i/33) for i in range(34)],r,m,6)
        strip(.069,.022,.989,.0071,lining_dark if cut==2 else brown)
        strip(1.31,.046,.848,.0038,twill)
        strip(2.619,.039,.9,.0029,hemp)
        # The shoulder seam leads out from the collar.
        b.sweep([torso(s*(.224+1.28*i/20),.998-.246*i/20) for i in range(21)],.0041,welt,6)
    if cut==2:
        for k in range(4):
            t=.212+.156*k
            path=[torso(-.32+.64*j/24,t)-Y*.006 for j in range(25)]
            b.sweep(path,.011,lining_dark,8)
            p=torso(.106,t)-Y*.02
            for i in (-1,1):
                b.rod(p+X*.019*i-Z*.014,p+X*.019*i+Z*.014,.0033,brass,7)
                b.rod(p-X*.019+Z*.014*i,p+X*.019+Z*.014*i,.0031,bronze,7)
            b.rod(p-X*.024-Y*.004,p+X*.019-Y*.003,.0026,brass,7)
        # Heavy folded leather lapels with a distinct turned edge.
        for s in (-1,1):
            def lapel(u,t):
                a=.07+(.224+.445*t)*u
                return torso(s*a,.63+t*(.33-.078*u))-Y*(.012+.011*sin(pi*u))
            b.patch(9,19,lapel,brown,True)
            for u in (.035,.976):
                b.sweep([lapel(u,j/24) for j in range(25)],.0044,lining_dark,6)
            button(b,lapel(.77,.71)-Y*.004,.0085,lead_grey)
    elif cut==1:
        for k in range(14):
            p=torso(-.023,.116+.059*k)-Y*.011
            button(b,p,.0081,bronze if k%3==0 else reed)
        for k in range(2,23):
            b.sweep([torso((k+.19)*pi/12,.264+.487*j/26) for j in range(27)],.00195,twill,5)
    else:
        for k in range(4):
            t=.62+.075*k
            for s in (-1,1):
                p=torso(.132*s,t)-Y*.009
                end=torso(-.128*s,t+.07)-Y*.009
                b.sweep([p,(p+end)*.5-Y*.006,end],.0033,cord,6)
                button(b,p,.0053,reed)
    def fall(a,t,p):
        p.z-=.085*max(cos(a),0)**5*(1-t*.8)
        return p
    collar=shell(b,[(.454,.14,.129),(.497,.119,.117),(.504,.104,.105),
                    (.551,.093,.094)],lining if cut!=1 else warp,56,18,fall)
    seam(b,collar,.946,.0031,bast)
    seam(b,collar,.224,.0061,welt if cut==2 else hemp)
    return b


def arm(cut):
    b=Batch()
    def fold(a,t,p):
        p=crease(a,t,p)
        p.y+=.006*t
        p.x+=.0024*cos(42*t+a)*sin(a)
        return p
    # A fitted long sleeve articulated at the elbow. Tunics on the job
    # have the end rolled over in three linen folds.
    cloth=lining if cut==2 else warp
    sleeve=shell(b,[(-.367,.04,.046),(-.338,.065,.067),(-.297,.069,.072),
                    (-.267,.074,.075),(-.228,.077,.079),(-.155,.079,.084),
                    (-.104,.088,.087),(-.029,.092,.093),(.027,.086,.087),
                    (.057,.068,.071),(.075,.023,.026)],cloth,56,31,fold,True)
    for a in (1.58,-1.58):b.sweep([sleeve(a,.08+j*.846/25) for j in range(26)],.003,brown,6)
    if cut==2:
        cap=shell(b,[(-.073,.097,.105),(-.061,.098,.102),(-.025,.101,.103),
                      (.033,.095,.092),(.066,.069,.071),(.083,.021,.02)],upper,48,20,crease,True)
        seam(b,cap,.061,.0065,lining_dark)
        seam(b,cap,.13,.0027,bast)
    elif cut==1:
        for t in (.263,.297,.768,.797):seam(b,sleeve,t,.003,hemp)
    else:
        for t in (.186,.232,.282):seam(b,sleeve,t,.0073,lining)
    return b


def forearm(cut):
    b=Batch()
    def fold(a,t,p):
        depth=.0042*sin(45*t+1.83*cos(3*a))*sin(pi*t)+.003*sin(12*a-5*t)
        return p+Vector((sin(a)*depth,-cos(a)*depth,.0014*sin(7*a+5*t)))
    cloth=lining if cut==2 else warp
    sleeve=shell(b,[(-.261,.048,.049),(-.236,.053,.056),(-.193,.058,.058),
                    (-.123,.07,.071),(-.052,.074,.077),(-.008,.067,.069),
                    (.039,.061,.059)],cloth,48,29,fold,True)
    for t in (.023,.126):seam(b,sleeve,t,.0056,welt)
    for i in range(5):
        a=1.54
        button(b,sleeve(a,.092+.073*i),.0054,brass if cut==1 else reed)
    return b


def waist():
    b=Batch()
    # Crotch curves upwards into the side seams, with two short arched
    # leg openings over the individual trouser legs.
    def seat(a,t,p):
        p.z+=.072*abs(sin(a))**1.8*(1-t)**2
        p.y+=.019*max(-cos(a),0)
        return crease(a,t,p)
    joined=shell(b,[(-.134,.133,.104),(-.085,.176,.119),(-.051,.19,.144),
                    (.012,.188,.146),(.063,.18,.135)],warp,64,22,seat,True)
    for t in (.811,.924):seam(b,joined,t,.006,leather)
    for s in (-1,1):
        b.sweep([joined(s*(.045+j*.017),.156+.713*j/17) for j in range(18)],.0042,twill,6)
    return b


def cap():
    b=Batch()
    def point(a,t,p):
        p.y-=.026*max(0,cos(a))**6
        p.z+=.029*t*max(0,-cos(a))**2
        return p
    shell(b,[(.045,.12,.134),(.108,.118,.133),(.159,.095,.109),
             (.187,.069,.079),(.201,.008,.047)],warp,68,23,point,True)
    def brim(a,t,p):
        p.y-=max(cos(a),0)**4*(.011+.075*t)
        p.z+=t*(.054*max(0,-cos(a))**2+.033*sin(a)**2-.014*max(0,cos(a)))
        return p
    turn=shell(b,[(.047,.114,.13),(.055,.137,.151),(.078,.14,.174),(.097,.146,.181)],warp,72,18,brim)
    for t in (.874,.977):seam(b,turn,t,.0043,brown)
    for i in (-1,1):button(b,turn(i*1.24,.388),.0092,brass)
    return b


def make(w):
    w.section("Men's tailoring")
    for i in range(3):
        for p in range(4):w.add(f'm-coat{i}-{p}',coat(i,p))
        w.add('m-arm'+str(i),arm(i))
        if i:w.add('m-cuff'+str(i),forearm(i))
    w.add('m-join',waist())
    w.add('bycocket',cap())
