"""Distinct civic centres, with masonry, timberwork, colonnades and roof work."""
from math import sin, cos, pi, ceil
from random import choice, uniform
from forms import (Batch, rot, brass, bronze, cloth, cream, team, shadow, dark, glass, iron, marble,
                   terracotta, stone, slate, tile, clay, timber, oak, board, plaster, limestone)
from .joinery import (blocks, plinth, entrance, window, lantern, pitched, pot, arch,
                      umber, fired, ashlar, walnut, mortar, sandstone, lime)
from .yard import pennant, barrel, crate
from .estates import stack, column, gables


def round_tower(b,x,y,z,r,h,tiers=12):
    """A drum with battered foot, arrow loops and overhanging parapet."""
    b.lathe((x,y,z),[(0,r*1.045),(.85,r*.951),(h-.387,r*.951),(h-.091,r*1.076),(h,r*1.08)],mortar,28)
    count=ceil(2*pi*r/.46)
    for row in range(tiers):
        low=z+row*h/tiers+.008
        rad=r*(1+.123*max(0,1-row*.48)+.105*max(0,1-(tiers-1-row)))
        for i in range(count):
            step=2*pi/count
            a=(i+(row%2)*.5)*step
            pts=[(x+rr*cos(a+v*step),y+rr*sin(a+v*step),low)
                 for v,rr in ((.018,rad),(.982,rad),(.982,rad-.105),(.018,rad-.105))]
            b.pierce(pts,(0,0,h/tiers-.012),choice(ashlar))
    for i in range(7):
        a=(i+.5)*pi*2/7
        for dz,s in ((.68,.144),(.23,.235)):
            f=Batch()
            f.box((0,-r+.011,z+h*dz),(.108,.041,.572),shadow)
            f.box((0,-r+.011,z+h*dz+.06),(.281,.048,.058),shadow)
            for side in (-1,1):
                f.box((.098*side,-r,z+h*dz),(.066,.048,.607),stone)
            f.into(b,(x,y,0),a)
    for shift,sz in [(-.43,1.033),(-.284,1.079),(-.054,1.141)]:
        b.lathe((x,y,z+h+shift),[(0,sz*r),(.066,sz*r),(.131,sz*r-.048)],limestone,count)
    for i in range(10):
        a=i*pi/5
        m=Batch()
        m.box((0,-1.012*r,z+h+.295),(.361*r,.269,.512),choice(ashlar))
        m.box((0,-1.012*r,z+h+.565),(.399*r,.303,.093),limestone)
        m.box((0,-1.011*r,z+h-.327),(.174,.175,.485),stone,rot(-.38,'X'))
        m.into(b,(x,y,0),a)


def keep(w):
    w.section('Gatehouse keep')
    b,f,t=Batch(),Batch(),Batch()
    plinth(b,5.07,5.049,.374)
    for s in (-1,1):
        for y in (-2.057,2.057):
            b.lathe((s*2.368,y,-.46),[(0,1.141),(.745,1.062),(.849,1.014)],sandstone,32)
    f.box((0,0,2.036),(4.921,4.954,3.493),mortar)
    for j in range(4):
        side=Batch()
        blocks(side,0,-2.431,.389,4.971,3.375,.235,12,.579)
        for dx in (-1.31,.0,1.31):
            if j==0 and not dx:continue
            window(side,dx,-2.542,2.74,.503,1.091,False)
            arch(side,dx,-2.685,3.291,.279,.123,limestone)
            side.box((dx,-2.628,2.123),(.89,.18,.141),stone)
        for dz,depth in ((3.645,.182),(3.792,.317),(3.867,.393)):
            side.box((0,-2.479,dz),(4.741,depth,.137),stone)
        for i in range(11):
            side.box(((i-5)*.435,-2.582,3.476),(.221,.269,.32),limestone,rot(-.34,'X'))
        side.into(f,angle=j*pi/2)
    for s in (-1,1):
        for y in (-2.057,2.057):
            round_tower(f,s*2.368,y,.29,.974,4.357 if y>0 else 4.092,15)
    entrance(f,0,-2.574,.24,1.873,1.96,True)
    arch(f,0,-2.761,2.204,1.104,.19,stone,.196,17)
    for dx in (-1.19,1.19):
        lantern(f,dx,-2.69,2.121)
        f.box((dx,-2.637,1.141),(.195,.243,1.954),stone)
    for dx in range(-5,6):
        f.box((.152*dx,-2.723,2.23),(.048,.046,.947-.027*dx*dx),iron)
    for h in (1.897,2.206,2.512):f.box((0,-2.737,h),(1.82,.057,.052),iron)
    f.box((0,-2.726,3.438),(.547,.081,.642),team)
    f.box((0,-2.78,3.437),(.063,.061,.62),brass)
    f.box((0,-2.786,3.513),(.468,.065,.072),brass)
    t.box((0,.151,4.224),(3.96,3.639,.919),plaster)
    for s in (-1,1):
        for x in (-1.593,-.803,0,.803,1.593):
            window(t,x,s*1.82-.13,4.28,.371,.611,False)
    gables(t,3.976,3.606,4.674,1.785)
    cover=Batch()
    pitched(cover,4.041,3.689,4.68,1.787,umber,.194,.225)
    cover.into(t,(0,.138,0))
    pennant(t,-.593,.14,6.312,1.875,1.524)
    stack(t,1.301,.823,5.251,1.657)
    for x in (-2.368,2.368):pennant(t,x,-2.063,4.389,1.614,.902)
    w.add('keep-base',b);w.add('keep-wall',f);w.add('keep-top',t)


def pediment(b,y,z,width,rise,roman):
    col=terracotta if roman else marble
    for dz,w,d,m in [(-.31,width,.411,limestone),(-.15,width+.105,.479,marble),
                      (0,width+.25,.517,cream)]:
        b.box((0,y,z+dz),(w,d,.166),m)
    half=width*.5
    b.pierce([(-half,y-.158,z),(0,y-.158,z+rise),(half,y-.158,z)],(0,.292,0),col)
    for s in (-1,1):
        b.beam((s*(half+.115),y-.161,z+.007),(0,y-.161,z+rise+.083),.168,cream,.23)
        b.beam((s*(half-.132),y-.231,z-.031),(0,y-.231,z+rise-.098),.051,bronze,.078)
        for n in range(1,5):
            x=s*n*.459
            high=rise*(1-abs(x)/half)-.177
            if high<.044:continue
            b.lathe((x,y-.176,z+.073),[(0,.13),(.061,.16),(high*.88,.116),(high,.055)],limestone,12)
            b.blob((x,y-.182,z+high+.058),(.079,.072,.089),cream,0,2,smooth=True)
        b.lathe((s*(half-.094),y,z+.011),[(0,.143),(.173,.112),(.271,.073),(.315,.089)],marble,14)
    b.rod((0,y-.17,z+rise*.433),(0,y-.284,z+rise*.433),.279,bronze,30,.261,True)
    b.hoop((0,y-.287,z+rise*.433),.247,.025,brass,rot(pi/2,'X'))
    for i in range(12):
        a=i*pi/6
        b.rod((0,y-.297,z+rise*.433),(.217*cos(a),y-.297,z+rise*.433+.217*sin(a)),.018,brass,6)


def basilica(w):
    """A marbled public court, with open arcades and a raised council chamber."""
    w.section('Forum and council chamber')
    b,f,t=Batch(),Batch(),Batch()
    plinth(b,5.79,5.39,.259)
    for j in range(11):
        for i in range(12):
            x=(i-5.5)*.471;y=(j-5)*.477
            col=tile if i in (2,9) or j in (1,9) else choice((cream,marble,marble,plaster))
            b.box((x,y,.279),(.466,.472,.071),col)
    for i in range(3):b.box((0,-2.813+.156*i,.024+.1*i),(3.254-i*.184,.496,.134),cream)
    # A raised curia at the end of the court.
    f.box((0,1.373,2.364),(5.271,2.354,4.11),clay)
    f.box((0,1.373,.501),(5.496,2.423,.442),limestone)
    entrance(f,0,.112,.706,1.376,1.827,True)
    for j in range(3):
        f.box((0,-.542+j*.188,.387+j*.104),(2.225-.21*j,.417,.151),limestone)
    for dx in (-1.837,-.967,.967,1.837):
        column(f,dx,.092,.734,2.756,.122)
    for z,h,depth,col in [(3.482,.193,2.516,cream),(3.599,.088,2.587,marble),
                           (3.987,.711,2.479,terracotta),(4.363,.138,2.622,cream)]:
        f.box((0,1.359,z),(5.516,depth,h),col)
    for j in range(11):
        x=(j-5)*.474
        f.box((x,.074,3.988),(.275,.123,.422),glass)
        f.box((x,.004,3.983),(.035,.04,.451),bronze)
        f.box((x,.003,3.983),(.283,.038,.036),brass)
    for s in (-1,1):
        wall=Batch()
        # An open aisle of round arches on square piers facing the court.
        for lane in (-2.692,-1.662):
            for i in range(4):
                x=-2.359+i*.817
                wall.box((x,lane,1.09),(.219,.218,1.636),cream)
                for z,sz in ((.402,.37),(1.863,.309)):
                    wall.box((x,lane,z),(sz,sz,.173),limestone)
                if i==3:continue
                arch(wall,x+.408,lane-.137,1.889,.306,.13,marble,.265)
            wall.box((-1.144,lane,2.346),(2.751,.31,.208),cream)
        for y in (-2.692,-1.662):
            column(wall,1.34,y,.359,2.914,.135)
        for x in (.623,1.348,2.073):window(wall,x,-2.665,2.091,.414,1.259,False)
        if s<0:
            wall.verts=[(-x,y,z) for x,y,z in wall.verts]
            wall.faces=[tuple(reversed(face)) for face in wall.faces]
        wall.into(f,angle=s*pi/2)
        # Two large banners and a pair of public lamps.
        x=s*2.186
        f.box((x,-2.367,1.376),(.498,.563,2.181),marble)
        for z in (.472,2.314,2.49):f.box((x,-2.367,z),(.696,.731,.156),limestone)
        pot(f,(x,-2.367,2.557),.253,bronze)
        f.rod((x-.384,-2.718,2.35),(x+.384,-2.718,2.35),.033,brass)
        f.patch(15,13,lambda a,u:(x-.29+.58*a,-2.761+.029*sin(13*a+u),2.348-1.18*u-.154*u*abs(2*a-1)),team,True)
        for z in (1.373,2.23):f.box((x,-2.797,z),(.554,.032,.046),brass)
        lamps=Batch()
        lamps.rod((0,0,.317),(0,0,1.856),.041,bronze,12)
        lamps.lathe((0,0,1.789),[(0,.066),(.158,.235),(.247,.259),(.237,.214),(.178,.172)],bronze,18)
        lamps.into(f,(s*1.27,-2.117,0))
        aisle=Batch()
        pitched(aisle,2.65,1.187,2.494,.482,fired,.135,.147)
        aisle.into(t,(x,-1.163,0),pi/2)
    roof=Batch()
    gables(roof,5.474,2.521,4.39,1.028,cream,False)
    pitched(roof,5.496,2.555,4.451,1.058,fired,.222,.194)
    roof.into(t,(0,1.349,0))
    for s in (-1,1):pennant(t,s*1.825,1.348,5.392,1.32,.911)
    w.add('forum-base',b);w.add('forum-wall',f);w.add('forum-top',t)


def temple(w):
    name='temple'
    w.section('Acropolis')
    b,f,t=Batch(),Batch(),Batch()
    width,depth=4.789,6.328
    height,rise=3.826,1.162
    plinth(b,width+.217,depth+.11,.35)
    for i in range(3):
        b.box((0,0,.38+i*.134),(width+.355-.143*i,depth+.337-.14*i,.161),marble)
    for i in range(4):
        b.box((0,-depth/2-.642+.158*i,.027+.151*i),(width*.642-i*.122,.614,.293),cream)
    f.box((0,.383,.702+height/2),(width-1.625,depth-2.124,height),marble)
    for j in range(4):
        side=Batch()
        end=j%2==0
        span=width if end else depth
        d=(depth if end else width)*.5-.33
        n=6 if end else 8
        for i in range(0 if end else 1,n if end else n-1):
            x=(i/(n-1)-.5)*(span-.667)
            column(side,x,-d,.697,height,.156)
            if not end:
                window(side,x,-d+.454,2.358,.534,1.446,False)
                arch(side,x,-d+.322,3.07,.276,.081,cream,.143)
        for z,h,dep,m in ((-.091,.236,.473,marble),(.072,.176,.528,limestone),(.217,.217,.515,team),(.371,.113,.595,cream)):
            side.box((0,-d,height+.679+z),(span-.083,dep,h),m)
        for i in range((n-1)*4+1):
            x=(i/((n-1)*4)-.5)*(span-.71)
            side.box((x,-d-.273,height+.882),(.067,.055,.193),brass)
        side.into(f,angle=j*pi/2)
    entrance(f,0,-depth/2+1.428,.693,1.386,1.89,True)
    for s in (-1,1):
        pot(f,(s*1.329,-depth*.5+1.035,.719),.327,terracotta)
        front=Batch()
        pediment(front,-depth*.5+.11,height+1.332,width,rise,False)
        front.into(t,angle=0 if s==1 else pi)
    cap=Batch()
    pitched(cap,depth+.07,width+.022,height+1.348,rise,fired,.232,.241)
    cap.into(t,angle=-pi/2)
    w.add(name+'-base',b);w.add(name+'-wall',f);w.add(name+'-top',t)


def make(w):
    keep(w)
    basilica(w)
    temple(w)
