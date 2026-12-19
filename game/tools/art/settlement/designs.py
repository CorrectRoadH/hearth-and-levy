"""Alternate residential plans. Each pair shares only a class footprint and sill.
Front doors and thresholds correspond to homeDoor() in rts/homes.hpp.
"""
from math import cos, sin, pi, ceil
from random import choice, uniform
from forms import (Batch, Vector, rot, material, cloth, board, timber, oak, dark, clay, cream, marble,
                   limestone, stone, plaster, iron, brass, bronze, shadow, terracotta, tile,
                   thatch, honey, bark, leather, glass, grain)
from .joinery import (blocks, entrance, window, lantern, pitched, pot, arch, lime, walnut, ashlar,
                      sandstone, oiled, mortar, cedar, fired, umber)
from .yard import crate, barrel, woodpile
from .homes import planter
from .estates import stack, column, gables

ochre = material('Ochre stucco','ce9463',8)
sienna = material('Burnt red wash','994f36',8)
chalk = material('Chalk whitewash','ece1ca',8)
rush = [material('Bound reeds '+str(i),v,8) for i,v in enumerate(
    ('a07742','b58a4e','bd9558','c09960','99653e','cca05c'))]
def hipped(b,w,d,z,h,scheme,peak=.4):
    """Four sloping fields of overlapped tile, clipped to the hips."""
    w=w/2+.204; d=d/2+.206
    ridge=peak*w
    for i in range(4):
        wide=i%2==0
        x,y,r=(w,d,ridge) if wide else (d,w,0)
        slope=y if wide else y-ridge
        section=Batch()
        def surface(u,v,dz=0):
            return (u,-y+v*slope,z+v*h+dz)
        section.pierce([surface(-x,0),surface(x,0),surface(r,1),surface(-r,1)] if wide else
                       [surface(-x,0),surface(x,0),surface(0,1)],(0,0,.048),walnut)
        rows=ceil((slope*slope+h*h)**.5/.214)
        for row in range(rows):
            v=row/rows
            end=(row+1)/rows
            bottom=x*(1-v)+r*v
            top=x*(1-end)+r*end
            n=ceil(bottom*2/.252)
            for j in range(n):
                lo=2*(j+.007)/n-1
                hi=2*(j+.993)/n-1
                f=[surface(bottom*lo,v-.013,.073),surface(bottom*hi,v-.013,.073)]
                if top>.001:f.extend([surface(top*hi,end,.054),surface(top*lo,end,.054)])
                else:f.append(surface(0,end,.054))
                section.pierce(f,(0,0,.027),choice(scheme))
        section.box((0,-y,z-.041),(2*x,.127,.144),timber)
        section.into(b,angle=i*pi/2)
    for j in (-1,1):
        for k in (-1,1):
            a=Vector((w*j,d*k,z+.079));v=Vector((ridge*j,0,z+h+.062))-a
            for i in range(10):
                b.rod(a+v*(i/10),a+v*((i+1.07)/10),.093,choice(scheme),12,.081,True)
    for j in range(8):
        u=(j/4-1)*ridge
        b.rod((u,0,z+h+.083),(u+ridge*.25+.014,0,z+h+.083),.108,choice(scheme),12,.093,True)


def thatched(b,w,d,z,h):
    for j in (-1,1):
        for i in range(ceil(w/.063)+7):
            x=-w*.5-.199+i*.063
            reach=d*.5+uniform(.172,.268)
            b.beam((x,j*reach,z+uniform(-.05,.02)),(x,0,z+h),.088,thatch,.201)
            # A weathered coat of dressed straw with uneven eaves,
            # ridging and overlapping courses of individually tied bundles.
            for layer in range(4):
                a=(layer-.065+uniform(-.032,.042))*.243
                v=min(1,a+.301)
                start=z+h*a+.113+uniform(.014,.051)
                b.rod((x,j*reach*(1-a),start),(x+uniform(-.025,.025),j*reach*(1-v),z+h*v+.109),
                      .056,choice(rush),7,.031,True)
            for k in range(3):
                dx=x+uniform(-.039,.039)
                b.rod((dx,j*reach,z+uniform(-.112,.022)),(dx,j*(reach-.369),z+.274),
                      .012,choice(rush),5)
        for i in range(ceil(w/.306)+1):
            x=-w*.5-.078+i*.311
            b.rod((x,0,z+h+.154),(x,j*.548,z+h-.331),.035,oak,7)
        b.rod((-w*.5-.241,j*.34,z+h-.106),(w*.5+.241,j*.34,z+h-.106),.049,timber,10)
        b.rod((-w*.5-.25,0,z+h+.121),(w*.5+.25,0,z+h+.121),.129,thatch,14)
        b.box((0,j*(d*.5+.129),z-.159),(w+.434,.144,.189),walnut)


def trellis(b,x,y,z,w,d):
    for j in (-1,1):
        for k in (-1,1):
            b.box((x+j*w/2,y+k*d/2,z/2),(.088,.092,z),walnut)
            b.beam((x+j*w/2,y+k*d/2,z-.477),(x+j*(w/2-.423),y+k*d/2,z),.068,oak)
        b.box((x,y+j*d/2,z),(w+.211,.114,.121),timber)
    n=ceil(w/.24)
    for i in range(n+1):
        b.box((x+(i/n-.5)*w,y,z+.107),(.083,d+.29,.096),oiled)
    # Trellis timbers only. TreeGen grows the attached climbers in game.


def dormer(b,x,y,z,scale,scheme):
    p,q=Batch(),Batch()
    p.box((0,0,.467),(1.019,1.106,.939),lime)
    window(p,0,-.563,.481,.592,.608,False)
    gables(q,1.117,1.073,.935,.549)
    pitched(q,1.15,1.112,.971,.553,scheme,.104,.15)
    q.into(p,angle=-pi/2)
    p.verts=[Vector(v)*scale for v in p.verts]
    p.into(b,(x,y,z))


def facade(b,w,d,h,door,variant,upper=False):
    # Build each face independently so the ground and upper openings,
    # infill panels and timber braces correspond to the chosen plan.
    stonework=variant==2 and not upper
    for index in range(4):
        front=index==0
        span,depth=(w,d) if index%2==0 else (d,w)
        f=Batch();y=-depth/2
        if stonework:blocks(f,0,y,.292,span,h-.309,.132,8,.416)
        else:
            for dz in (.429,h-.093):
                f.box((0,y,dz),(span+.123,.163,.134),timber)
            for sign in (-1,1):
                x=sign*(span*.5-.067)
                f.box((x,y,h*.5),(.133,.17,h),walnut)
                f.beam((x,y,h-.851),(x-sign*.543,y,h-.14),.107,oak,.109)
        if front and not upper:
            entrance(f,door,y-.054,.162,1.041,1.424,stonework)
            lantern(f,door+(.728 if door<0 else -.718),y-.113,1.976)
            xs=([-span*.335,span*.335] if abs(door)<.3 and span>3.44 else
                [-span*.265 if door>.333 else span*.258] if abs(door)>.333 else [])
            if not xs:
                for sign in (-1,1):window(f,sign*span*.345,y-.1,1.437,.304,.529,False)
        else:
            n=3 if span>4 else 2 if span>=2.83 else 1
            xs=[span*((i+.5)/n-.5) for i in range(n)]
            if not stonework:
                for i in range(1,n):
                    f.box((span*(i/n-.5),y,h*.5),(.11,.15,h),walnut)
        for x in xs:
            window(f,x,y-.076,.61*h,.663,.838,span>3 and len(xs)<3 and not upper)
            if not stonework:
                for dx in (-1,1):
                    f.beam((x+dx*.403,y-.022,.444),(x,y-.022,.61*h-.443),.083,oak,.109)
            if index==0 and variant==1:planter(f,x,y-.242,.61*h-.528)
        f.into(b,angle=index*pi/2)


def northern(w,name,v):
    is_manor=name=='manor'
    is_hall=name=='hall'
    width,depth,height,door={
        'house':(3.113,2.396,2.424,.696 if v==1 else .0),
        'hall':(4.006,2.71,2.539,.0 if v==1 else 1.164),
        'manor':(4.704,3.443,2.286,-1.264 if v==1 else 1.188)
    }[name]
    b,t=Batch(),Batch()
    shade=(ochre if is_hall else chalk) if v==1 else mortar
    b.box((0,0,(height+.301)/2),(width-.026,depth-.025,height-.301),shade)
    facade(b,width,depth,height,door,v)
    if is_manor:
        u=Batch()
        width+=.22;depth+=.23
        u.box((0,0,1.05),(width,depth,2.1),sienna if v==1 else chalk)
        facade(u,width,depth,2.113,0,v,True)
        u.into(b,(0,0,height))
        for i in range(13):
            for j in (-1,1):
                x=width*(i/12-.5)
                b.box((x,j*(depth*.5-.083),height),(.14,.453,.146),oak)
                b.beam((x,j*(depth*.5-.221),height-.429),(x,j*(depth*.5+.116),height-.023),.108,oak)
        height+=2.089
        if v==1:
            # A large projecting gallery and one central gable.
            b.box((0,-2.041,2.422),(3.859,.711,.14),oak)
            b.box((0,-2.347,3.211),(3.848,.081,.081),walnut)
            for i in range(23):b.box(((i-11)*.169,-2.345,2.85),(.054,.058,.702),oiled)
            for sign in (-1,1):
                b.box((sign*1.854,-2.302,1.23),(.158,.158,2.503),timber)
                b.beam((sign*1.854,-2.302,1.815),(sign*1.327,-2.302,2.383),.112,oak)
            gables(b,width,depth,height,2.187)
            pitched(t,width,depth,height+.025,2.188,cedar,.24,.238)
            dormer(t,0,-1.289,height+.32,1.571,cedar)
            for x in (-1.793,1.793):stack(t,x,.71,height+.979,1.75)
        else:
            hipped(t,width,depth,height,1.727,umber,.38)
            stack(t,.872,.36,height+1.143,1.36)
            # Projecting stair tower, with an eight-sided tiled cap.
            x,y=-1.503,-1.855
            b.lathe((x,y,-.12),[(0,.803),(.634,.801),(.711,.722),(4.768,.722),(4.972,.829)],sandstone,8)
            for j in range(5):
                b.lathe((x,y,.661+j*1.016),[(0,.757),(.077,.773),(.133,.753)],cream,8)
            for j in range(3):
                m=Batch();window(m,0,-.702,1.269+j*1.227,.356,.742,False)
                m.into(b,(x,y,0),(.5-j)*pi/4)
            for j in range(11):
                a=j/11
                t.lathe((x,y,4.797+a*1.579),[(0,.994*(1-a)),(.193,.907*(1-a))],choice(fired),8)
            t.lathe((x,y,6.325),[(0,.114),(.174,.055),(.316,.018)],bronze,16)
    elif v==1:
        rise=1.547 if is_hall else 1.319
        gables(b,width,depth,height,rise,shade)
        thatched(t,width,depth,height-.042,rise)
        stack(t,-width*.302,.29,height+rise*.598,1.101)
        if is_hall:
            cap=Batch()
            pitched(cap,.842,1.399,2.287,.472,cedar,.094,.145)
            cap.into(t,(0,-1.635,0),pi/2)
            for sign in (-1,1):b.box((sign*.677,-1.973,1.137),(.109,.108,2.289),oak)
        else:crate(b,-1.001,-1.527,.016,.619,.434,.358)
    else:
        hipped(t,width,depth,height,1.298 if is_hall else 1.063,fired,.326)
        stack(t,-width*.274,.27,height+.537,1.225)
        if is_hall:
            dormer(t,.366,-.917,height+.119,.976,fired)
            barrel(b,-1.496,-1.671,.031,.817)
            barrel(b,-.946,-1.698,.014,.761)
        else:
            for sign in (-1,1):pot(b,(sign*1.217,-1.452,.033),.237,choice(fired))
    w.add(name+'-walls'+str(v),b)
    w.add(name+'-roof'+str(v),t)


def southern(w,name,v):
    villa=name=='villa'
    f,t=Batch(),Batch()
    width,depth=3.069,2.629
    door=(.706 if villa else .624) if v==1 else (-.689 if villa else -.613)
    height=2.367
    colour=(lime if villa else ochre) if v==1 else (sienna if villa else chalk)
    f.box((0,0,1.291),(width,depth,2.149),colour)
    entrance(f,door,-1.332,.227,.942,1.373,True)
    window(f,-door,-1.339,1.468,.646,.897,True)
    for j in (-1,1):
        g=Batch()
        window(g,0,-width/2,1.415,.773,.792)
        g.box((0,-width/2,.383),(depth,.105,.247),sandstone)
        g.box((0,-width/2,2.226),(depth,.083,.098),terracotta)
        g.into(f,angle=j*pi/2)
    back=Batch()
    for x in (-.818,.818):window(back,x,-depth/2,1.421,.603,.811)
    back.into(f,angle=pi)
    if villa:
        if v==1:
            # Shallow tiled hip and an elevated triangular entry portico.
            hipped(t,width,depth,height,.957,fired,.206)
            for dx in (-.552,.552):column(f,door+dx,-1.784,.074,2.121,.082)
            g=Batch()
            gables(g,.691,1.326,2.252,.561,cream,False)
            pitched(g,.742,1.389,2.256,.554,fired,.108,.146)
            g.into(t,(door,-1.55,0),pi/2)
            for x,r in [(-1.216,.239),(-.798,.16),(-.453,.181)]:
                pot(f,(x,-1.494,.032),r,choice(fired))
        else:
            # A small two-storey townhouse with a roofed balcony.
            upper=Batch()
            upper.box((.464,.034,.776),(2.126,2.475,1.618),lime)
            for x in (-.088,.976):
                window(upper,x,-1.212,.88,.493,.796,False)
            g=Batch();window(g,0,-1.535,.838,.661,.803)
            g.into(upper,(0,0,0),pi/2)
            upper.into(f,(0,0,height))
            cap=Batch()
            gables(cap,2.475,2.131,1.58,.812,cream,False)
            pitched(cap,2.494,2.157,1.614,.798,fired,.153,.216)
            cap.into(t,(.464,.036,height),pi/2)
            roof=Batch()
            pitched(roof,2.504,1.041,2.379,.362,fired,.147,.185)
            roof.into(t,(-1.069,.044,0),pi/2)
            f.box((.507,-1.432,2.382),(2.091,.639,.132),marble)
            for j in range(11):column(f,-.423+.183*j,-1.695,2.437,.522,.037,cream)
            f.box((.504,-1.694,2.993),(2.107,.119,.089),cream)
            for x in (-.252,1.337):column(f,x,-1.623,.108,2.207,.079)
            pot(f,(1.193,-1.496,2.438),.162,tile)
    elif v==1:
        t.box((0,0,height+.015),(3.236,2.722,.138),cream)
        for j in (-1,1):
            t.box((j*1.479,0,height+.196),(.134,2.66,.307),colour)
            t.box((0,j*1.233,height+.196),(3.091,.137,.307),colour)
            for i in range(13):t.box(((i-6)*.238,j*1.238,height+.37),(.231,.183,.068),limestone)
        pergola=Batch()
        trellis(pergola,0,0,1.133,1.971,1.473)
        pergola.into(t,(-.27,.152,height+.067))
        for x in (-.793,-.423):
            pot(t,(x,.567,height+.072),.193,choice(fired))
        for j in range(3):
            pot(f,(-1.339+j*.371,-1.494,.019),.193,choice(fired))
        planter(f,-door,-1.469,.959)
    else:
        # Painted gable end and a sun shade sheltering the courtyard.
        g=Batch()
        gables(g,2.689,3.071,2.35,.831,ochre,False)
        pitched(g,2.677,3.082,2.388,.812,fired,.164,.189)
        g.into(t,angle=pi/2)
        for sign in (-1,1):
            t.beam((sign*1.521,-1.364,2.382),(0,-1.364,3.195),.119,cream)
        t.box((0,-1.347,2.339),(3.212,.153,.129),cream)
        for j in range(17):t.box(((j-8)*.178,-1.421,2.228),(.068,.079,.121),tile)
        trellis(f,.816,-1.632,1.868,1.019,.396)
        pot(f,(1.196,-1.584,.099),.174,tile)
    w.add(name+'-walls'+str(v),f)
    w.add(name+'-roof'+str(v),t)


def make(w):
    for name in ('house','hall','manor','villa','cottage'):
        w.section('Plans for '+name)
        for variant in (1,2):
            if name in ('villa','cottage'):southern(w,name,variant)
            else:northern(w,name,variant)
