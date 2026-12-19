"""Green oak stockade and paired gate leaves. The left pintle is the gate pivot."""
from math import cos, pi, sin
from random import Random

from forms import Batch, board, bronze, dark, iron, oak, rot, stone, team, timber
from .joinery import oiled, walnut
from .yard import hemp


def stake(b, rng, x, y, radius, tip):
    """Individual butt flare, bark edges, angled axe cuts and offset split point."""
    n = 18
    drift = rng.uniform(-.021, .021)
    edge = [rng.uniform(.923, 1.08) for _ in range(n)]
    bevel = [tip - rng.uniform(.19, .31) for _ in range(n)]
    cut = rng.uniform(-.031, .031)
    wood = rng.choice((oak, timber, timber, walnut, oiled))
    rings = []
    for ring in range(5):
        for i in range(n):
            a = 2 * pi * i / n
            z = (-.26, .19, 1.24, bevel[i], tip)[ring]
            r = radius * (1.13, 1.04, 1., .94, .061)[ring] * edge[i]
            rings.append((x + drift * z / tip + cos(a) * r,
                          y + sin(a) * r + (cut if ring == 4 else 0), z))
    for i in range(n):
        j = (i + 1) % n
        tone = rng.choice((wood, wood, wood, wood, timber))
        for k in range(4):
            first = n * k
            quad = [rings[first + q] for q in (i, j, j + n, i + n)]
            colour = walnut if not k else rng.choice((board, board, oiled)) if k == 3 else tone
            b.add(quad, [(0, 1, 2, 3)], colour)
    b.add(rings[-n:], [tuple(range(n))], board)
    b.add(rings[:n], [tuple(reversed(range(n)))], walnut)
    # Narrow, tapered strips of sapwood left by the bark spud.
    for i in (3, 5, 11, 13, 15):
        a, c = rings[i+n], rings[i+3*n]
        def sliver(t, side):
            return (a[0] + (c[0] - a[0]) * t + side,
                    a[1] + (c[1] - a[1]) * t + (.005 if i < 9 else -.005),
                    a[2] + (c[2] - a[2]) * t)
        t = rng.uniform(.05, .79)
        b.add([sliver(t-.042, 0), sliver(t, .007), sliver(t+.18, .003), sliver(t, -.005)],
              [(0, 1, 2, 3) if i >= 9 else (3, 2, 1, 0)], rng.choice((walnut, timber, oiled)))
    # Cut branch scars and short drying splits on the outward face.
    z = rng.uniform(.56, 1.53)
    b.rod((x, y - .069, z), (x + .014, y - radius - .018, z + .029), .031, walnut, 10, .021)
    b.rod((x + .014, y - radius - .018, z + .029),
          (x + .014, y - radius - .021, z + .031), .017, board, 9)
    if rng.random() < .6:
        b.sweep([(x, y - radius - .005, z), (x + .009, y - radius, z - .078),
                 (x - .006, y - radius, z - .195)], [.008, .004, .001], dark, 5)


def curtain():
    b = Batch()
    rng = Random(211094)
    for i in range(9):
        stake(b, rng, (i - 4) * 1.84 / 9, rng.uniform(-.013, .013),
              rng.uniform(.103, .116), rng.uniform(2.14, 2.39))
    # Rails are on the sheltered face, pegged through from the outside.
    for z in (.53, 1.61):
        b.box((0, .124, z), (1.844, .103, .144), oak)
        for i in (-4, -2, 0, 2, 4):
            x = i * 1.84 / 9
            b.rod((x, .19, z), (x, -.126, z), .017, dark, 8)
            b.rod((x, -.125, z), (x, -.14, z), .022, walnut, 8, .017)
        for x in (-.616, .616):
            for d in (-.023, 0, .023):
                b.sweep([(x - .104, .178, z - .061 + d), (x, .19, z - .069 + d),
                         (x + .104, .178, z - .061 + d), (x + .112, -.068, z - .029 + d),
                         (x + .08, -.119, z + .026 + d), (x, -.13, z + .063 + d),
                         (x - .08, -.119, z + .026 + d), (x - .112, -.068, z - .029 + d)],
                        .011, hemp, 7, close=True)
    b.beam((-.764, .197, .506), (.764, .197, 1.65), .103, timber, .073)
    return b


def leaf():
    b = Batch()
    # Round jamb and socket centred on the axis of rotation. The paired
    # leaf uses this same mesh turned through half a circle.
    b.lathe((0, 0, -.24), [(0, .211), (.43, .211), (.54, .166)], stone, 24)
    b.lathe((0, 0, .21), [(0, .161), (2.38, .149), (2.47, .138)], walnut, 30)
    b.lathe((0, 0, 2.64), [(0, .164), (.072, .164), (.264, .021)], oiled, 22)
    for z in (.342, .598, 1.873, 2.468, 2.578):
        b.lathe((0, 0, z), [(-.032, .164), (.032, .164)], iron, 20)
    # Mortised planks with a shallow crown. Split the corners to catch
    # highlights at the edge of each board, including at eye level.
    for i in range(10):
        x = .175 + i * .155
        h = 2.18 + .16 * sin((i + .5) * pi / 20)
        board_face = [(x, -.06, .067), (x + .152, -.06, .067),
                      (x + .152, -.06, h), (x + .146, -.06, h + .018),
                      (x + .007, -.06, h + .018), (x, -.06, h)]
        b.pierce(list(reversed(board_face)), (0, .12, 0), (oak, oiled, timber, oak)[i % 4])
    for side in (-1, 1):
        y = .1 * side
        b.beam((.25, y, .501), (1.59, y, 1.897), .105, walnut, .075)
        b.box((1.657, .073 * side, 1.187), (.119, .065, 2.269), timber)
        for z in (.54, 1.877):
            b.box((.887, y, z), (1.588, .104, .157), timber)
            b.box((.833, .155 * side, z), (1.47, .023, .068), iron)
            b.rod((.155, .15 * side, z - .115), (.155, .15 * side, z + .115), .043, iron, 12)
            for x in (.277, .568, .948, 1.272, 1.528):
                b.rod((x, .151 * side, z), (x, .185 * side, z), .023, bronze, 10, .017)
        b.box((1.49, .092 * side, 1.218), (.134, .074, .219), iron)
        b.rod((1.49, .1 * side, 1.253), (1.49, .17 * side, 1.253), .036, bronze)
        b.hoop((1.49, .17 * side, 1.187), .069, .012, iron, rot(pi / 2, 'X'), 18)
        # Narrow painted escutcheon with the town's colour.
        for size, face, material in ((1., .064, bronze), (.86, .072, team)):
            b.pierce([(.61 + x * size, (face - .004) * side, 1.31 + z * size)
                      for x, z in ((-.153, .175), (.153, .175), (.137, -.064),
                                   (0, -.247), (-.137, -.064))][::side],
                     (0, .008 * side, 0), material)
        for dx, z in ((-.106, 1.42), (.106, 1.42), (0, 1.154)):
            b.rod((.61 + dx, .071 * side, z), (.61 + dx, .085 * side, z), .014, bronze, 10, .009)
    return b


def make(w):
    w.section("Timber palisade")
    w.add("palisade", curtain())
    w.add("gate-leaf", leaf())
