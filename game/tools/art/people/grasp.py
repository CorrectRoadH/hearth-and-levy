"""Contact hands for the close camera. The pivot is the centre of the handle.

The figure's field model is used in millimetres here. X faces the back of
the hand, Y points to the weapon head, Z runs from wrist to curled fingers.
The index rests against the guard, the little finger is nearest the pommel.
"""
from math import cos, sin, pi
from mathutils import Vector, Matrix
from forms import Batch, material, steel, brass
from .patterns import form, human, brown, apron_dark, cord

skin_tone = material("Sun and wind", "aa7358", 12, 0, .61)

nail = material("Nail", "bf8873", 0, 0, .431)
edge = material("Polished edge", "c2c6c6", 1, .92, .281)
blued = material("Tempered plate", "525c6b", 1, .88, .388)
lining = material("Gauntlet lining", "3e2b21", 6, 0, .75)


def xyz(p):
    x, y, z = p
    return Vector((x, -z, y)) * .001


def knuckles(i):
    y = (30.7, 9.9, -10.25, -28.8)[i]
    r = (11.1, 11.3, 10.65, 9.75)[i]
    advance = (0, 1.5, 0, -3.1)[i]
    return [
        (28, y, -14), (28.3, y, 3 + advance),
        (19.8, y - 1.2, 20 + advance), (4, y - 1, 27),
        (-13.4, y - 1.2, 23), (-23.7, y - 1.6, 9),
        (-24.3, y - 1, (-7.6, -11, -8.3, -4.4)[i])], r


def anatomy(covered=False):
    def tube(a, b, r, tip=None):
        # The body fitter bounds distances in metres.
        distance = form.sweep(Vector(a)*.001, Vector(b)*.001, r*.001,
                              None if tip is None else tip*.001)
        return lambda p: distance(p*.001)*1000
    ball, union = form.ball, form.union
    # The rounded wrist is centred on the solver's anatomical pivot.
    heel = [ball((4, -25, -74), (27.4, 29.8, 27.4)),
            ball((3, -11, -60), (28.1, 35.6, 27.8)),
            ball((5, 0, -43), (29.5, 40.2, 30.7)),
            ball((-8, 19, -36), (19, 20, 26)),
            ball((-10, 4, -45), (19.6, 24.5, 26))]
    digits = []
    for i in range(4):
        path, radius = knuckles(i)
        y = path[0][1]
        heel.append(tube((14, y * .66 - 9.4, -61), path[0], 13.6, radius * 1.25))
        # The glove bridges the webbing. Bare knuckles narrow between
        # joints and the softer fingertip flattens against the haft.
        factors = ((1.19, 1.06, .99, .984, .96, .932, .889) if covered else
                   (1.155, 1.031, .968, .924, .947, .895, .856))
        joints = [radius * s for s in factors]
        bones = [tube(a, b, ra, rb) for a, b, ra, rb in zip(path, path[1:], joints, joints[1:])]
        digits.append(union(*bones, smooth=2.32))
    palm = union(*heel, smooth=8 if covered else 5.7)
    thumb = union(tube((-13, 16, -46), (-25, 29, -29), 18, 15),
                  tube((-25, 29, -29), (-35, 30, -6), 14.4, 12.9),
                  tube((-35, 30, -6), (-37, 16, 12), 12.8, 11.8),
                  tube((-37, 16, 12), (-33, 4, 20), 11.6, 10.1), smooth=4.7)
    surface = union(palm, union(*digits, smooth=.94), smooth=5.3)
    surface = union(surface, thumb, smooth=3.6)
    # The actual ash haft passes through the palm. Keep a small tolerance
    # for the oval cross section of the sword grip and its leather binding.
    bore = tube((0, -64, 0), (0, 61, 0), 15.65)
    hand = form.carved(surface, bore, 1.8)
    if covered:
        return hand
    import numpy as np

    def relief(p):
        # Shallow extensor cords fan from the back of the wrist into
        # the four metacarpals. Keep the gripping surfaces unchanged.
        x, y, z = p.T
        weight = np.clip((x-13)/17, 0, 1)*np.exp(-((z+41)/25)**4)
        u = np.clip((z+74)/63, 0, 1)
        tendon = sum(np.exp(-((y-(a+(b-a)*u))/3.15)**2)
                     for a, b in ((2,31), (-10,10), (-22,-11), (-33,-29)))
        # Paired flexion lines below the thumb and on the second joints.
        crease = np.exp(-((z+75-.28*(y+25))/1.67)**2)
        crease += .47*np.exp(-((z+81-.23*(y+25))/1.5)**2)
        crease *= np.clip((-x-5)/13, 0, 1)*np.exp(-((y+25)/24)**4)
        fold = np.exp(-((z-11-.09*y)/1.45)**2)*np.clip((-x-25)/6, 0, 1)
        fold *= np.clip((0-y)/10, 0, 1)
        return hand(p) - .96*weight*tendon + .79*crease + .64*fold
    return relief


def full_arm(flesh):
    """A single surface through the first wrist crease, from nails through the elbow.

    The sampling lattice is aligned to the flexion axis. Keep its fine
    spacing through the fingers, then increase the axial step towards
    the upper forearm. The rest frame also defines the C++ skin weights.
    """
    import numpy as np
    c, s = cos(.325), sin(.325)
    rows = form.smooth_rows([
        (-24., 9., 11.), (-11., 24., 27.), (0., 26.7, 30.2), (12., 26.4, 30.4),
        (26., 25.9, 30.9), (44., 27.2, 32.4), (79., 30., 36.), (121., 35.6, 39.5),
        (170., 42., 45.8), (208., 46., 48.), (229., 44., 48.),
        (247., 42., 45.), (264., 43., 44.5), (288., 42., 43.),
        (324., 43., 45.), (384., 47., 51.), (436., 50., 54.),
        (477., 51., 52.), (512., 48., 49.), (546., 39., 39.),
        (563., 25., 26.), (578., 4., 5.)], 224)

    def unpack(p):
        x, y, z = p.T
        z = z-.023*np.minimum(z+23, 0)**2
        return np.column_stack((x+4, y*c+z*s-25, z*c-y*s-74)), -z

    def field(p):
        local, h = unpack(p)
        x, y = p[:, 0], p[:, 1]
        rx, ry = form.look_up(rows, h)
        t = y/ry
        # Tensor ridges and the styloid on the side of the wrist.
        bands = np.exp(-((t-.156-h*.0019)/.106)**2)+.56*np.exp(-((t+.266)/.09)**2)
        rx += 1.29*bands*np.exp(-((h-46)/48)**2)*np.where(x<0, 1, .54)
        ry += 1.84*np.exp(-((h-16)/13)**2)*np.minimum(1., t*t)
        bulge = np.exp(-((h-186)/71)**2)
        arm = (np.hypot((x+3*bulge)/rx, (y+3.6*bulge)/ry)-1)*rx
        arm = np.maximum(arm, np.maximum(-h-24, h-578))
        keep = h < 48
        hand = flesh(local[keep])
        a = arm[keep]
        blend = np.clip(.5+.5*(a-hand)/8, 0, 1)
        arm[keep] = a+(hand-a)*blend-8*blend*(1-blend)
        return arm
    vertices, faces = form.sampled(field, (-65, -68, -164), (62, 74, 149), 1.29, False)
    return unpack(vertices)[0], faces


def skin(covered=False, tab=False):
    mesh = Batch()
    flesh = form.grown(anatomy(covered=True), 1.18) if covered else anatomy()
    if covered:
        vertices, faces = form.sampled(flesh, (-57, -61, -109), (54, 56, 46), 1.27, False)
    else:
        vertices, faces = full_arm(flesh)
    if tab:
        # Gloved archer. Fold the fingers over the string instead of
        # leaving a full-diameter handgrip opening around the serving.
        z = vertices[:, 2]
        reach = ((z + 43) / 48).clip(0, 1)
        vertices[:, 0] *= 1 - .38 * reach
        vertices[:, 1] -= 18 * reach
        vertices[:, 2] -= 15 * reach
    mesh.add([xyz(p) for p in vertices], faces, brown if covered else skin_tone, True)
    if covered:
        return mesh
    # Fit each nail to the surface of its own fingertip. Sink the edges
    # into the surrounding skin along the first and last quarter.
    import numpy as np
    def nail_bed(start, end, width, length):
        direction = (Vector(end)-Vector(start)).normalized()
        across = direction.cross(Vector((-1, 0, 0))).normalized()
        centre = Vector(end)-direction*(length*.31)
        def bed(u, v):
            x, y = u*2-1, v*2-1
            p = centre+across*(width*x*(1-.14*y*y))+direction*(length*(y-.109*x*x))
            return x, y, p
        points = [bed(i/10, j/12) for j in range(13) for i in range(11)]
        samples = np.array([p for _, _, p in points])
        lo, hi = np.full(len(samples), -56.), samples[:, 0].copy()
        for _ in range(12):
            samples[:, 0] = (lo+hi)*.5
            inside = flesh(samples) < 0
            hi[inside] = samples[inside, 0]
            lo[~inside] = samples[~inside, 0]
        for row, (x, y, _) in enumerate(points):
            samples[row, 0] += .67*(x**4+y**6)-.52
        mesh.patch(10, 12, lambda u,v: xyz(samples[round(v*12)*11+round(u*10)]), nail, True)
    # The index nail sits entirely beneath the thumb. Casting a ray
    # through that finger would incorrectly stamp a nail on the thumb.
    for i in range(1, 4):
        path, r = knuckles(i)
        nail_bed(path[-2], path[-1], r*.528, r*.644)
    nail_bed((-37, 16, 12), (-33, 4, 20), 6.24, 7.28)
    return mesh


def mirrored(shape):
    copy = Batch()
    copy.verts = [(-x, y, z) for x, y, z in shape.verts]
    copy.faces = [tuple(reversed(f)) for f in shape.faces]
    copy.palette = shape.palette[:]
    copy.surface = shape.surface[:]
    copy.smooth = shape.smooth[:]
    return copy


def band(b, z, rx, ry, thickness, mat):
    b.lathe((0, 0, 0), [(z, rx - .0015, ry - .0015),
                          (z + .001, rx, ry),
                          (z + thickness - .001, rx, ry),
                          (z + thickness, rx - .0015, ry - .0015)],
            mat, 48, smooth=True)


def cuff(b, iron):
    # Rolled opening pitched with the palm. The lining runs under the
    # sleeve throughout flexion.
    frame = Matrix.Rotation(pi/2 - .325, 3, 'X')
    origin = xyz((4, -25, -74))
    def at(x, y, z):
        return origin + frame @ Vector((x, y, z))
    b.lathe(origin, [(-.043, .027, .029), (-.036, .033, .036),
                     (-.016, .035, .036), (.005, .0355, .037), (.019, .034, .035)],
            brown, 40, frame, smooth=True)
    for z, radius, metal in [(-.021, .035, False), (-.001, .036, iron)]:
        b.lathe(origin, [(z-.008, radius-.004, radius-.002),
                         (z-.008, radius-.001, radius+.001),
                         (z-.006, radius+.001, radius+.003),
                         (z+.006, radius+.001, radius+.0035),
                         (z+.008, radius-.002, radius+.002),
                         (z+.008, radius-.005, radius-.001)],
                blued if metal else apron_dark, 40, frame, smooth=True, caps=False)
    for h in (-.027, -.014):
        b.hoop(at(0, 0, h), .0365, .0014, brown, frame)
    for i in range(20):
        a = i*2*pi/20
        b.blob(at(.037*cos(a), .0394*sin(a), -.001),
               (.0015, .0015, .0016), brass if iron else cord, 0, 2, frame, True)


def leather():
    b = skin(covered=True)
    cuff(b, False)
    # Trace the actual back of the glove. The stitch ends dive beneath
    # the leather and stay attached to the undulations of each knuckle.
    import numpy as np
    surface = form.grown(anatomy(covered=True), 1.18)
    samples = np.array([(0., y*(.82+.18*t), -52 + 44*t)
                        for y in (20, 0, -21) for j in range(8)
                        for t in (j/8, j/8+.036, j/8+.071)])
    low, high = np.full(len(samples), 18.), np.full(len(samples), 54.)
    for step in range(12):
        samples[:, 0] = (low + high) * .5
        inside = surface(samples) < 0
        low[inside] = samples[inside, 0]
        high[~inside] = samples[~inside, 0]
    for group in samples.reshape(-1, 3, 3):
        group[:, 0] += [-.42, .38, -.42]
        b.sweep([xyz(p) for p in group], .00062, cord, 6)
    return b


def gauntlet():
    b = skin(covered=True)
    cuff(b, True)
    # Four overlapping, crowned metacarpal plates. Fold the borders
    # inward at both sides of the glove, then roll a raised outer lip.
    import numpy as np
    outer = form.grown(anatomy(covered=True), 1.18)
    for j in range(4):
        # Measure the leather along radial lines. Each lame clears the
        # widest section of the knuckle beneath it, including at the roll.
        def ray(u, v):
            a = (u-.5)*2.46
            z = -74 + j*17 + v*23 + 2.7*cos(a*2)
            centre = (5+j*1.74, -2-16*max(0., (-z-19)/55)**1.4, z)
            return centre, (cos(a), 1.14*sin(a), 0)
        rays = [ray(i/36, row/9) for row in range(10) for i in range(37)]
        origin = np.array([p for p,d in rays])
        direction = np.array([d for p,d in rays])
        lo, hi = np.full(len(rays), 19.), np.full(len(rays), 64.)
        for step in range(12):
            mid = (hi+lo)*.5
            interior = outer(origin+direction*mid[:,None]) < 0
            lo[interior] = mid[interior]
            hi[~interior] = mid[~interior]
        heights = np.maximum(hi.reshape(10,37), 30.8-.28*j)
        # Smooth the shell while keeping it outside the glove.
        shape = heights.copy()
        for step in range(6):
            wide = np.pad(shape, 1, mode='edge')
            shape = .25*(wide[1:-1,2:]+wide[1:-1,:-2]+wide[2:,1:-1]+wide[:-2,1:-1])
        shape = np.maximum(heights+.94, shape+1.9)
        def surface(u, v):
            i = round(u*36)
            h = min(8,int(v*9))
            t = v*9-h
            r = shape[h,i]*(1-t)+shape[h+1,i]*t
            p,d = ray(u,v)
            return xyz(Vector(p)+Vector(d)*(r+1.59*(1-v)+1.37*j))
        b.patch(36, 9, surface, steel if j%2 else blued, True)
        b.sweep([surface(i/36, 1) for i in range(37)], .00142, edge, 9)
        for u in (.11, .89):
            b.blob(surface(u, .715), (.0032, .0034, .0032), brass, 0, 2, smooth=True)
    for i in range(4):
        path, r = knuckles(i)
        for k in (0, 1, 2):
            a, c = Vector(path[k]), Vector(path[k+1])
            side = (c-a).normalized().cross(Vector((0, 1, 0))) * -1
            def joint(u, v):
                phi = (u-.5)*2.22
                p = a.lerp(c, 1.07*v-.113)
                q = (side*cos(phi) + Vector((0, sin(phi), 0)))
                return xyz(p+q*(r+4.4-1.45*k+sin(v*pi)*1.6))
            b.patch(17, 7, joint, steel if k != 1 else blued, True)
            b.sweep([joint(n/18, .96) for n in range(19)], .0013, edge, 7)
            if k == 0:
                b.blob(joint(.5, .68), (.0027, .0029, .0029), brass, 0, 2, smooth=True)
    # The thumb retains a leather pad on the inside for traction.
    centreline = [(-21, 25, -36), (-32, 31, -19), (-37, 29, -4),
                  (-39, 18, 10), (-35, 5, 20)]
    for i, (a, c) in enumerate(zip(centreline, centreline[1:])):
        d = (Vector(c)-Vector(a)).normalized()
        across = d.cross(Vector((-1, 0, 0))).normalized()
        normal = across.cross(d)
        def thumb(u, v):
            phi = (u-.5)*2.25
            centre = Vector(a).lerp(Vector(c), v*1.2-.12)
            radius = 15.4-i*.86+sin(v*pi)*1.06
            return xyz(centre+(normal*cos(phi)+across*sin(phi))*radius)
        b.patch(17, 7, thumb, blued if i%2 else steel, True)
        b.sweep([thumb(j/18, .97) for j in range(19)], .00115, edge, 7)
        for u in (.147, .853):
            b.blob(thumb(u,.54),(.00178,)*3,brass,0,2,smooth=True)
    return b


def vambrace():
    # The original armoured forearm and fist are a single mesh. Keep the
    # closed lining under this shorter articulated cuff all the way to the elbow.
    b = Batch()
    b.lathe((0, 0, 0), [(-.267, .017, .018), (-.252, .026, .027), (-.242, .031, .033),
                        (-.224, .036, .039), (-.182, .047, .048),
                        (-.111, .056, .055), (-.05, .059, .055), (.023, .055, .057)],
            lining, 48, smooth=True)
    b.lathe((0, 0, 0), [(-.237, .039, .041), (-.234, .0415, .0435), (-.229, .0417, .0437),
                        (-.223, .042, .043), (-.125, .056, .057), (-.078, .062, .065),
                        (-.065, .063, .067), (-.063, .06, .063)],
            steel, 56, smooth=True)
    b.lathe((0, 0, 0), [(-.088, .063, .066), (-.052, .073, .074),
                        (-.006, .08, .084), (.034, .061, .064)], blued, 48, smooth=True)
    band(b, -.236, .042, .044, .0048, edge)
    band(b, -.223, .0435, .045, .008, blued)
    band(b, -.124, .06, .061, .018, apron_dark)
    band(b, -.085, .065, .069, .008, edge)
    for i in range(10):
        a = 2*pi*i/10
        b.blob((.06*cos(a), .061*sin(a), -.115), (.0038, .0038, .004), brass, 0, 2, smooth=True)
    return b


def arm():
    # Section measurements are distances from the wrist towards the elbow.
    # Seat a rounded end in the palm. Two shallow tendons cross the narrower
    # neck between the wrist bones and the muscle of the forearm.
    b = Batch()
    rows = form.smooth_rows([
        (-26., 3., 4.), (-21., 15., 17.), (-13., 22., 24.), (-5., 25.6, 28.8),
        (3., 26.8, 30.9), (12., 26.5, 31.1), (24., 25.9, 31.3),
        (44., 27.2, 32.4), (79., 30., 36.), (121., 35.6, 39.5),
        (170., 42., 45.8), (208., 46., 48.), (229., 44., 48.),
        (260., 40.6, 47.), (278., 37., 40.), (299., 25., 30.),
        (310., 4., 5.)], 64)
    from math import exp
    def section(u,v):
        angle = 2*pi*u
        h, rx, ry = rows[round(v*(len(rows)-1))]
        a, t = cos(angle), sin(angle)
        tendons = exp(-((t-.156-h*.0019)/.106)**2)+.56*exp(-((t+.266)/.09)**2)
        rx += 1.29*tendons*exp(-((h-46)/48)**2) * (1 if a<0 else .54)
        ry += 1.84*exp(-((h-16)/13)**2)*t*t
        bulge = exp(-((h-186)/71)**2)
        return Vector((a*rx - bulge*3, t*ry - 3.6*bulge, h-264))*.001
    b.patch(32, 63, section, skin_tone, True)
    return b


def make(workshop):
    workshop.section('Weapon grips')
    for key, pattern in [('grasp', skin), ('gloved', leather), ('plated', gauntlet)]:
        shape = pattern()
        # One mesh and one acceleration structure for both hands. The
        # right hand is instanced in a reflected grip frame by Characters.
        human.simplify(workshop.add(key, shape), 36100 if key == 'grasp' else 38000)
    tab = skin(covered=True, tab=True)
    cuff(tab, False)
    human.simplify(workshop.add('draw-fingers', mirrored(tab)), 32000)
    workshop.add('vambrace', vambrace())
    workshop.add('grip-forearm', arm())
