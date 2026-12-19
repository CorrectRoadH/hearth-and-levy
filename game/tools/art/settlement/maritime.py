"""Fishmonger's landing and lapstrake boat. Blender -Y points out to sea.

All pieces are in metres. Both floating assemblies pivot on the waterline.
The quay deck is 0.38 m above the water. Each gangway segment lies flat
about its upper surface so it can be tilted between the two landings.
"""
from math import cos, pi, sin
from random import choice, uniform

from forms import (Batch, Vector, rot, material, board, oak, timber, dark, iron, steel,
                   bronze, brass, shadow, cloth, leather, plaster, team, stone)
from .estates import gables
from .joinery import (oiled, walnut, cedar, lantern, pitched, window, blocks, mortar,
                      entrance, lime)
from .markets import balance, woad
from .yard import crate, barrel, hemp

tar = material("Pine tar and oakum", "352920", 2)
hull = material("Larch heartwood", "b47745", 2)
wash = material("Salt-weathered planks", "977965", 2)
rail = material("Burnished gunwale", "be8c56", 2)
rope = material("Wet flax", "806440", 3)
floatwood = material("Cork", "ca9661", 8)
back = material("Mackerel back", "395059", 0, .39, .37)
flank = material("Mother of pearl scales", "829897", 0, .36, .31)
belly = material("Silver fish belly", "c6c8bb", 0, .27, .34)
fins = material("Tail and dorsal", "876354", 6)
willow = material("Peeled willow", "c19155", 2)
larch = (oak, oiled, board, wash)


def mackerel(b, p, r, size=1):
    """A small mackerel. Dark back, forked tail and two flanks on one spine."""
    f = Batch()
    sections = [(-.133,.011,.015,.002),(-.092,.022,.034,.002),(-.018,.034,.048,0),
                (.074,.032,.045,.001),(.119,.028,.036,-.001),(.16,.009,.009,-.006)]
    for j, m in enumerate((flank, back, back, flank, belly, belly, belly, belly)):
        points = []
        for x, w, h, z in sections:
            for k in (j, j+1):
                a = pi*k/4
                points.append((x, w*cos(a), z+h*sin(a)))
        f.add(points, [(i,i+1,i+3,i+2) for i in range(0,10,2)],m,True)
    f.rod((.156,0,-.006),(.164,0,-.007),.012,flank,7,.005)
    for s in (-1,1):
        f.blob((.115,s*.025,.008),(.009,.006,.009),shadow, smooth=True)
        f.add([(.082,s*.032,-.002),(.025,s*.044,-.024),(.072,s*.026,-.014)],[(0,1,2)],fins)
    for poly in ([(-.128,-.011),(-.192,-.048),(-.173,.003),(-.192,.048),(-.128,.012)],
                 [(-.057,.035),(-.057,.068),(.018,.042)]):
        f.pierce([(x,-.003,z) for x,z in poly],(0,.006,0),fins)
    f.verts = [r@Vector(v)*size for v in f.verts]
    f.into(b,p)


def _creel(b, x, y, z, size=1):
    """A wicker fish trap. Interlaced weft and upright withies, open throat."""
    trap = Batch()
    for i in range(12):
        a = i*pi/6
        trap.sweep([(r*cos(a),r*sin(a),h) for h,r in
                    ((0,.164),(.083,.218),(.276,.22),(.361,.13),(.396,.132))],.009,oak,5)
    for j in range(15):
        h = .016+j*.026
        r = min(.165+.68*h, .217, .213-.98*(h-.272)) if j<14 else .133
        def ring(i):
            a = pi*i/12
            d = r+.009*cos(i*pi/2+j*pi)
            return d*cos(a),d*sin(a)
        points = [(*ring(i),h+offset) for i in range(24) for offset in (-.012,.012)]
        trap.add(points,[(i,(i+2)%48,(i+3)%48,i+1) for i in range(0,48,2)],
                 willow if j%3 else board,True)
    trap.lathe((0,0,0),[(.392,.122),(.264,.058),(.208,.043)],rope,14,caps=False)
    for h,r in ((.008,.17),(.353,.136),(.396,.139)):
        trap.hoop((0,0,h),r,.013,willow,n=18,tube=5)
    trap.verts = [Vector(v)*size for v in trap.verts]
    trap.into(b,(x,y,z))


def _net(b, fn, n, rows):
    """One open diamond mesh on a sagging line, with corks and weighted foot."""
    for i in range(-rows, n+1):
        for direction in (-1,1):
            points = []
            for j in range(rows+1):
                u = (i+j)/n
                if 0 <= u <= 1:
                    points.append(fn(u if direction>0 else 1-u, j/rows))
            if len(points)>1:
                b.sweep(points,.0046,rope,4)
    for j in (0,1):
        b.sweep([fn(k/n,j) for k in range(n+1)],.012,hemp,6)
        for i in range(1,n,3):
            b.blob(fn(i/n,j),(.032,.023,.028) if not j else (.018,.019,.024),
                   floatwood if not j else iron,.07,1,smooth=True)


def _coil(b, p, radius, thickness, turns=3):
    def point(t):
        r = radius*(.68+.32*t)
        a = turns*2*pi*t
        return (p[0]+r*cos(a), p[1]+r*sin(a), p[2]+t*thickness*1.2)
    b.sweep([point(i/(18*turns)) for i in range(18*turns+1)],thickness,hemp,6)


def _fish_box(b, x, y, z, w, d, h):
    crate(b,x,y,z,w,d,h)
    b.box((x,y,z+h-.085),(w-.048,d-.048,.066),dark)
    for i in range(2):
        for j in range(4):
            angle = uniform(-.14,.14)+(i+j)%2*pi
            p = (x+w*(i-.5)*.455,y+d*(j-1.5)*.204,z+h-.024+.007*j)
            mackerel(b,p,rot(angle)@rot(pi*.47,'X'),min(w*1.25,d*2.2))


# A fine stem, a flat after transom and real overlapping lands between the six
# strakes.  The same stations locate frames, rubbing strips, tholes and seats.
def _station(t, k, side=1, offset=0, drop=0):
    breadth = (.048,.278,.481,.605,.678,.712,.721)[k]
    height = (-.208,-.172,-.096,.029,.167,.293,.405)[k]
    bow = max(0,-t)
    stern = max(0,t)
    beam = breadth*(1-.977*bow**2.14-.485*stern**2.35)
    rise = (.431-.227*k/6)*bow**3+.136*stern**3
    y = 1.71*t-.05*bow-(.109*bow**2+.039*stern**2)*k/6
    return Vector((side*(beam+offset),y,height+rise+drop))


def _strake(b, side, k, m):
    # Two gently rounded timber faces and thin shadow-catching exposed edges.
    rings = []
    for i in range(25):
        t = i/12-1
        rings.append((_station(t,k,side,.014,-.015),_station(t,k+1,side,.001),
                      _station(t,k+1,side,-.029),_station(t,k,side,-.018,-.009)))
    for j in range(4):
        points = [p for ring in rings for p in (ring[j],ring[(j+1)%4])]
        faces = [(i,i+2,i+3,i+1) for i in range(0,len(points)-2,2)]
        if side<0:
            faces = [f[::-1] for f in faces]
        b.add(points,faces,tar if j==3 else m,True)


def _hull(b):
    # Keel, sternboard, breasthook and stemhead.
    b.sweep([(0,_station(i/12-1,0).y,_station(i/12-1,0).z) for i in range(25)],.064,tar,8)
    stern = [_station(1,i) for i in range(7)]+[_station(1,i,-1) for i in reversed(range(7))]
    b.pierce(list(reversed(stern)),(0,-.047,-.006),oak)
    for k in range(1,6):
        p = _station(1,k)
        b.rod((-p.x,p.y+.004,p.z),(p.x,p.y+.004,p.z),.008,tar,5)
    b.box((0,1.666,.537),(.806,.088,.062),rail)
    stem = [(0,_station(-1,k).y,_station(-1,k).z) for k in range(7)]+[(0,-1.892,.723)]
    b.sweep(stem,.053,walnut,10)
    b.rod((0,-1.873,.631),(0,-1.902,.737),.055,bronze,12,.059)
    for side in (-1,1):
        for k,m in enumerate((tar,walnut,timber,oiled,hull,woad)):
            _strake(b,side,k,m)
        for k,r,m in ((5,.021,brass),(6,.039,rail)):
            b.sweep([_station(i/12-1,k,side,.005) for i in range(25)],r,m,8)
        for i in range(-10,12,2):
            t = i/12
            b.sweep([_station(t,k,side,-.049,.018) for k in range(1,7)],.026,timber,6)
            for k in (3,4,5):
                b.blob(_station(t,k,side,.017),(.01,.013,.013),bronze,smooth=True)
        # Tholes stay fixed to the hull. Both articulated oars turn between them.
        for y in (.042,.198):
            b.rod((side*.72,y,.367),(side*.72,y,.573),.022,walnut,9,.019)
        b.box((side*.72,.12,.422),(.096,.244,.048),oak)
        b.hoop((side*.72,.12,.474),.082,.009,hemp,rot(pi/2,'Y'),16,5)
    # The floorboards follow the waterline so neither end breaks the hull.
    b.pierce([(side*.394,-1.014,.023) for side in (-1,1)]+[
        (.492,0,.023),(.285,1.561,.023),(-.285,1.561,.023),(-.492,0,.023)],(0,0,.012),tar)
    for i in range(-3,4):
        y0, y1 = -1.381+.064*i*i, 1.568-.054*i*i
        b.box((i*.124,(y0+y1)/2,.043),(.119,y1-y0,.041),choice(larch))
    for y,span,z,width in ((-.31,1.294,.32,.306),(.997,1.01,.286,.252),(-1.149,.599,.324,.227)):
        b.box((0,y,z-.032),(span,width,.064),rail)
        b.box((0,y,z*.47),(.105,width*.709,z*.779),oak)
        for s in (-1,1):
            b.box((s*(span*.5-.098),y,z-.085),(.094,width-.051,.053),walnut)
            for d in (-1,1):
                b.blob((s*span*.441,y+d*.074,z),(.014,.014,.007),iron,smooth=True)
    for s in (-1,1):
        b.beam((s*.305,-1.326,.428),(0,-1.828,.576),.065,oak)
    b.pierce([(-.305,-1.349,.435),(0,-1.822,.591),(.305,-1.349,.435)],(0,0,.043),oiled)
    b.rod((0,-1.484,.523),(0,-1.484,.618),.039,dark)
    b.rod((-.101,-1.484,.606),(.101,-1.484,.606),.029,oak)
    b.hoop((0,-1.482,.577),.06,.015,hemp,n=14,tube=6)
    _coil(b,(0,-1.152,.334),.096,.012)
    for s in (-1,1):
        b.rod((s*.255,1.709,.444),(s*.21,1.729,.218),.026,walnut,8)
        b.blob((s*.254,1.731,.432),(.015,.011,.015),bronze, smooth=True)
    b.rod((0,1.697,.422),(0,1.749,.422),.027,bronze,9)
    b.hoop((0,1.742,.373),.056,.01,iron,rot(pi/2,'X'),n=18,tube=5)


def _oar(b, s):
    # Origin at rowlock. Handle centre is 55 cm inboard. Blade tip projects
    # 1.29 m outboard, angled down 8 degrees in the neutral position.
    def point(x):
        return (s*x,0,-.14*x)
    b.rod(point(-.608),point(.921),.024,rail,12,.032,True)
    for lo,hi,r,m in ((-.62,-.453,.028,oak),(-.151,.107,.036,leather),
                       (-.135,-.11,.041,bronze),(.094,.119,.039,bronze),(.713,.735,.032,iron)):
        b.rod(point(lo),point(hi),r,m,12)
    sections = ((.752,.029,.029),(.875,.067,.024),(1.167,.101,.018),
                (1.256,.095,.015),(1.291,.057,.011))
    points = [(s*x,y,-.14*x+z) for x,w,d in sections
              for y,z in ((0,d),(-w,.004),(-w,-.005),(0,-d),(w,-.005),(w,.004))]
    faces = []
    for i in range(len(sections)-1):
        for j in range(6):
            a,c = i*6+j,i*6+(j+1)%6
            faces.append((a,c,c+6,a+6))
    faces.extend([tuple(range(5,-1,-1)),tuple(range(24,30))])
    b.add(points,[f if s>0 else f[::-1] for f in faces],board)
    b.rod(point(.66),point(1.233),.031,oiled,10,.009,True)


def skiff(w):
    w.section("Inshore fishery")
    hull_body, net, catch = Batch(), Batch(), Batch()
    _hull(hull_body)
    w.add('skiff',hull_body)
    for side,key in ((-1,'skiff-left'),(1,'skiff-right')):
        oar = Batch()
        _oar(oar,side)
        w.add(key,oar)
    _creel(net,-.168,-.789,.065,.91)
    _coil(net,(.269,-.812,.085),.134,.018,4)
    _coil(net,(.269,-.812,.116),.112,.018,4)
    def point(u,v):
        x = .141+.345*u-.102*v+.031*sin(4*v)
        y = -.542-.514*v+.03*cos(4*u+v)
        z = .081+(.073+.025*sin(5*u+3*v)+.041*sin(u*pi))*sin(v*pi)
        return x,y,z
    _net(net,point,8,10)
    _fish_box(catch,0,1.026,.286,.704,.367,.226)
    w.add("skiff-nets",net)
    w.add("skiff-catch",catch)


def _jetty(b):
    """Posts cross the waterline. The clear boarding strip runs fore to aft."""
    for i in range(13):
        y = (i-6)*2.2/13
        b.box((0,y,.34),(4,2.2/13-.007,.08),choice(larch))
        for x in (-1.67,-.654,.654,1.67):
            b.blob((x,y,.38),(.015,.014,.006),iron,smooth=True)
    for s in (-1,1):
        for x in (.655,1.664):
            b.box((x*s,0,.213),(.143,2.15,.203),tar)
        b.box((0,s*1.034,.232),(4,.108,.151),walnut)
        # Bound logs below the deck support the bearers.
        for j in range(3):
            y = s*(.68-.239*j)
            b.rod((-1.833,y,.047),(1.845,y,.047),.128,dark,12,.123)
            for end in (-1,1):
                b.rod((end*1.828,y,.047),(end*1.848,y,.047),.096,oak,12)
        for u in (-1,1):
            x,y = u*1.838,s*.944
            b.lathe((x,y,0),[(-.68,.111),(.142,.106),(.459,.105),
                              (.678,.091),(.72,.088),(.736,.079)],timber,14)
            b.rod((x,y,.735),(x,y,.739),.075,wash,14)
            b.lathe((x,y,0),[(.633,.093),(.641,.099),(.687,.099),(.699,.093)],iron,14)
            b.sweep([(x+.115*cos(i*pi/5),y+.115*sin(i*pi/5),.442+.004*i)
                     for i in range(26)],.023,hemp,6)
    # Mooring rope and drooping fender on the outboard face.
    b.sweep([(1.769,-.931,.529),(1.65,-1.027,.401),(1.534,-1.113,.357),
             (1.297,-1.169,.191),(.993,-1.176,.165),(.737,-1.122,.379),(.627,-1.084,.399),
             (.481,-.963,.402),(.341,-.787,.419)],.019,hemp,7)
    _coil(b,(.18,-.779,.401),.166,.019)
    for k in range(4):
        x = 1.128+k*.07
        b.rod((x,-1.159,.205),(x+.055,-1.152,.211),.061,rope,9)
    for x in (-1.759,-1.305):
        _creel(b,x,.47,.381,.936)
    _fish_box(b,-1.394,-.404,.382,.804,.467,.271)
    barrel(b,1.421,.504,.379,.768,False)
    pole = Batch()
    pole.rod((0,0,.30),(0,0,1.96),.062,oak,10,.041)
    pole.rod((0,.086,1.914),(0,-.506,1.914),.031,timber,9)
    pole.beam((0,0,1.524),(0,-.399,1.914),.044,oak)
    lantern(pole,0,-.211,1.676)
    for j in range(3):
        pole.hoop((0,0,1.861+.023*j),.054,.012,hemp,n=10,tube=5)
    pole.into(b,(-1.886,-.131,0),.38)


def _ramp(b):
    for i in range(6):
        y = (i-2.5)/6
        b.box((0,y,-.035),(1.596,1/6-.006,.07),choice(larch))
        for s in (-1,1):
            b.blob((s*.601,y,.001),(.013,.012,.004),iron,smooth=True)
    for s in (-1,1):
        b.box((s*.597,0,-.116),(.121,1,.132),timber)
        b.box((s*.759,0,.034),(.082,.998,.069),walnut)


def _landing(b):
    # Stone foundation above the bank, with a short cantilevered timber apron.
    b.box((0,.246,-.163),(2.964,1.925,.564),mortar)
    for i in range(4):
        f = Batch()
        width,d = (2.977,.916) if i%2==0 else (1.914,1.454)
        blocks(f,0,-d,-.453,width,.587,.153,3)
        f.into(b,(0,.246,0),i*pi/2)
    for s in (-1,1):
        for x in (.521,1.391):
            b.box((x*s,-.999,.046),(.142,1.231,.147),tar)
            b.rod((x*s,-1.415,-.765),(x*s,-1.415,.153),.102,timber,12)
            b.beam((x*s,-1.386,-.391),(x*s,-.841,.06),.105,oak)
    for i in range(5):
        y = -1.62+(i+.5)*.198
        width = 2.91+.07*i
        b.box((0,y,.159),(width,.191,.082),choice(larch))
        for x in (-1.391,-.521,.521,1.391):
            b.blob((x,y,.20),(.014,.014,.006),iron,smooth=True)
    for i in range(12):
        b.box((0,-.637+(i+.5)*.155,.162),(3.026,.15,.076),board)


def _fish_sign(b, p):
    sign = Batch()
    sign.box((0,0,0),(.83,.079,.312),walnut)
    sign.box((0,-.04,0),(.788,.038,.279),woad)
    for s in (-1,1):
        sign.rod((s*.249,0,.127),(s*.249,.023,.361),.014,iron,7)
        sign.rod((s*.249,.016,.339),(s*.249,.398,.339),.024,oak,9)
        for t in (-1,1):
            sign.blob((s*.351,-.059,t*.102),(.018,.01,.018),brass,smooth=True)
    oval = [(-.159,.016),(-.059,.078),(.119,.079),(.22,.041),(.279,.008),
            (.219,-.028),(.107,-.067),(-.047,-.071),(-.16,-.018),(-.267,-.099),
            (-.245,-.004),(-.277,.092)]
    sign.pierce([(x,-.082,z) for x,z in oval],(0,.027,0),brass)
    sign.blob((.164,-.083,.027),(.014,.007,.014),shadow,smooth=True)
    sign.into(b,p)


def _fishhouse(b):
    b.box((0,.241,1.362),(2.887,1.779,2.32),dark)
    b.box((0,.241,2.504),(2.989,1.853,.143),walnut)
    for s in (-1,1):
        side = Batch()
        for i in range(12):
            y = (i-5.5)*.155
            side.box((y,-1.456,1.338),(.148,.048,2.315),choice(larch))
        for x in (-.907,.907):
            side.box((x,-1.486,1.389),(.159,.15,2.387),walnut)
        for z in (.284,.986,2.454):
            side.box((0,-1.489,z),(1.872,.129,.136),timber)
        if s==1:
            window(side,0,-1.514,1.666,.678,.82)
            side.rod((-.791,-1.686,.34),(.659,-1.686,.741),.036,board,10)
            # Hooked oar stored alongside the shed, in a pair of forged forks.
            for x in (-.54,.47):
                side.sweep([(x,-1.469,.526+x*.277),(x,-1.755,.521+x*.277),
                            (x,-1.764,.648+x*.277)],.015,iron,6)
            side.pierce([(-.885,-1.712,.211),(-.903,-1.712,.382),(-.789,-1.712,.421),
                         (-.454,-1.712,.459),(-.431,-1.712,.404),(-.769,-1.712,.241)],
                        (0,.043,0),rail)
        else:
            side.rod((-.827,-1.628,2.033),(.827,-1.628,2.033),.038,board,10)
            for x in (-.727,.727):
                side.beam((x,-1.484,1.854),(x,-1.631,2.054),.056,oak)
            def hanging(u,v):
                return (1.466*(u-.5),-1.632-.042*sin(2*v*pi+u*4)-.051*sin(pi*u),
                        2.052-v*(1.187+.077*cos(3*pi*u))-.168*sin(pi*u))
            _net(side,hanging,16,12)
            for i in range(3):
                side.rod((-.719+i*.719,-1.632,2.043),hanging(i*.5,0),.01,hemp,6)
        side.into(b,(0,.238,0),s*pi/2)
    # Landward doors and shutters. A full-width lintel carries the wall plate.
    backwall = Batch()
    backwall.box((0,-1.122,1.39),(2.91,.121,2.373),plaster)
    entrance(backwall,0,-1.161,.191,.845,1.561)
    for s in (-1,1):
        window(backwall,s*.986,-1.171,1.489,.462,.679,False)
        backwall.box((s*.592,-1.191,1.378),(.11,.141,2.356),walnut)
    for z in (.359,2.333):
        backwall.box((0,-1.193,z),(2.891,.137,.14),timber)
    backwall.into(b,angle=pi)
    # Seaward face. Access to the gangway stays open between the two stalls.
    for x in (-1.436,-.482,.482,1.436):
        b.box((x,-.721,1.337),(.126,.155,2.275),walnut)
        b.beam((x,-.723,1.844),(x,-1.242,2.171),.068,timber)
    b.box((0,-.731,2.387),(3.093,.173,.162),timber)
    for i in range(8):
        b.box(((i-3.5)*.107,-.667,1.207),(.101,.038,2.012),choice(larch))
    for z in (.587,1.787):
        b.box((-.045,-.706,z),(.753,.031,.07),iron)
        for i in range(3):
            b.blob((-.311+.266*i,-.733,z),(.018,.01,.018),bronze,smooth=True)
    b.hoop((.286,-.755,1.041),.053,.012,bronze,rot(pi/2,'X'),n=14,tube=6)
    b.box((.286,-.716,1.097),(.09,.071,.108),iron)
    b.rod((.286,-.748,1.096),(.286,-.783,1.096),.022,bronze)
    for x in (-1.43,-.488,.488,1.43):
        b.box((x,-.776,.361),(.143,.084,.094),iron)
        b.blob((x,-.82,.358),(.015,.008,.015),bronze,smooth=True)
    for s in (-1,1):
        x = s*.967
        b.box((x,-.671,1.432),(.873,.049,1.284),shadow)
        b.box((x,-.806,.955),(.908,.378,.071),rail)
        for k in range(5):
            b.box((x,-.685,.274+k*.146),(.863,.086,.141),choice(larch))
        b.box((x,-.714,2.022),(.858,.101,.103),oiled)
        # Shutters on leather hinges become projecting hoods when open.
        for i in range(6):
            b.box((x+(i-2.5)*.154,-.978,2.245),(.147,.689,.049),choice(larch),rot(.19,'X'))
        b.box((x,-1.311,2.165),(.934,.066,.085),woad)
    _fish_sign(b,(0,-1.012,2.153))
    lantern(b,-1.44,-.765,1.774)
    # The morning catch hangs by its tails from a removable rack.
    b.rod((-1.424,-.943,1.923),(-.49,-.943,1.923),.024,oak,10)
    for x in (-1.398,-.51):
        b.beam((x,-.714,1.881),(x,-.941,1.928),.033,iron)
    for k in range(5):
        x = -1.323+.168*k
        p = (x,-.945,1.596+.033*cos(3*k))
        b.sweep([(x,-.916,1.915),(x,-.947,1.947),(x,-.98,1.913),
                 (x,-.956,p[2]+.202)],.008,hemp,4)
        mackerel(b,p,rot(uniform(-.44,.44))@rot(1.569,'Y'),1.521)
    _creel(b,-1.192,-1.233,.207,1.16)
    _creel(b,-.758,-1.24,.203,.831)
    # The scales sit behind the stock rather than in the way of the porters.
    balance(b,.961,-.882,.994)
    for x in (.681,1.212):
        b.box((x,-1.241,.467),(.107,.328,.552),oak)
    b.box((.963,-1.241,.761),(.908,.492,.075),oiled)
    _fish_box(b,.963,-1.253,.803,.837,.374,.201)


def wharf(w):
    w.section("Landing and drying room")
    base,walls,roofs = Batch(),Batch(),Batch()
    _landing(base)
    _fishhouse(walls)
    cap = Batch()
    gables(cap,2.927,1.89,2.441,1.017,lime)
    pitched(cap,2.996,1.899,2.528,.998,cedar,.135,.188)
    for s in (-1,1):
        for v in (-1,1):
            cap.beam((s*1.693,v*.485,3.034),(s*1.693,-v*.158,3.698),.066,oak)
        cap.rod((s*1.693,-.569,2.662),(s*1.693,.574,2.662),.047,walnut,9)
    cap.into(roofs,(0,.242,.129))
    # A short weather vane with a tapering tail of coloured cloth.
    roofs.rod((-.862,.242,3.619),(-.862,.242,4.232),.024,iron,10)
    roofs.blob((-.862,.242,4.189),(.059,.059,.059),brass,smooth=True)
    def wind(u,v):
        return (-.862+.846*u,.242+.119*sin(u*6.2)*u,4.116-.217*v-.135*u+.076*sin(4*u)+.105*u*v)
    roofs.patch(13,4,wind,team,True)
    roofs.sweep([wind(i/14,1) for i in range(15)],.008,willow,5)
    w.add('wharf-base',base)
    w.add('wharf-walls',walls)
    w.add('wharf-roof',roofs)
    ramp,quay = Batch(),Batch()
    _ramp(ramp)
    _jetty(quay)
    w.add('wharf-ramp',ramp)
    w.add('wharf-quay',quay)


def make(w):
    wharf(w)
    skiff(w)
