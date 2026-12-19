"""Cut-specific tailoring in the same standing coordinates as the body."""
from .atelier import *


def linen_cap():
    b=Batch()
    def form(a,t,p):
        p.z-=(1-t)**1.5*(.023+.169*max(0,-cos(a))**2)
        p.y+=.044*(1-cos(a))*.5*sin(pi*t)
        p+=Vector((sin(a),-cos(a),0))*.008*sin(23*a+2.3*t)*sin(pi*t)
        return p
    hood=shell(b,[(.079,.105,.135,.009),(.095,.114,.137,.011),(.129,.123,.147,.009),
                  (.174,.09,.124,.02),(.193,.047,.081,.037),(.196,.007,.012,.043)],
               weft,68,31,form,True)
    for t in (.031,.069,.19,.233):seam(b,hood,t,.0043,hemp if t<.1 else warp)
    for i in (-1,1):
        p=hood(i*1.76,.08)
        b.sweep([p,(i*.102,.047,-.034),(i*.123,.077,-.124),(i*.095,.111,-.166)],.0137,weft,8)
        button(b,p,.0099,brass)
    return b


def trousers():
    b=Batch()
    folded=shell(b,[(-.414,.071,.072),(-.366,.081,.085),(-.317,.083,.098),
                    (-.223,.091,.098),(-.148,.086,.088),(-.083,.069,.066)],
                    warp,52,23,cloth_fold,True)
    for t in (.074,.136):seam(b,folded,t,.0057,brown)
    for a in (-1.58,1.58):
        b.sweep([folded(a,.15+i*.811/16) for i in range(17)],.0032,cord,6)
    return b


def wrap():
    # The outer dress is a continuous panel over the pleated foundation.
    # Tuck both layers together at the waistband, gather at the hip.
    b=Batch()
    def folds(a,t,p):
        f=(.013*sin(15*a+t*1.43)+.004*cos(25*a))*(1-.76*t)
        p+=Vector((sin(a)*f,-cos(a)*f,(.052*max(0,cos(a))**4+.026*sin(a*3))*(1-t)**2))
        return p
    panel=shell(b,[(-.47,.382,.355),(-.368,.358,.318),(-.216,.315,.282),
                   (-.118,.271,.239),(-.042,.24,.209),(.029,.213,.191),
                   (.067,.198,.176)],warp,92,27,folds)
    for t in (.027,.063,.91):seam(b,panel,t,.0041,weft)
    for off in (0,.033):
        b.sweep([panel(.039+.89*(1-i/40)**1.6+off,i/40) for i in range(41)],.0041,hemp,6)
    return b


def bootstrap():
    b=Batch()
    path=[(-.053,-.033,.012),(-.034,-.057,.033),(0,-.081,.036),(.031,-.067,.031),(.058,-.047,.018)]
    b.sweep([section(path,j/17) for j in range(18)],.011,brown,8)
    b.box((.035,-.071,.039),(.031,.018,.018),brass,rot(-.37))
    for x in (-.021,.023):button(b,(x,-.107,.017),.006,brass)
    return b


def bindings():
    b=Batch()
    for i in range(2):
        x=.055+.003*i
        path=[(x*cos(j*pi/32),-.068*sin(j*pi/32),-.11+.021*i+.008*sin(j*pi/8)) for j in range(64)]
        b.sweep(path,.006,cord if i else welt,6,close=True)
    return b


def make(w):
    w.section('Fitted garments and finishes')
    w.add('bonnet',linen_cap())
    w.add('trousers',trousers())
    w.add('wrap',wrap())
    w.add('strap-shoe',bootstrap())
    w.add('binding',bindings())
