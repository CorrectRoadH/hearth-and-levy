"""A pasture ewe in seven moving pieces. In the workshop +X is the animal's
left, -Y is forward and Z is up. Neck, hock and fetlock origins match sheep.hpp.
"""
from math import cos, exp, pi, sin, sqrt
from mathutils import noise
from forms import Batch, Vector, rot, material, leather, brass, shadow

# Negative metalness takes the lifetime tint chosen from the animal's ID.
wool = material("Natural fleece", "dbc9a9", 3, -1, .95)
stubble = material("Short fleece", "b6a283", 3, -1, .94)
tip = material("Weathered wool tips", "c5b398", 3, -1, .92)
hair = material("Guard hair", "695545", 6, -1, .83)
brow = material("Light guard hair", "7b644f", 6, -1, .84)
lid = material("Eyelid leather", "382c23", 6, 0, .64)
horn = material("Hoof", "352b21", 6, 0, .52)
muzzle = material("Muzzle", "463732", 6, 0, .46)
nostril = material("Nostril", "1b1312", 0, 0, .62)
ear = material("Ear lining", "98675a", 8, 0, .79)
iris = material("Amber eye", "6e522e", 0, .04, .21)
pupil = material("Horizontal pupil", "100d0a", 0, 0, .18)
glint = material("Corneal glint", "eadfbe", 0, 0, .14)


def sections(keys, count):
    """Cubic tangents in a sectioned form, sampled between each pair of rings."""
    for i in range(len(keys) - 1):
        a, b = keys[max(0, i-1)], keys[i]
        c, d = keys[i+1], keys[min(len(keys)-1, i+2)]
        for j in range(count):
            t = j / count
            yield tuple(y + .5*t*((u-x) + t*(2*x-5*y+4*u-v + t*(3*(y-u)+v-x)))
                        for x, y, u, v in zip(a, b, c, d))
    yield keys[-1]


def loft(batch, keys, n, steps, surface, mat, invert=False):
    verts, faces = [], []
    for item in sections(keys, steps):
        start = len(verts)
        for j in range(n):
            verts.append(surface(2*pi*j/n, *item))
            if start:
                a, b = start+j, start+(j+1)%n
                faces.append((a-n, b-n, b, a))
    faces += [tuple(reversed(range(n))), tuple(range(start, start+n))]
    if invert:
        faces = [tuple(reversed(f)) for f in faces]
    batch.add(verts, faces, mat, True)


def nap(p, normal, depth):
    # Ridges run between neighbouring locks. A second fibre scale and
    # distortion of the growth field avoid a grid or a spotted coat.
    field = Vector((p.x * 13.7, p.y * 13, p.z * 10.4))
    field += .52*noise.noise_vector(field*.86)
    d = noise.voronoi(field)[0]
    valley = exp(-5.74*abs(d[0]-d[1]))
    curl = noise.noise(field*2.24)
    ripple = noise.noise(field*4.3)
    height = .28 - .60*valley + .41*curl + .22*ripple + .65*noise.noise(field*.49)
    return p + normal * (depth*height)


def torso(w):
    # Distance forward along the spine, half breadth, belly, topline.
    keys = [(-.528,.020,.607,.664),(-.506,.098,.491,.762),(-.444,.173,.396,.820),
            (-.339,.216,.374,.849),(-.231,.220,.367,.847),(-.072,.223,.341,.829),
            (.109,.216,.337,.841),(.242,.194,.356,.856),(.324,.195,.376,.826),
            (.407,.163,.429,.765),(.462,.093,.489,.708),(.484,.012,.572,.627)]
    for full in (False, True):
        batch = Batch()

        def back(a, along, width, low, high):
            x, z = cos(a), sin(a)
            top = (high-low)/2
            # The shoulder and haunch sit proud of the ribcage.
            haunch = exp(-((along+.323)/.107)**2)
            shoulder = exp(-((along-.319)/.088)**2)
            depth = (.018*haunch+.015*shoulder)*exp(-((z+.42)/.42)**2)
            p = Vector(((width+depth)*x, -along, (low+high)/2+top*z))
            if not full:
                return p
            p.x *= 1.229
            p.y *= 1.092
            p.z = .605+(p.z-.605)*1.204
            # Locks fall into small folds around the untrimmed lower flank.
            t = 104*along + 2.4*sin(8*z + 37*along)
            fringe = min(1, max(0, -z*2-.1))
            p.z -= .009*fringe*(.52+.48*sin(t))
            p.x += .008*fringe*x*sin(t)
            normal = Vector((x,-(along/.521)**3,z)).normalized()
            return nap(p, normal, .024)

        loft(batch, keys, 163 if full else 42, 13 if full else 3, back,
             wool if full else stubble)
        if not full:
            # Taper from the dock into the hanging tail.
            start = len(batch.verts)
            batch.sweep([(0,.442,.723),(0,.515,.698),(0,.566,.669),
                         (0,.596,.602),(0,.596,.561),(0,.577,.472),(0,.566,.466)],
                        [.039,.054,.061,.063,.056,.026,.012], tip, 22)
            batch.verts[start:] = [nap(p, (p-Vector((0,.506,.633))).normalized(), .007)
                                    for p in batch.verts[start:]]
        w.add('ewe-fleece' if full else 'ewe', batch)


def neck(w):
    b = Batch()
    # Shoulder socket to jaw hinge on the local forward axis.
    def ruff(a, along, width, low, high):
        x, z = cos(a), sin(a)
        p = Vector((width*x, -along, (low+high)/2 + (high-low)*.5*z))
        return nap(p, Vector((x,0,z)), .015*min(1, max(0.,abs(along-.265)-.022)*27))
    loft(b, [(-.074,.100,-.121,.130),(.012,.157,-.152,.170),
             (.090,.156,-.165,.159),(.17,.144,-.149,.146),(.23,.138,-.138,.138),
             (.265,.128,-.128,.128),(.31,.126,-.118,.121),(.381,.099,-.102,.096),(.435,.065,-.07,.06)],
         68, 6, ruff, wool)
    # Raised rolled edges on the narrow leather collar.
    collar = rot(pi/2, 'X')
    b.lathe((0,-.265,0), [(-.016,.116),(-.016,.136),(.016,.129),(.016,.11)], leather, 44, collar, True, False)
    for side in (-1, 1):
        b.hoop((0,-.265+side*.016,0), .1325+side*.0035, .003, leather, collar, 42, 6)
        for i in range(3):
            a = i*.342
            b.blob((side*.132*cos(a),-.265,-.132*sin(a)),(.004,.004,.004),brass,0,1,smooth=True)
    w.add('ewe-neck', b)

def pinna(b, side):
    # Broad folded leaf with a curled rim and a hollow inner concha.
    rows = [(.064,-.016,.041,.023,.026),(.105,-.007,.046,.032,.034),
            (.145,.001,.05,.035,.043),(.191,.013,.05,.032,.047),
            (.223,.027,.043,.026,.042),(.252,.036,.037,.018,.029),
            (.27,.042,.029,.01,.014),(.278,.045,.025,.003,.003)]
    def leaf(a, x, y, z, halfwidth, height):
        # Concentrate rings around the curved lining boundary so it has a
        # smooth edge with a single watertight shell and one set of normals.
        rim = .083 + 1.046*sqrt(max(0,1-((x-.1875)/.0825)**2))
        if a > pi:
            a -= 2*pi
        if abs(a) <= pi/3:
            a = a * rim/(pi/3)
        else:
            a = (1 if a>0 else -1) * (rim+(abs(a)-pi/3)*(pi-rim)/(2*pi/3))
        inward = max(0, cos(a))
        centre = exp(-((x-.196)/.074)**4)
        fold = .82*halfwidth*centre*inward**4 + .002*sin(139*x)*inward
        return Vector((x*side, y-cos(a)*halfwidth+fold+height*sin(a)*.27,
                       z-height*sin(a)+.009*centre*cos(a)))
    first = len(b.surface)
    loft(b, rows, 36, 4, leaf, hair, side < 0)
    # Assign lining directly to the inside of the folded pinna.
    if ear not in b.palette:
        b.palette.append(ear)
    for i in range(4, 24):
        for j in range(-6, 6):
            b.surface[first+i*36+j%36] = b.palette.index(ear)


def orbital(b, side):
    # Amber iris, horizontal pupil and sculpted upper and lower lids.
    def local(x, y, z):
        return Vector((side*(.088+x+.20*y), -.118+y-.20*x, .006+z+.154*y))
    b.blob(local(-.006,0,0),(.017,.025,.016),lid,0,3,rot(-side*.222),True)
    b.blob(local(.003,0,.001),(.009,.018,.011),iris,0,3,rot(-side*.222),True)
    b.blob(local(.009,0,.001),(.004,.013,.0036),pupil,0,3,rot(-side*.222),True)
    b.blob(local(.012,-.004,.005),(.001,.001,.001),glint,0,1,smooth=True)
    for up in (-1, 1):
        arc = [local(.004*sin(a)-.003,.023*cos(a),up*.012*sin(a)) for a in (pi*i/12 for i in range(13))]
        b.sweep(arc,.0034 if up>0 else .0027,lid,7)
    b.sweep([local(-.018,.041,.016),local(-.004,.014,.019),local(-.003,-.007,.019),
             local(-.005,-.023,.013),local(-.009,-.034,.0005)],
            [.002,.007,.006,.003,.0015],brow,11)
    b.sweep([local(-.012,.023,-.009),local(-.002,-.004,-.018),
             local(-.002,-.021,-.022),local(-.008,-.043,-.035)],
            [.003,.004,.003,.0006],brow,8)


def head(w):
    b = Batch()
    # Jaw curves into the neck. A convex nasal bridge tapers into a soft
    # divided upper lip. Eyes sit to either side rather than on the muzzle.
    def skull(a, along, width, low, high):
        z = sin(a)
        height = (low+high)/2 + (high-low)*.5*z
        socket = .015*exp(-((along-.118)/.025)**2-((height-.006)/.016)**2)
        orbit = .014*exp(-((along-.116)/.049)**2-((height-.022)/.029)**2)
        return ((width+orbit-socket)*cos(a), -along, height)
    loft(b, [(-.072,.023,-.039,.035),(-.038,.081,-.086,.088),(.014,.102,-.104,.109),
             (.071,.103,-.117,.095),(.122,.097,-.124,.069),(.159,.08,-.131,.038),
             (.199,.065,-.137,.003),(.237,.058,-.142,-.037),
             (.275,.05,-.144,-.084),(.297,.029,-.135,-.105)],64,6,skull,hair)
    loft(b, [(.047,.031,-.121,-.039),(.103,.078,-.135,-.044),(.17,.06,-.153,-.082),
             (.237,.047,-.173,-.12),(.257,.041,-.175,-.134),
             (.275,.016,-.162,-.149)],25,3,skull,hair)
    b.blob((0,-.274,-.123),(.053,.031,.029),muzzle,.012,3,rot(-.36,'X'),True)
    for side in (-1,1):
        pinna(b, side)
        orbital(b, side)
        # Nostrils and the crease of the upper lip.
        b.blob((side*.029,-.295,-.117),(.012,.0053,.007),nostril,.015,2,
               rot(side*.45)@rot(-.224*side,'Y'),True)
        b.sweep([(side*.015,-.299,-.12),(side*.024,-.299,-.111),(side*.035,-.29,-.11),
                 (side*.045,-.282,-.114)], [.001,.0024,.0029,.001],muzzle,7)
        b.blob((side*.023,-.263,-.139),(.033,.029,.019),brow,.014,3,rot(-.5,'X'),True)
        b.sweep([(side*.002,-.289,-.15),(side*.023,-.282,-.154),(side*.045,-.255,-.147),
                 (side*.053,-.23,-.140),(side*.057,-.211,-.135)],
                [.0024,.0027,.0023,.0019,.0008],shadow,7)
    b.sweep([(0,-.303,-.13),(0,-.293,-.144),(0,-.289,-.15)],.0017,nostril,7)

    def poll(a, along, width, low, high):
        p = Vector((width*cos(a),-along,(low+high)/2+(high-low)*.5*sin(a)))
        return nap(p*2.53, Vector((cos(a),0,sin(a))), .041)/2.53
    loft(b,[(-.088,.018,.008,.043),(-.052,.087,.015,.113),
            (.013,.104,.027,.126),(.066,.093,.049,.113),(.101,.052,.042,.09),
            (.126,.014,.049,.076)],62,7,poll,wool)
    w.add('ewe-head',b)

def legs(w):
    def section(a, down, width, low, high):
        return (cos(a)*width,-(low+high)/2 - sin(a)*(high-low)/2,-down)
    fore = [(-.103,.048,-.054,.065),(-.043,.076,-.061,.088),
            (.033,.068,-.058,.087),(.102,.056,-.041,.066),(.163,.037,-.031,.051),
            (.219,.03,-.026,.039),(.264,.035,-.03,.044),
            (.286,.036,-.03,.042),(.307,.024,-.017,.03),(.313,.01,-.01,.016)]
    hind = [(-.127,.068,-.082,.083),(-.051,.091,-.095,.132),
            (.026,.083,-.083,.141),(.092,.072,-.076,.112),(.134,.061,-.07,.088),
            (.186,.049,-.072,.037),(.215,.04,-.078,.004),(.241,.031,-.082,-.013),
            (.268,.033,-.094,-.015),(.285,.035,-.096,-.016),
            (.303,.025,-.077,-.024),(.314,.007,-.061,-.044)]
    for rear, rows in enumerate((fore, hind)):
        b = Batch()
        loft(b, rows, 25, 3, section, hair)
        # The trouser line on the haunch falls lower behind the leg.
        def skirt(a, *values):
            x,y,z = section(a,*values)
            p = Vector((x*1.09,y*1.08,z+.012*sin(a)))
            return nap(p, Vector((cos(a),-sin(a),0)),.006)
        loft(b, rows[:6 if rear else 5], 32, 3, skirt, stubble)
        w.add('ewe-hind' if rear else 'ewe-fore', b)

    b = Batch()
    loft(b, [(-.018,.013,-.013,.013),(.004,.03,-.033,.028),
             (.037,.026,-.026,.029),(.082,.021,-.024,.024),(.127,.021,-.025,.021),
             (.145,.026,-.035,.022),(.158,.028,-.036,.024),
             (.178,.023,-.022,.03),(.198,.026,-.023,.036),(.206,.016,-.014,.032)],
         24, 3, section, hair)
    for side in (-1,1):
        # Small dewclaws behind the fetlock and a split, splayed foot.
        b.blob((side*.017,.03,-.161),(.007,.012,.015),horn,.01,2,rot(.39,'X'),True)
        b.lathe((side*.017,-.011,-.233),
                [(0,.014,.044),(.006,.016,.047),(.023,.016,.039,.005),
                 (.041,.013,.029,.011),(.051,.009,.019,.014)],
                horn,19,rot(side*.065),True)
    w.add('ewe-pastern', b)


def make(w):
    w.section('Pasture flock')
    noise.seed_set(12819)
    torso(w)
    neck(w)
    head(w)
    legs(w)
