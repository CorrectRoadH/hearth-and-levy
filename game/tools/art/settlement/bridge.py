"""Three-metre hardwood bridge bays, scarfed stringers and cutwater piers."""
from random import Random

from forms import Batch, bronze, dark, iron, oak, stone, timber
from .joinery import ashlar, limestone, mortar, oiled, walnut


def decking(seed):
    b, rng = Batch(), Random(seed)
    # The top face of every dressed plank lands on the walking surface.
    # Split arrises leave narrow highlights rather than visible open seams.
    for i in range(12):
        x = (i - 5.5) * .25
        y = rng.uniform(3.26, 3.33)
        top = rng.uniform(.005, .014)
        end = rng.uniform(.111, .118)
        section = [(-.124, -.125), (.124, -.125), (.124, top - .009),
                   (end, top), (-end, top), (-.124, top - .009)]
        b.pierce([(x + u, -y, h) for u, h in reversed(section)], (0, 2 * y, 0),
                 rng.choice((timber, oak, oiled, timber, oak)))
        for side in (-1, 1):
            for offset in (.97, 2.75):
                head = (x + rng.uniform(-.024, .024), side * offset)
                b.rod((*head, top - .001), (*head, top + .006), .017, dark, 8, .013)
            if rng.random() < .62:
                taper = rng.uniform(.06, .23)
                b.add([(x - .012, side * y, top + .001), (x, side * y, top + .001),
                       (x + .022, side * (y - taper), top + .001)], [(0, 1, 2)], walnut)
    for side in (-1, 1):
        for offset in (.97, 2.75):
            b.box((0, side * offset, -.272), (3.011, .24, .3), walnut)
        rail = 3.098 * side
        b.box((0, rail, .082), (3.005, .16, .16), walnut)
        b.box((0, rail, .998), (3.012, .125, .134), oak)
        b.box((0, rail, .37), (3.007, .106, .084), timber)
        for x in (-.75, .75):
            b.box((x, rail, .33), (.158, .181, 1.57), oiled)
            b.box((x, rail, 1.084), (.176, .196, .076), iron)
            b.box((x, rail, 1.131), (.154, .172, .033), bronze)
            b.box((x, rail, -.175), (.177, .2, .098), iron)
            b.box((x, rail, .201), (.166, .193, .065), iron)
            for h in (-.175, .201, .998):
                b.rod((x, rail - .112, h), (x, rail + .112, h), .025, dark, 10, .022)
            if side == 1:
                b.box((x, 0, -.192), (.185, 6.62, .157), timber)
            # Alternating knee braces carry the balustrade at each post.
            for sign in (-1, 1):
                b.beam((x, rail, .912), (x + sign * .668, rail, .401), .079, walnut)
    return b


def pier():
    b, rng = Batch(), Random(9305)
    # The pointed stone cutwaters extend beyond the railings. Above
    # water their battered courses narrow into a squared bearing.
    b.box((0, 0, -5.07), (1.36, 6.16, 9.35), mortar)
    for i in range(12):
        z = -.79 - .318 * i
        w = .723 + i * .009
        b.box((0, 0, z), (2 * w - .08, 6.21, .317), mortar)
        for side in (-1, 1):
            offset = 0 if i % 2 else .346
            for j in range(9):
                lo = max(-3.1, -3.1 + j * .78 - offset)
                hi = min(3.1, -3.1 + (j + 1) * .78 - offset)
                if hi - lo < .08:
                    continue
                b.box((side * (w - .057), (lo + hi) / 2, z),
                      (.136, hi - lo - .011, .306), rng.choice(ashlar))
            face = [(-w, side * 3.08), (w, side * 3.08),
                    (.2, side * 3.65), (-.2, side * 3.65)]
            b.pierce([(x, y, z - .152) for x, y in face[::side]], (0, 0, .304), rng.choice(ashlar))
    b.box((0, 0, -.552), (1.69, 6.97, .283), limestone)
    for side in (-1, 1):
        for y in (-2.75, 2.75):
            b.beam((.56 * side, y, -1.57), (2.42 * side, y, -.394), .17, timber, .186)
            b.box((.761 * side, y, -1.54), (.312, .338, .247), stone)
            b.box((1.2 * side, y, -.391), (2.49, .262, .138), walnut)
    return b


def make(w):
    w.section("Tidal crossings")
    w.add("bridge-oak", decking(741))
    w.add("bridge-elm", decking(1527))
    w.add("bridge-pier", pier())
