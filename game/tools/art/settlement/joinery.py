"""Timber joints, slate courses and masonry used by the settlement models.
All dimensions are metres. Facades are assembled locally with -Y outwards.
"""
from math import atan2, ceil, cos, hypot, pi, sin, sqrt
from random import choice, uniform

from forms import (Batch, Vector, rot, board, bronze, cream, dark, glass, iron, leather,
                   limestone, marble, material, oak, plaster, shadow, slate, stone, timber)

oiled = material("Oiled oak", "986339", 2)
walnut = material("Walnut", "513326", 2)
lead = material("Lead came", "675954", 1, .56, .51)
bottle = material("Bottle glass", "52716b", 0, .18, .27)
# ISO_LAMP_GLASS marks the actual luminous part of each fixture.
amber = material("Tallow light", "f7bb57", 11, .03, .35)
lime = material("Whitewash", "ebd6b6", 8)
mortar = material("Mortar", "726555", 7)
sandstone = material("Sandstone", "a18668", 7)
ashlar = [sandstone, stone, limestone, stone, material("Grey fieldstone", "91826c", 7)]
shale = [material("Roof slate "+str(i), v, 10) for i, v in enumerate(
    ("46525b","535f66","606d75","4d5f68","667175","455962","58676b"))]
# Roofing is fired clay, aged split wood or local brown stone. The finish
# affects relief only. Domestic glazing and tiles never use a team mask.
cedar = [material("Split chestnut "+str(i), v, 10) for i, v in enumerate(
    ("86593c","935e3b","785039","a17852","946343","714730","805538"))]
umber = [material("Ironstone slate "+str(i), v, 10) for i, v in enumerate(
    ("624635","724d3f","664a3d","805847","805545","553a2d","674338"))]
fired = [material("Fired clay "+str(i), v, 10) for i, v in enumerate(
    ("984a34","b75536","c16749","a44b31","ca7651","b26240"))]


def blocks(b, x, y, z, width, height, depth, courses, length=.42, palette=ashlar):
    """A staggered running bond, with individually battered stone arrises."""
    step = height/courses
    for row in range(courses):
        a = -width/2
        while a < width/2-.02:
            size = length*uniform(.79,1.24)*(.59 if row%2 and a == -width/2 else 1)
            if a+size > width/2-length*.46:
                size = width/2-a
            w = size/2-.006
            h = step/2-.006
            cut = min(uniform(.014,.033), h*.38, w*.31)
            X, Y, Z = x+a+size/2, y-depth/2+uniform(-.012,.012), z+(row+.5)*step
            outline = [(-w+cut,-h),(w-cut,-h),(w,-h+cut),(w,h-cut),
                       (w-cut,h),(-w+cut,h),(-w,h-cut),(-w,-h+cut)]
            # Counter-clockwise in XZ points out of the building.
            b.pierce([(X+i,Y,Z+j) for i,j in reversed(outline)],(0,depth,0),choice(palette))
            a += size


def plinth(b, w, d, h=.42, base=-.46):
    b.box((0,0,(base+h)/2),(w-.02,d-.02,h-base),mortar)
    for angle, span, run in [(0,w,d),(pi,w,d),(pi/2,d,w),(-pi/2,d,w)]:
        face = Batch()
        blocks(face,0,-run/2+.037,base,span+.058,h-base,.18,4)
        face.box((0,-run/2+.013,h),(span+.16,.174,.076),stone)
        face.into(b, angle=angle)


def arch(b,x,y,z,r,thick,m,depth=.11,n=13):
    for i in range(n):
        outer = r+thick+(.054 if i==n//2 else 0.)
        a, c = (i+.033)*pi/n, (i+.967)*pi/n
        pts = [(x+radius*cos(t),y,z+radius*sin(t))
               for radius,t in ((r,a),(r,c),(outer,c),(outer,a))]
        b.pierce(pts,(0,depth,0),m if i!=n//2 or m==timber else cream)


def entrance(b,x,y,z=.135,w=1.04,h=1.48,stonework=False):
    r = w/2
    b.box((x,y-.035,z+h/2),(w+.039,.081,h+.02),shadow)
    # Individually sized boards follow the semicircular head.
    for i in range(9):
        dx = r*((2*i+1)/9-1)
        dz = h+sqrt(r*r-dx*dx)
        b.box((x+dx,y-.085,z+dz/2),(w/9-.006,.052,dz),choice((timber,oiled,oak)))
    jamb = limestone if stonework else timber
    for s in (-1,1):
        b.box((x+s*(r+.066),y-.08,z+h/2),(.145,.226,h),jamb)
        b.box((x+s*(r+.066),y-.093,z+h),(.198,.248,.09),cream if stonework else walnut)
        b.box((x+s*(r+.066),y-.09,z+.1),(.185,.218,.24),stone)
    arch(b,x,y-.188,z+h,r-.01,.151,jamb,.205,13 if stonework else 9)
    for dz in (.24,h-.17):
        b.box((x-.07,y-.12,z+dz),(w-.11,.031,.067),iron)
        b.rod((x-r+.018,y-.116,z+dz-.083),(x-r+.018,y-.116,z+dz+.083),.027,iron)
        for dx in (-.41,-.19,.055,.24):
            b.blob((x+dx*w,y-.142,z+dz),(.018,.01,.018),bronze,smooth=True)
    b.box((x+.24*w,y-.13,z+.93),(.102,.028,.159),iron)
    b.hoop((x+.24*w,y-.172,z+.905),.058,.011,bronze,rot(pi/2,'X'),20,7)
    for j in range(2):
        b.box((x,y-.24-j*.112,z-.121-j*.097),(w+.39+j*.16,.52+j*.168,.221),choice(ashlar))


def window(b,x,y,z,w=.57,h=.79,shutters=True):
    b.box((x,y-.018,z),(w+.08,.058,h+.1),dark)
    b.box((x,y-.053,z),(w,.024,h),glass)
    for s in (-1,1):
        b.box((x+s*w/2,y-.072,z),(.065,.104,h+.061),timber)
        b.box((x,y-.088,z+s*h/2),(w+.165,.157,.075),oak)
        if shutters:
            cx = x+s*(w*.78+.086)
            for i in range(3):
                b.box((cx+w*.154*(i-1),y-.056,z),(w*.148,.06,h-.025),choice((board,oak,oiled)))
            for v in (-1,1):
                b.box((cx,y-.1,z+v*h*.284),(w*.48,.04,.064),timber)
                b.box((cx-s*w*.13,y-.124,z+v*h*.284),(.134,.014,.031),iron)
    b.box((x,y-.082,z),(.044,.059,h),oak)
    for sign in [-1,1]:
        for i in range(-4,5):
            offset = i*.179
            lo,hi = max(-w*.5,-h*.5-offset),min(w*.5,h*.5-offset)
            if lo < hi:
                b.rod((x+sign*lo,y-.076,z+lo+offset),(x+sign*hi,y-.076,z+hi+offset),.006,lead,6)


def lantern(b,x,y,z):
    b.box((x,y-.147,z+.245),(.037,.31,.045),iron)
    b.rod((x,y-.264,z+.255),(x,y-.264,z+.125),.015,iron)
    b.lathe((x,y-.264,z),[(-.12,.093),(.083,.093)],amber,n=6)
    b.lathe((x,y-.264,z),[(.076,.128),(.102,.12),(.164,.045)],iron,n=6)
    b.lathe((x,y-.264,z),[(-.156,.045),(-.113,.109),(-.088,.11)],iron,n=6)
    for n in range(6):
        dx,dy=.097*cos(n*pi/3),.097*sin(n*pi/3)
        b.rod((x+dx,y-.264+dy,z-.127),(x+dx,y-.264+dy,z+.098),.009,iron,5)


def pitched(b,w,d,eave,rise,palette=shale,over=.19,spacing=.224):
    """A real overlapping roof. Eaves run parallel to local X."""
    slope = rise/(d/2)
    angle = atan2(rise,d/2)
    span,run=w+over*2,(d/2+over)/cos(angle)
    for side in (-1,1):
        roof = Batch()
        roof.box((0,run/2,-.045),(span,run,.087),walnut)
        rows=max(2,ceil(run/spacing))
        step=run/rows
        n=ceil(span/(spacing*1.09))
        for row in range(rows):
            a = -span/2
            while a < span/2-.015:
                width=span/n*(.5 if row%2 and a==-span/2 else 1)
                width=min(width,span/2-a)
                start = row*step+uniform(-.012,.012)
                length = step*(1.19 if row<rows-1 else 1.015)
                half=width/2-.0025
                x=a+width/2
                z=uniform(.025,.038)
                # A small camber and chamfer at the exposed toe catch the skylight.
                outline=[(-half+.016,0),(half-.016,0),(half,.027),
                         (half,length),(-half,length),(-half,.027)]
                roof.pierce([(x+i,start+j,z-j*.089) for i,j in outline],(0,0,.024),choice(palette))
                a+=width
        for s in (-1,1):
            roof.box((s*(span/2+.018),run/2,-.016),(.084,run+.04,.163),oak)
        roof.box((0,.008,-.061),(span+.105,.095,.149),timber)
        for i in range(ceil(w/.475)+1):
            x=w*(i/ceil(w/.475)-.5)
            roof.box((x,.255,-.125),(.11,.49,.13),oak)
        # Pitch each local roof half, then turn it about the ridge.
        tilt=rot(angle,'X')
        roof.verts=[tilt@Vector(v) for v in roof.verts]
        roof.into(b,(0,side*(d/2+over),eave-over*slope),0 if side==-1 else pi)
    n=ceil(span/.317)
    for i in range(n):
        x=-span/2+i*span/n
        b.rod((x-.014,0,eave+rise+.026),(x+span/n,0,eave+rise+.026),.089,choice(palette),14,.103,True)


def pot(b,p,r,m):
    b.lathe(p,[(0,.61*r),(.13*r,.64*r),(.42*r,.94*r),(.82*r,r),
               (1.32*r,.65*r),(1.39*r,.83*r),(1.57*r,.85*r),(1.57*r,.69*r),
               (1.47*r,.62*r),(.77*r,.78*r)],m,n=20,smooth=True,caps=False)
    b.lathe(p,[(.85*r,.74*r),(.87*r,.74*r)],shadow,n=20)
