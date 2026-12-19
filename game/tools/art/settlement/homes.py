"""A timber-frame cottage in three actual construction stages."""
from math import cos, sin, pi
from random import choice, uniform

from forms import (Batch, oak, plaster, timber, slate, cream, iron, stone, dark, board, bark,
                   leather, rot, clay, tile, terracotta, copper)
from .joinery import (blocks, plinth, entrance, window, lantern, pitched, pot,
                      lime, walnut, mortar, ashlar, oiled, cedar)


def planter(b,x,y,z):
    b.box((x,y,z),(.72,.19,.15),oak)
    for dx in (-.275,.275):
        b.box((x+dx,y,z),(.027,.209,.176),iron)
    # The game attaches living TreeGen stems to the soil surface.
    b.box((x,y,z+.076),(.671,.154,.016),dark)


def cottage(w):
    w.section("Timber cottage")
    base,wall,top=Batch(),Batch(),Batch()
    width,depth,height=3.17,2.46,2.49
    plinth(base,width,depth)
    # The sill is common to all three layouts. The wall stage carries each threshold.
    wall.box((-.671,-1.42,.04),(1.31,.51,.26),stone)
    for s in (-1,1):
        for t in (-1,1):
            base.box((s*1.515,t*1.16,.55),(.189,.191,.8),walnut)
    for i in range(6):
        x = -1.33+i*.19
        z = .12+(i%2)*.023
        base.rod((x,1.34,z),(x,1.84,z),.109,bark,14,.101)
        base.rod((x,1.83,z),(x,1.854,z),.087,board,14)

    wall.box((0,0,1.412),(3.12,2.396,2.106),lime)
    for side in (-1,1):
        y=1.197*side
        for x in [-1.518,.119,1.527]:
            wall.box((x,y,1.402),(.152,.163,2.08),walnut)
        for x in (-1.49,1.49):
            wall.beam((x,y,1.852),(x*.684,y,2.398),.098,timber,.146)
        wall.box((0,y,2.351),(3.3,.169,.178),timber)
        wall.box((.817,y,.504),(1.518,.154,.135),timber)
        wall.box((.817,y,.962),(1.518,.137,.098),timber)
        for x in (-1.522,.119,1.526):
            for z in (.496,2.317,2.378):
                wall.rod((x,y,z),(x,y+.092*side,z),.018,iron,8)
        gable = Batch()
        gable.pierce([(-1.23,0,2.431),(0,0,3.854),(1.23,0,2.431)],(0,.147,0),plaster)
        for z in (.535,.921,2.373):
            gable.box((0,-.025,z),(2.483,.15,.147),timber)
        for dx in (-.456,.456):
            gable.box((dx,-.028,1.445),(.116,.154,2.095),walnut)
        for dx in (-1,1):
            gable.beam((dx*1.119,-.018,1.012),(dx*.468,-.018,2.304),.111,oak,.129)
            gable.beam((dx*.96,-.026,2.422),(0,-.026,3.54),.092,timber,.128)
        gable.box((0,-.05,3.11),(.126,.121,1.435),timber)
        for dz in (2.661,2.886,3.11):
            gable.box((0,-.066,dz),((3.73-dz)*1.43,.115,.061),oak)
        window(gable,0,-.027,1.58,.62,.92,False)
        gable.into(wall,(1.558*side,0,0),pi/2*side)
    entrance(wall,-.675,-1.218)
    lantern(wall,.12,-1.246,1.984)
    window(wall,.854,-1.215,1.56)
    planter(wall,.854,-1.374,1.062)
    rear=Batch()
    window(rear,.698,-1.21,1.56)
    window(rear,-.805,-1.21,1.56)
    rear.into(wall,angle=pi)
    pot(wall,(.285,-1.512,-.084),.25,terracotta)
    pot(wall,(.579,-1.679,-.089),.157,tile)
    pot(wall,(1.21,-1.5,-.069),.214,clay)
    pitched(top,width,depth,height,1.387,cedar,over=.202,spacing=.178)
    # The stack runs through the back pitch. Separate stone courses and
    # terracotta flues leave a dark opening under the cowl.
    top.box((.946,.463,3.73),(.477,.428,1.503),mortar)
    for side in (-1,1):
        for j in range(8):
            for dx in (-.124,.124):
                top.box((.946+dx,.463+side*.224,3.023+j*.181),(.243,.054,.172),choice(ashlar))
            top.box((.946+side*.252,.463,3.023+j*.181),(.066,.44,.168),choice(ashlar))
    for z,wid in [(4.349,.627),(4.47,.582),(4.537,.671)]:
        top.box((.946,.463,z),(wid,wid-.04,.087),stone)
    for s in (-1,1):
        top.lathe((.946+s*.143,.463,4.54),[(0,.126),(.264,.086),(.273,.112),(.324,.113),(.324,.074),(.211,.068)],tile,16)
    w.add("house-sill",base,.008)
    w.add("house-joinery",wall,.005)
    w.add("house-slate",top,.003)


def make(workshop):
    cottage(workshop)
