"""Timber assault carriage in metres. Blender -Y is the line of attack.

The beam, sling and wheel have working pivots. The axles sit 34 cm above
the road, the slings turn on the two cross-ties, and the beam passes
between the soldiers' handgrips. No crew or terrain is baked into the cart.
"""
from math import cos, pi, sin
from random import Random

from forms import (Batch, bronze, dark, iron, leather, material, oak, paint, rot,
                   steel, team, timber)
from .joinery import oiled, walnut


rawhide = material("Soaked oxhide", "724d34", 6, 0, .54)
worn = material("Smoke-stained hide", "553827", 6, 0, .63)
endgrain = material("Exposed heartwood", "ae8257", 2)
black = material("Hammer scale", "333434", 1, .77, .5)
strap = material("Planished iron", "73767a", 1, .86, .41)


def wheel():
    b = Batch()
    axis = rot(pi/2, "Y")
    # A pair of rolled bands covers the joins in the twelve elm felloes.
    for i in range(12):
        a = i*pi/6
        b.beam((0, .062*cos(a), .062*sin(a)), (0, .305*cos(a), .305*sin(a)), .039, oak, .052)
        rim = [(-.058, r*cos(a+t), r*sin(a+t)) for r, t in (
            (.271, -.256), (.322, -.256), (.326, 0), (.322, .256), (.271, .256))]
        b.pierce(rim, (.116, 0, 0), (oiled, oak, timber)[i%3])
        b.rod((-.066, .295*cos(a), .295*sin(a)), (.066, .295*cos(a), .295*sin(a)), .013, iron, 8)
    b.lathe((0, 0, 0), [(-.063,.319), (-.058,.34), (.058,.34), (.063,.319), (-.063,.319)],
            iron, 36, axis, caps=False)
    b.lathe((0, 0, 0), [(-.123,.057), (-.112,.079), (-.04,.098), (.04,.098),
            (.112,.079), (.123,.057)], oiled, 18, axis)
    for side in (-1, 1):
        b.rod((side*.077, 0, 0), (side*.113, 0, 0), .093, strap, 20, .088)
        b.rod((side*.111, 0, 0), (side*.136, 0, 0), .056, black, 12, .05)
        b.rod((side*.137, 0, -.055), (side*.137, 0, .052), .01, bronze, 8)
    return b


def beam():
    b = Batch()
    # One hewn trunk with fitted collars and a shouldered, forged beak.
    axis = rot(pi/2, "X")
    b.lathe((0,0,0), [(-.998,.11), (-.962,.137), (-.46,.145), (.83,.15),
            (1.42,.157), (1.59,.14)], oak, 16, axis)
    b.rod((0,.997,0), (0,1.002,0), .108, endgrain, 16)
    for z in (-.921, -.72, -.27, .72, 1.118, 1.338):
        radius = .157 if z<0 else .169
        b.rod((0,-z-.039,0), (0,-z+.039,0), radius, black, 16)
        for side in (-1, 1):
            b.rod((side*radius*.94,-z,0), (side*(radius+.014),-z,0), .018, strap, 8)
    b.lathe((0,0,0), [(1.393,.174), (1.433,.197), (1.49,.197), (1.5,.175),
            (1.659,.163), (1.726,.199), (1.797,.209)], iron, 16, axis)
    b.lathe((0,0,0), [(1.794,.21), (1.823,.217), (1.887,.217), (1.925,.185),
            (1.971,.123)], strap, 16, axis)
    b.rod((0,-1.969,0), (0,-1.987,0), .122, steel, 16, .097)
    for i in range(8):
        a = (i+.5)*pi/4
        b.beam((.138*cos(a),-1.097,.138*sin(a)), (.161*cos(a),-1.575,.161*sin(a)), .036, black)
        b.rod((.188*cos(a),-1.464,.188*sin(a)), (.212*cos(a),-1.464,.212*sin(a)), .02, bronze, 8)
    # A crossbar for the two men pulling the sling through the stroke.
    b.rod((-.699,-.40,.034), (.699,-.40,.034), .033, oiled, 14)
    for side in (-1, 1):
        b.rod((side*.21,-.4,.034), (side*.655,-.4,.034), .037, leather, 14)
        b.rod((side*.652,-.4,.034), (side*.688,-.4,.034), .043, iron, 14)
    return b


def sling():
    b = Batch()
    # Pivot at the tie, 84 cm above the moving beam centre.
    b.rod((-.197,0,0), (.197,0,0), .047, iron, 16)
    for side in (-1, 1):
        x = side*.135
        b.rod((x*.81,0,0), (x*1.22,0,0), .073, bronze, 18)
        # Alternating planes allow the individual links to articulate.
        for i in range(7):
            z = -.109 - i*.10
            def link(t):
                u = .031*cos(t)
                return (x+(0 if i%2 else u), u if i%2 else 0, z+.069*sin(t))
            b.sweep([link(t*pi/8) for t in range(16)], .011, strap if i%2 else black, 6, close=True)
        b.beam((x,0,-.735), (side*.163,0,-.852), .049, black, .072)
    return b


def carriage():
    b, rng = Batch(), Random(731)
    for y in (-1.1,1.1):
        b.rod((-.977,y,.34), (.977,y,.34), .083, walnut, 14)
        for x in (-.718,.718):
            b.box((x,y,.419), (.18,.25,.226), iron)
    b.rod((-.744,1.157,1.113), (.744,1.157,1.113), .044, oak, 16)
    for y in (-.72,.72):
        b.box((0,y,1.974), (1.556,.12,.108), oiled)
        for x in (-.145,.145):
            b.box((x,y,1.947), (.067,.132,.174), iron)
    for side in (-1,1):
        x = side*.708
        for z in (.553,1.727):
            b.box((x,0,z), (.111,3.17,.127), walnut)
        for y in (-1.49,-.72,.72,1.49):
            b.box((x,y,1.18), (.112,.116,1.409), oiled)
            b.beam((0,y,2.188), (side*.816,y,1.761), .102, timber)
            for z in (.593,1.68):
                b.box((side*.774,y,z), (.07,.13,.13), black)
                b.rod((side*.794,y,z), (side*.828,y,z), .027, strap, 9, .018)
        # Offset battens leave a continuous sight slit and clearance for
        # the axle pins. Small changes of tone separate adjacent boards.
        for j in range(5):
            z=.648+.136*j
            b.box((side*.755,0,z), (.062,3.143,.134), rng.choice((oak, oiled, timber, oiled)))
        b.box((side*.755,0,1.622), (.062,3.143,.136), walnut)
        for end in (-1,1):
            b.beam((side*.796,end*.71,1.651), (side*.796,end*1.516,.70), .058, iron, .041)
        # A narrow port at the front admits the iron head and its collar.
        for j in range(6):
            b.box((side*(.271+j*.086),-1.531,1.133), (.085,.096,1.045), oak if j%3 else oiled)
        for z in (.747,1.533):
            b.box((side*.495,-1.593,z), (.553,.042,.062), black)
            for off in (-.21,.21):
                b.rod((side*(.495+off),-1.602,z), (side*(.495+off),-1.632,z), .019, strap, 8)
        for y in (-1.49,-.72,0,.72,1.49):
            b.box((side*.792,y,.934), (.027,.076,.718), iron)
            for z in (.677,.914,1.184):
                b.rod((side*.8,y,z), (side*.822,y,z), .018, bronze, 8, .011)
        # Faction colour is restricted to a bordered buckler on each
        # flank and a narrow ridge cloth. Neither panel hides the grain.
        axis=rot(side*pi/2,"Y")
        b.lathe((side*.813,0,1.061), [(0,.311),(.031,.337),(.062,.287),(.087,.13)], paint, 32, axis)
        b.hoop((side*.849,0,1.061), .329, .016, bronze, axis, 32, 7)
        b.lathe((side*.892,0,1.061), [(0,.117),(.026,.133),(.04,.096),(.101,.045)], iron, 20, axis)
        # Layered hides on a pitched rafter frame. The outer edges and
        # lacing vary independently, leaving the iron bands straight.
        for j in range(8):
            y=-1.509+.431*j
            lip=rng.uniform(.865,.901)
            pts=[(side*.008,y-.224,2.294),(side*lip,y-.224,1.843),
                 (side*lip,y-.224,1.757),(side*.008,y-.224,2.23)]
            b.pierce(pts[::side],(0,.445,0),rng.choice((worn,rawhide,leather,rawhide)))
            b.rod((side*.073,y-.207,2.27),(side*.855,y-.207,1.857),.012,leather,8)
            for n in range(1,6):
                x=n*.14
                b.beam((side*x,y-.239,2.303-.511*x),(side*(x+.016),y-.169,2.29-.511*x),
                       .008,endgrain)
        for y in (-1.549,-.72,.72,1.549):
            b.beam((0,y,2.31), (side*.897,y,1.852), .069, black, .041)
            for x in (.105,.405,.811):
                z=2.333-.51*x
                b.rod((side*x,y,z-.023), (side*x,y,z+.017), .018, strap, 8)
        b.box((side*.878,0,1.798), (.041,3.464,.07), iron)
    b.box((0,0,2.286), (.145,3.494,.069), walnut)
    b.box((0,0,2.328), (.143,2.889,.018), team)
    for end in (-1,1):
        b.box((0,end*1.672,2.293), (.168,.165,.118), iron)
    return b


def make(w):
    w.section("Siege train")
    w.add("ram-frame",carriage())
    w.add("ram-wheel",wheel())
    w.add("ram-beam",beam())
    w.add("ram-sling",sling())
