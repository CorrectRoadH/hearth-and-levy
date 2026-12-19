"""Armour store and outlaw bivouac. All working dimensions are in metres."""
from math import cos, pi, sin, sqrt
from random import choice, uniform

from forms import (Batch, Vector, rot, material, board, oak, timber, dark, leather, iron,
                   bronze, steel, brass, charcoal, shadow, stone, limestone, cream, cloth,
                   team, paint, bark, grain, copper, slate, earth)
from .joinery import (ashlar, arch, blocks, lantern, pitched, plinth, mortar, walnut, oiled,
                      lime, umber, fired, sandstone, pot, amber)
from .markets import madder, russet, woad, sage, bolt
from .yard import barrel, crate, hemp, woodpile

blue_steel = material("Blued iron", "424450", 1, .81, .42)
polish = material("Sword edge", "dce1dd", 1, .77, .29)
hinge = material("Blacksmith's scale", "302926", 1, .66, .424)
canvas = material("Oiled sailcloth", "ba9566", 3)
seam = material("Saddle stitch", "e0bb87", 3)
awning = material("Waxed canvas", "a97853", 3)
rust = material("Red earth dye", "824238", 3)
ash = material("Wood ash", "61544c", 7)
ember = material("Hot embers", "e4661f", 11, .02, .68)


def arming_sword(b, p, angle=0, size=1):
    """A diamond-ground blade. Its centre ridge continues to the point."""
    sword = Batch()
    rows = ((-.011,.037,.009),(.097,.036,.009),(.693,.024,.006),(.809,.018,.004),(.901,.001,.001))
    pts = [(x,y,z) for z,w,t in rows for x,y in ((0,-t),(w,0),(0,t),(-w,0))]
    faces = []
    for i in range(len(rows)-1):
        for j in range(4):
            a, c = i*4+j,i*4+(j+1)%4
            faces.append((a,c,c+4,a+4))
    sword.add(pts,faces,polish)
    sword.sweep([(-.143,0,.031),(-.118,0,.017),(-.041,0,-.004),(0,0,0),
                 (.041,0,-.004),(.118,0,.017),(.143,0,.031)],
                [.015,.011,.015,.024,.015,.011,.015],brass,8)
    sword.lathe((0,0,0),[(-.207,.016),(-.164,.018),(-.034,.024),(-.011,.021)],leather,12)
    for z in (-.188,-.147,-.113,-.081,-.039):
        sword.hoop((0,0,z),.019 if z<-.10 else .022,.0027,bronze,n=10,tube=4)
    sword.rod((0,-.021,-.215),(0,.021,-.215),.034,brass,12)
    sword.rod((0,-.025,-.215),(0,.026,-.215),.021,blue_steel,12)
    sword.verts = [rot(angle,'Y')@Vector(v)*size for v in sword.verts]
    sword.into(b,p)


def heater_shield(b,p,height,colour=paint,trim=brass):
    """Bowed heater shield with applied rim, heraldic chevron and forged boss."""
    face = Batch()
    stations = ((-.52,.007),(-.463,.089),(-.36,.202),(-.228,.296),
                (-.09,.349),(.057,.379),(.269,.393),(.479,.393))

    def panel(x,z,d=0):
        return (x,d+.671*x*x,z)
    for side in (-1,1):
        depth = .039 if side>0 else 0
        pts = [panel((i/12-.5)*2*w,z,depth) for z,w in stations for i in range(13)]
        faces = []
        for j in range(len(stations)-1):
            for i in range(12):
                k = j*13+i
                f = (k,k+1,k+14,k+13)
                faces.append(f if side<0 else f[::-1])
        face.add(pts,faces,colour if side<0 else walnut,True)
    path = [panel(w,z,.013) for z,w in stations]+[
        panel(.393-i*.0655,.479,.013) for i in range(1,12)]+[
        panel(-w,z,.013) for z,w in reversed(stations)]
    face.sweep(path,.028,trim,7,close=True)
    for s in (-1,1):
        face.patch(7,2,lambda u,v:panel(s*u*(.359+.016*v),.144-.171*u+.092*v,-.006),cloth,True)
        for z,w in stations[2::2]:
            face.blob(panel(s*(w-.047),z,-.004),(.016,.012,.016),trim,smooth=True)
    face.lathe((0,-.004,.023),[(0,.145),(.027,.137),(.034,.096),(.098,.057),(.114,.016)],
               blue_steel,20,rot(pi/2,'X'),True)
    face.hoop((0,-.031,.023),.111,.012,trim,rot(pi/2,'X'),n=20,tube=5)
    face.verts = [Vector(v)*height for v in face.verts]
    face.into(b,p)


def corselet(b,p,stand=True):
    """Display stand with lapped faulds, rolled neckline, gorget and sallet."""
    x,y,z = p
    if stand:
        b.box((x,y,z+.041),(.384,.29,.082),timber)
        b.rod((x,y,z),(x,y,z+1.102),.048,oak,12)
        b.rod((x-.257,y,z+.811),(x+.257,y,z+.811),.045,oak,10)
    for j in range(3):
        b.lathe((x,y,z+.141+j*.076),[(0,.242-.016*j,.176-.015*j),
                  (.012,.251-.016*j,.178-.015*j),(.092,.218-.013*j,.157-.014*j)],
                blue_steel if j%2==0 else steel,22,smooth=True,caps=False)
    b.lathe((x,y,z),[(.318,.198,.151),(.347,.194,.154),(.463,.187,.155,-.013),
                      (.634,.238,.202,-.024),(.752,.241,.169,-.016),(.85,.188,.114,-.014),
                      (.872,.142,.117)],steel,28,smooth=True)
    b.lathe((x,y,z),[(.376,.201,.166,-.008),(.438,.197,.163,-.009)],leather,24,caps=False)
    b.box((x,y-.178,z+.405),(.087,.018,.049),brass)
    for s in (-1,1):
        for j in range(3):
            b.lathe((x+s*(.257-.022*j),y,z+.665+.059*j),
                    [(0,.098,.161),(.012,.103,.167),(.07,.093,.149),(.115,.057,.108)],
                    steel if j!=1 else blue_steel,18,smooth=True)
    b.lathe((x,y,z),[(.85,.188,.154),(.89,.146,.139),(.94,.105,.097)],blue_steel,22,smooth=True)
    if not stand:
        return
    b.lathe((x,y,z),[(.948,.145,.19,.012),(.981,.137,.183,.013),(1.069,.131,.15),
                      (1.121,.123,.137),(1.169,.096,.108),(1.213,.034,.033)],
            steel,24,smooth=True)
    for h,m in ((1.006,shadow),(1.032,brass)):
        b.sweep([(x+.128*sin(a*.2),y-.174*cos(a*.2),z+h) for a in range(-5,6)],
                .014 if m==shadow else .006,m,6)


def _coffer(b,p,open_lid=False):
    box = Batch()
    for s in (-1,1):
        for i in range(4):
            box.box((0,s*.239,.067+i*.106),(.869,.046,.102),choice((oiled,oak)))
            box.box((s*.426,0,.067+i*.106),(.045,.442,.102),timber)
        for x in (-.316,.316):
            box.box((x,s*.264,.218),(.077,.022,.442),hinge)
            for z in (.062,.198,.368):
                box.blob((x,s*.276,z),(.014,.009,.014),bronze,smooth=True)
        box.hoop((s*.461,0,.224),.064,.012,iron,rot(pi/2,'Y'),n=14,tube=6)
        box.box((s*.463,0,.279),(.04,.087,.063),iron)
    box.box((0,0,.034),(.91,.528,.058),dark)
    box.box((0,-.273,.314),(.131,.032,.129),hinge)
    box.blob((0,-.295,.328),(.018,.011,.026),brass,smooth=True)
    lid = Batch()
    for i in range(9):
        a = (i+.5)*pi/9
        lid.box((0,.263*cos(a)-.263,.123*sin(a)),(.886,.09,.033),choice((oak,timber)),
                rot(-.589*cos(a),'X'))
    for x in (-.449,-.312,.312,.449):
        pts = [(x,.271*cos(i*pi/14)-.263,.153*sin(i*pi/14)) for i in range(15)]
        lid.sweep(pts,.021,hinge,6)
    for x in (-.445,.414):
        lid.pierce([(x,.259*cos(i*pi/12)-.263,.123*sin(i*pi/12)) for i in range(13)],
                   (.032,0,0),walnut)
    for x in (-.313,.313):
        box.rod((x-.054,.258,.439),(x+.054,.258,.439),.029,hinge,10)
        box.rod((x-.059,.258,.439),(x+.059,.258,.439),.016,bronze,10)
    if open_lid:
        lid.verts = [rot(-1.82,'X')@Vector(v) for v in lid.verts]
    lid.into(box,(0,.263,.445))
    box.into(b,p)


def _gate(b):
    y = -1.276
    b.box((0,y,1.058),(1.274,.12,1.638),shadow)
    # The door sits within an arched stone reveal, in two iron-bound leaves.
    b.rod((0,y+.051,1.841),(0,y-.069,1.841),.639,shadow,34)
    for s in (-1,1):
        for i in range(5):
            x = .013+.124*(i+.5)
            h = 1.572+sqrt(.636**2-x*x)
            b.box((s*x,y-.083,.257+h/2),(.119,.087,h),choice((oak,timber,oiled)))
        for j in range(6):
            b.box((s*.741,y-.034,.385+.264*j),(.227,.267,.254),choice(ashlar))
        b.box((s*.741,y-.054,1.829),(.282,.309,.132),limestone)
        b.box((s*.741,y-.036,.343),(.295,.316,.211),sandstone)
        for j,z in enumerate((.475,1.074,1.695,2.027)):
            w = .53 if j<3 else .43
            b.box((s*(w/2+.042),y-.147,z),(w,.037,.061),hinge)
            for dx in (.102,.261,w):
                b.blob((s*dx,y-.173,z),(.016,.011,.016),bronze,smooth=True)
            if j<3:
                b.rod((s*.568,y-.151,z-.087),(s*.568,y-.151,z+.087),.031,iron,10)
        b.box((s*.055,y-.132,1.314),(.043,.035,2.123),iron)
        b.box((s*.207,y-.153,1.359),(.121,.041,.151),hinge)
        b.rod((s*.207,y-.16,1.386),(s*.207,y-.209,1.386),.024,bronze,10)
        b.hoop((s*.207,y-.192,1.321),.069,.014,bronze,rot(pi/2,'X'),n=18,tube=6)
    arch(b,0,y-.206,1.828,.639,.201,stone,.268,13)


def _grille(b,x,y,z,w,h):
    b.box((x,y,z),(w+.121,.112,h+.063),walnut)
    b.box((x,y-.067,z),(w,.041,h),shadow)
    for s in (-1,1):
        b.box((x+s*.5*w,y-.109,z),(.052,.143,h+.009),limestone)
        b.box((x,y-.118,z+s*.5*h),(w+.178,.173,.093),limestone)
    for i in (-1,0,1):
        b.rod((x+i*w*.253,y-.108,z-.469*h),(x+i*w*.253,y-.108,z+.469*h),.016,iron,8)
    for s in (-1,1):
        b.rod((x-w*.482,y-.125,z+s*h*.199),(x+w*.482,y-.125,z+s*h*.199),.012,iron,7)


def _weapons(b):
    for s in (-1,1):
        rack = Batch()
        for x in (-.284,.284):
            rack.box((x,0,.52),(.068,.087,1.068),oak)
            rack.box((x,0,.051),(.097,.361,.099),timber)
        for z in (.147,.833):
            rack.box((0,-.056,z),(.699,.079,.082),walnut)
            for x in (-.284,.284):
                rack.blob((x,-.096,z),(.016,.01,.016),brass,smooth=True)
        if s==1:
            for k in (-1,0,1):
                x = k*.222
                length = (1.532,1.74,1.689)[k+1]
                rack.rod((x,-.123,.057),(x,.036,length),.022,oak,10,.018)
                rack.lathe((x,.036,length),[(0,.026),(.081,.024),(.117,.051),(.296,.002)],steel,6)
                rack.rod((x,.031,length-.064),(x,.038,length+.01),.024,bronze,10)
            heater_shield(rack,(0,-.174,.511),.824)
        else:
            for k in (-1,0,1):
                arming_sword(rack,(k*.228,-.105,.881+.029*(k==0)),pi,.808)
                for n in (-1,1):
                    x = k*.228+n*.051
                    rack.sweep([(x,-.071,.824),(x,-.127,.824),(x,-.133,.857)],
                               .009,iron,6)
            for x in (-.165,.165):
                rack.box((x,-.111,.225),(.059,.075,.121),iron)
        rack.into(b,(s*1.144,-1.532,.003))


def armoury(w):
    w.section("Quartermaster's vault")
    base,walls,roof = Batch(),Batch(),Batch()
    plinth(base,3.136,2.344,.253)
    for i in range(2):
        base.box((0,-1.537-.247*i,.167-.105*i),(1.451+.123*i,.465,.189),limestone)
    walls.box((0,0,1.522),(3.047,2.277,2.517),mortar)
    for i in range(4):
        f = Batch()
        width,y = (2.31,-1.511) if i%2 else (3.07,-1.128)
        blocks(f,0,y,.276,width,2.521,.167,10,.464)
        for s in (-1,1):
            for j in range(9):
                size = .268 if (j+i)%2 else .345
                f.box((s*(width*.5-size*.5+.066),y-.061,.418+.279*j),
                      (size,.197,.266),choice((limestone,stone,sandstone)))
        for z in (.467,2.614,2.747):
            f.box((0,y-.081,z),(width+.151,.197,.093),limestone if z!=2.614 else sandstone)
        if i%2:
            _grille(f,0,y-.117,1.82,.507,.893)
            for s in (-1,1):
                f.box((s*.771,y-.124,1.546),(.126,.182,2.039),timber)
                for h in (.657,2.31):
                    f.box((s*.771,y-.178,h),(.149,.108,.119),hinge)
                    f.blob((s*.771,y-.234,h),(.019,.013,.019),bronze,smooth=True)
        elif i==2:
            for x in (-.794,.794):
                _grille(f,x,y-.118,1.687,.467,.982)
            heater_shield(f,(0,-1.362,1.791),.795)
        f.into(walls,angle=i*pi/2)
    _gate(walls)
    for s in (-1,1):
        lantern(walls,s*1.153,-1.255,2.381)
    _weapons(walls)
    goods = Batch()
    _coffer(goods,(0,0,.008))
    goods.box((0,0,.616),(.481,.379,.047),walnut)
    corselet(goods,(0,0,.644))
    goods.into(walls,(1.963,.012,0),pi/2)
    goods = Batch()
    _coffer(goods,(0,0,.008))
    goods.into(walls,(-1.961,.254,0),-pi/2)
    barrel(walls,-1.963,-.529,.019,.898)
    # Front and rear stone gables. The crossed blades and shield identify
    # the vault from command height without relying on an overhead badge.
    for s in (-1,1):
        f = Batch()
        f.pierce([(-1.557,-1.179,2.729),(0,-1.179,4.303),(1.557,-1.179,2.729)],(0,.195,0),lime)
        f.box((0,-1.204,2.847),(3.179,.187,.171),walnut)
        for side in (-1,1):
            f.beam((side*1.415,-1.224,2.819),(0,-1.224,4.244),.14,timber)
            f.beam((side*.781,-1.201,2.839),(side*.369,-1.201,3.817),.089,oak)
        if s==-1:
            for j in (-1,1):
                arming_sword(f,(-j*.476,-1.468-.026*j,3.136),j*1.121,1.543)
                f.rod((j*.476,-1.218,3.137),(j*.476,-1.463,3.137),.026,iron,9)
            f.rod((0,-1.204,3.411),(0,-1.561,3.411),.029,iron,9)
            heater_shield(f,(0,-1.582,3.411),.796)
        else:
            _grille(f,0,-1.206,3.383,.32,.548)
        f.into(roof,angle=0 if s==-1 else pi)
    cover = Batch()
    pitched(cover,2.449,3.113,2.908,1.511,umber,.156,.223)
    cover.into(roof,angle=pi/2)
    for s in (-1,1):
        roof.box((0,s*1.449,4.368),(.153,.031,.153),blue_steel,rot(pi/4,'Y'))
        roof.rod((0,s*1.461,4.371),(0,s*1.492,4.371),.037,bronze,9)
    # Compact louvred ridge vent. Keep the roof continuous around its shoe.
    roof.box((0,.443,4.419),(.664,.617,.831),walnut)
    roof.box((0,.443,4.569),(.739,.702,.077),timber)
    for i in range(4):
        face = Batch()
        for j in range(4):
            face.box((0,-.337,4.623+j*.072),(.549,.182,.032),oiled,rot(.38,'X'))
        for s in (-1,1):
            face.box((s*.302,-.309,4.681),(.071,.081,.373),timber)
        face.into(roof,(0,.443,0),i*pi/2)
    roof.lathe((0,.443,0),[(4.846,.617),(4.891,.662),(5.054,.401),(5.234,.063)],
               blue_steel,4,rot(pi/4))
    roof.lathe((0,.443,0),[(5.203,.053),(5.258,.044),(5.312,.072),(5.402,.012)],brass,10)
    w.add("armoury-base",base)
    w.add("armoury-walls",walls)
    w.add("armoury-roof",roof)


def _roll(b,p,radius,width,colour):
    x,y,z = p
    for s in (-1,1):
        b.rod((x+s*.47*width,y,z),(x+s*.51*width,y,z),radius*.974,colour,16,radius*.912,True)
        for f in (.41,.76):
            b.hoop((x+s*.512*width,y,z),radius*f,.004,walnut,rot(pi/2,'Y'),n=14,tube=4)
        b.rod((x+s*.278*width,y,z),(x+s*.341*width,y,z),radius*1.064,leather,16)
    b.rod((x-.479*width,y,z),(x+.479*width,y,z),radius,colour,16,smooth=True)


def _bed(b,x,y,w,length,colour):
    """A bedroll, straw mattress and blanket with two turned edges."""
    b.box((x,y,.061),(w,length,.098),leather)
    _roll(b,(x,y+length*.349,.221),.116,w*.929,colour)
    def cover(u,v):
        return (x+(u-.5)*(w+.111),y+(v-.589)*length*.777,
                .156+.014*sin(3*v+5*u)+.009*cos(27*u+v*4)-.111*(2*u-1)**12)
    b.patch(15,7,cover,colour,True)
    for j in (.031,.089):
        b.patch(15,1,lambda u,v:Vector(cover(u,j+v*.021))+Vector((0,0,.006)),seam,True)


def _peg(b,p):
    x,y,z = p
    b.rod((x-.014,y,-.123),(x+.016,y,z+.036),.019,timber,8,.024)
    b.rod((x+.016,y,z+.036),(x+.017,y,z+.042),.021,board,8)
    b.hoop((x+.012,y,z-.004),.026,.007,hemp,n=10,tube=5)


def _tent(b, width, length, height, large):
    """Pitch cloth over a sagged ridge with tied flaps and an offset rain fly."""
    dx,dy = .5*width,.5*length
    ridge = 0 if large else -.183
    shade = canvas if large else awning
    poles = (0,1) if large else (1,)
    for k in poles:
        y = (2*k-1)*(dy-.051)
        b.rod((ridge+.012,y,-.183),(ridge,y,height+.087),.042,bark,10,.033)
    b.sweep([(ridge,(j/16-.5)*(length+.196),height-.078*sin(pi*j/16))
             for j in range(17)],.034,oak,9)
    b.sweep([(ridge,dy-.017*sin(pi*j/12),
              height*(1-j/12)-.019) for j in range(13)],.017,leather,5)
    for s in (-1,1):
        b.rod((s*dx*.787,-dy+.031,.022),(ridge,-dy+.031,height+.016),.033,timber,9,.024)
    for j in range(3):
        b.hoop((ridge,-dy-.047,height),.043+.005*j,.008,hemp,
               rot(pi/2,'X')@rot((j-1)*.53),n=10,tube=5)
    if large:
        _bed(b,.306,.028,.556,length*.88,woad)
        _bed(b,-.337,.026,.551,length*.86,rust)
    else:
        _bed(b,.017,.04,.608,length*.922,sage)
    for s in (-1,1):
        def canvas_point(u,v,off=0):
            # Tension between the pole and the ground rope, with small folds
            # spreading from the pegged corners and collecting at the eaves.
            mid = sin(pi*u)
            wave = (.012*sin(42*u+4*v)+.017*sin(23*u-3*v)+.031*sin(8*u+v*4))*v
            wave += .031*sin(21*u-12*v)*sin(pi*v)*mid
            d = s*dx-ridge
            x = ridge+d*v+s*(wave-.068*sin(pi*v)*mid+off)
            y = (u-.5)*(length-.051*sin(pi*v))-.043*sin(5*v)*mid
            z = height*(1-v)-.078*mid*(1-.64*v)+.052*wave+off*.67
            z += .031*cos(13*u+.42)*v**6+.016*sin(26*u+.88*v)*v**4-.029*v**7
            return Vector((x,y,z))
        # Orient both slopes outwards. A strip just below the ground hides
        # the transition on gently rolling sites.
        b.patch(26,13,lambda u,v:canvas_point(1-u if s>0 else u,v*1.024),shade,True)
        for j in (0,.234,.49,.74,.998):
            def stitch(v):
                return canvas_point(j,v,.011)
            b.sweep([stitch(k/14) for k in range(15)],.007,hemp,5)
            if j in (0,.998):
                b.sweep([canvas_point(j,k/14,.004) for k in range(15)],.016,leather,5)
        for shift in (.036,.916):
            b.patch(32,2,lambda u,v:canvas_point(u,shift+.026*v,.013),rust if large else walnut,True)
        if (s>0)==large:
            # Irregular repairs, shaded into the canvas between the seams.
            for x,z,w,h in ((.286,.68,.126,.126),(.556,.489,.113,.161)):
                def mend(u,v):
                    return canvas_point(x+u*w+.008*v,z+v*h+.022*u,.012)
                b.patch(6,5,mend,awning if large else canvas,True)
                for j in (0,1):
                    b.sweep([mend(i/6,j) for i in range(7)],.004,seam,4)
        for u in (0,.49,1):
            end = canvas_point(u,1)
            peg = (end.x+s*.107,end.y+.055*(2*u-1),.112)
            _peg(b,peg)
            b.rod(canvas_point(u,.924),peg,.01,hemp,6)
            if u==.49:
                peg = (end.x+s*.235,end.y-.129,.146)
                _peg(b,peg)
                anchor = canvas_point(u,.58,.016)
                b.sweep([anchor,(anchor+Vector(peg))*.5-Vector((0,0,.049)),peg],.011,hemp,5)
        # Close the back around the ridge post. Both front flaps are tied
        # back near hip height. Curling the hems leaves the bunks visible.
        def end_panel(u,v,front):
            v = .014+.994*v
            outer = canvas_point(0 if front else 1,v)
            if front:
                tie = (.459 if large else .35)+.411*sin(v*pi)**4
                inside = ridge+(outer.x-ridge)*tie
            else:
                inside = ridge
            x = outer.x*u+(1-u)*inside
            y = outer.y+.056*sin(u*pi)*sin(v*pi)+.018*sin(12*u+v*3)*v
            if front:
                y -= .112*(1-u)*v+.051*sin(pi*u)
            return Vector((x,y,outer.z))
        for front in (True,False):
            reverse = (s>0)==front
            b.patch(9,16,lambda u,v:end_panel(1-u if reverse else u,v,front),shade,True)
        b.sweep([end_panel(0,j/20,True) for j in range(21)],.019,rust,6)
        knot = end_panel(.5,.513,True)
        b.sweep([knot+Vector((.069*cos(j*pi/6),.046*sin(j*pi/6),.021*cos(j*pi/6)))
                 for j in range(12)],.011,hemp,5,close=True)
        b.sweep([knot,knot+Vector((-.022,-.057,-.041)),knot+Vector((.021,-.067,-.19))],.009,hemp,5)
    b.sweep([(ridge,(j/18-.5)*length,height-.078*sin(pi*j/18)+.014)
             for j in range(19)],.021,rust,6)
    b.hoop((ridge,-dy-.057,height),.053,.013,hemp,rot(pi/2,'X'),n=12,tube=5)


def _stew(b):
    # Ash, live coals, split kindling and a kettle suspended from a tripod.
    b.lathe((0,0,0),[(-.117,.462),(.036,.47),(.053,.365)],ash,n=26)
    for i in range(14):
        a = 2*pi*i/14
        r = uniform(.442,.48)
        b.blob((r*cos(a),r*sin(a),.068),(.131,.117,uniform(.118,.169)),
               choice((slate,ashlar[0],stone,ashlar[-1])),.16,2,rot(a))
    for i in range(12):
        a = 2*pi*i/12
        r = uniform(.047,.221)
        b.blob((r*cos(a),r*sin(a),.092),(.069,.052,.046),ember,.129,1,rot(a))
    for i in range(7):
        a = 2*pi*i/7
        x,y = cos(a),sin(a)
        b.rod((.367*x,.367*y,.085),(.108*x-.054*y,.108*y+.054*x,.229),.054,
              charcoal if i%3 else bark,9,.034)
        b.rod((.354*x,.354*y,.089),(.376*x,.376*y,.079),.043,ash,8,.036)
    for i in range(3):
        a = i*2*pi/3+pi/2
        b.rod((.648*cos(a),.648*sin(a),-.081),(-.079*cos(a),-.079*sin(a),1.277),
              .028,bark,9,.021)
        b.hoop((0,0,1.086+.028*i),.069,.016,hemp,n=12,tube=5)
    b.rod((0,0,1.133),(0,0,.899),.012,hinge,7)
    b.sweep([(0,0,.919),(-.041,0,.889),(-.026,0,.858),(.027,0,.858),(.048,0,.909)],
            .009,iron,6)
    b.sweep([(.224*cos(i*pi/16),0,.677+.188*sin(i*pi/16)) for i in range(17)],.011,iron,6)
    b.lathe((0,0,0),[(.427,.091),(.446,.149),(.518,.196),(.608,.211),(.652,.198),
                      (.678,.219),(.691,.216),(.69,.198),(.637,.181)],hinge,24,smooth=True)
    b.hoop((0,0,.674),.216,.013,iron,n=24,tube=6)
    b.rod((0,0,.625),(0,0,.651),.183,russet,24)


def _log(b,a,c,r):
    direction = (Vector(c)-Vector(a)).normalized()
    b.rod(a,c,r,bark,13,.954*r)
    for p,s in ((Vector(a),-1),(Vector(c),1)):
        b.rod(p,p+direction*.004*s,r*.858,board,13)
        b.rod(p+direction*.004*s,p+direction*.007*s,r*.627,oak,11)
        b.rod(p+direction*.007*s,p+direction*.009*s,r*.44,board,12)
    # Split bark. Keep the strips short of either sawn face.
    up = Vector((0,0,1))
    across = direction.cross(up).normalized()
    for i in range(16):
        angle = (i+uniform(.067,.914))*pi/16
        start, end = uniform(.043,.402), uniform(.487,.954)
        points = []
        for j in range(5):
            u = start+(end-start)*j/4
            theta = angle+.074*sin(8*u+i)
            offset = r*(.989-.046*u)*(up*sin(theta)+across*cos(theta))
            points.append(Vector(a).lerp(Vector(c),u)+offset)
        b.sweep(points,[.003,.006,.009,.006,.003],dark if i%2 else timber,4)


def _plunder(b):
    coffer = Batch()
    _coffer(coffer,(0,0,.017),True)
    coffer.box((0,0,.396),(.817,.437,.05),leather)
    _roll(coffer,(-.119,.076,.487),.087,.539,madder)
    for x,y,n in ((.242,-.092,6),(.329,.06,4),(.173,.119,3),(.127,-.124,5)):
        for i in range(n):
            p = (x+uniform(-.012,.012),y+uniform(-.012,.012),.427+.013*i)
            coffer.lathe(p,[(0,.041),(.009,.041),(.013,.036)],brass,11)
    coffer.lathe((-.204,-.104,.426),[(0,.073),(.014,.062),(.033,.026),(.113,.016),
                  (.127,.054),(.194,.073),(.228,.074),(.231,.066),(.194,.064)],brass,14,smooth=True)
    coffer.into(b,(-1.133,-1.281,.005),-.237)
    # Bolt of wool, pot, bundle of arrows and a stolen shield beside the box.
    barrel(b,-1.897,-.561,.012,.919)
    bolt(b,-1.989,-.594,.796,woad,.088,-.32)
    bolt(b,-1.793,-.568,.794,madder,.092,-.31)
    crate(b,-1.762,-1.266,.015,.419,.422,.368)
    pot(b,(-1.776,-1.268,.098),.196,choice(fired))
    for x in (-1.839,-1.782,-1.761):
        h = uniform(1.013,1.16)
        a = Vector((x,-1.265,.326))
        c = Vector((x+uniform(-.103,.113),-1.266+uniform(-.082,.113),h))
        b.rod(a,c,.008,oak,7)
        for s in (-1,1):
            d = Vector((s*.027,0,-.047))
            b.add([c,c+d,c+d-Vector((0,0,.061)),c-Vector((0,0,.131))],[(0,1,2,3)],cloth)
    guard = Batch()
    heater_shield(guard,(0,0,0),.673,madder,iron)
    guard.verts = [rot(-.382,'X')@Vector(v) for v in guard.verts]
    guard.into(b,(-1.848,-1.533,.35),-.424)
    sword = Batch()
    arming_sword(sword,(0,0,0),pi/2,.889)
    sword.verts = [rot(.017,'Y')@rot(pi/2,'X')@Vector(v) for v in sword.verts]
    sword.into(b,(-.392,-1.975,.292),-.108)
    # Camp tools and a chopping block opposite the stolen goods.
    b.lathe((1.889,-.939,0),[(-.113,.21),(.062,.206),(.147,.177),(.382,.165)],bark,13)
    b.rod((1.889,-.939,.38),(1.889,-.939,.387),.144,board,14)
    b.rod((1.83,-.941,.403),(2.21,-.985,1.044),.023,oak,10,.03)
    b.pierce([(1.749,-.968,.371),(1.683,-.968,.52),(1.902,-.968,.497),
              (1.928,-.968,.426)],(0,.063,0),steel)


def _standard(b):
    pole = Batch()
    pole.rod((0,0,-.189),(0,0,2.456),.042,bark,11,.024)
    pole.rod((0,0,2.43),(0,0,2.514),.029,hinge,10)
    pole.lathe((0,0,2.479),[(0,.027),(.071,.054),(.203,.003)],iron,6)
    for z in (1.906,2.389):
        for j in range(3):
            pole.hoop((0,0,z+j*.017),.033,.009,hemp,n=12,tube=5)

    def fly(u,v):
        tail = .968-.361*(1-abs(2*v-1))-.061*sin(22*v)**8
        x = tail*u
        return Vector((x,.113*sin(7*x+1.1*v)*u,2.408-.466*v-.161*x+.057*sin(5*x)*u))
    pole.patch(24,18,fly,rust,True)
    for v in (.051,.9):
        pole.patch(24,2,lambda i,j:fly(i,v+.043*j)+Vector((0,-.006,0)),leather,True)
    for s in (-1,1):
        pole.patch(8,2,lambda i,j:fly(.141+i*.216,.5+s*(i-.5)*.589+.067*(j-.5))
                   +Vector((0,-.009,0)),seam,True)
    pole.into(b,(.46,1.258,0),.22)


def camp(w):
    w.section("The outlaw company")
    b,t,goods = Batch(),Batch(),Batch()
    fire = Batch()
    _stew(fire)
    fire.into(b,(.08,-.87,0))
    _log(b,(.962,-1.873,.131),(1.671,-1.147,.126),.163)
    _log(b,(-.647,-1.947,.121),(.43,-2.064,.124),.146)
    pile = Batch()
    woodpile(pile,0,0,0,.658)
    pile.into(b,(.459,1.886,0),-.389)
    for x,y,width,length,height,a,large in (
            (-.821,.764,1.958,2.031,1.786,.351,True),
            (1.449,.454,1.284,1.819,1.311,-.261,False)):
        tent = Batch()
        _tent(tent,width,length,height,large)
        tent.into(t,(x,y,0),a)
    _standard(t)
    _plunder(goods)
    w.add("camp-base",b)
    w.add("camp-tents",t)
    w.add("camp-loot",goods)


def make(w):
    armoury(w)
    camp(w)
