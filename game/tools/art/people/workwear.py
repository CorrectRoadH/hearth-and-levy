"""A gathered work apron, crossed braces and rolled smock for the women's fit."""
from .atelier import *

homespun=material('Flax work apron','c3b694',3,0,.85)
patching=material('Apron bindings','766244',3)
indigo=material('Woad ribbon','3b5362',3)
yarn=material('Stitched crossing','e1cd97',3)


def braces():
    b=Batch()
    def panel(u,t):
        s=2*u-1
        width=.133-.034*t+.012*sin(pi*t)
        p=Vector((s*width,-.18+.036*s*s-.017*sin(pi*t),.075+.318*t))
        p.y-=.005*sin(12*s+2.3*t)-.003*sin(9*t+6*s)
        p.z+=.029*s*s*t
        return p
    b.patch(36,32,panel,homespun,True)
    for u in (.012,.98):
        b.sweep([panel(u,j/26) for j in range(27)],.0053,patching,6)
    for t in (.109,.88,.94,.982):
        b.sweep([panel(j/39,t)-Y*.003 for j in range(40)],.004,indigo if t<.9 else yarn,6)
    for i in (-1,1):
        path=[(.099*i,-.163,.38),(.137*i,-.114,.463),(.143*i,-.06,.498),
              (.143*i,.03,.501),(.123*i,.122,.456),(-.033*i,.182,.308),(-.137*i,.106,.072)]
        def strap(u,t):return Vector(section(path,t))+X*((u-.5)*.036)
        b.patch(4,28,strap,patching,True)
        for u in (.03,.97):b.sweep([strap(u,j/28) for j in range(29)],.0027,hemp,6)
        button(b,panel(.5+.42*i,.915)-Y*.007,.0104,brass)
    return fit_body_layer(b,True,(0,0,.95))


def pinafore():
    b=Batch()
    def surface(u,t):
        a=(u-.5)*(3.55-.837*t)
        depth=.014*cos(16*a+2.1*t)*(.33+.67*t)+.005*sin(31*a+1.27*t)
        x=(.227+.194*t**.88+depth)*sin(a)
        y=-(.207+.178*t**.84+depth)*cos(a)-.017*sin(t*pi)
        z=.046-.548*t+.016*sin(a*7)*t**2+.095*t**3*abs(a)**3
        return Vector((x,y,z))
    b.patch(74,38,surface,homespun,True)
    for t in (.031,.875,.904,.981):
        b.sweep([surface(j/80,t)-Y*.003 for j in range(81)],.0064,indigo if t<.9 else patching,6)
    for i in (0,1):
        b.sweep([surface(i,j/32) for j in range(33)],.0048,patching,6)
    for i in range(31):
        b.sweep([surface((i+.105)/31,.931)-Y*.004,surface((i+.786)/31,.931)-Y*.004],.0027,yarn,5)
    # Front pocket drapes over the gathered linen.
    def pocket(u,t):
        return surface(.664+u*.18,.251+.224*t)+Vector((.016,-.018-.024*(1-t)*sin(pi*u),.013*cos(u*pi*2)))
    b.patch(16,16,pocket,patching,True)
    for t in (.006,.105,.97):
        b.sweep([pocket(j/21,t) for j in range(22)],.0043,indigo if t>.01 else hemp,6)
    b.rod(pocket(.31,.27),pocket(.25,0)+Z*.105,.0087,oak,10)
    b.rod(pocket(.25,0)+Z*.094,pocket(.24,0)+Z*.12,.0123,brass,10,.004)
    # Wide tied belt. Two loose ends hang behind the working knee.
    sash=shell(b,[(.003,.229,.206),(.022,.226,.202),(.043,.218,.196),
                   (.069,.206,.189),(.073,.196,.176)],indigo,66,13,cloth_fold)
    seam(b,sash,.134,.0044,cord)
    seam(b,sash,.889,.0032,cord)
    b.blob((.009,.211,.037),(.042,.027,.023),indigo,.043,3,smooth=True)
    for s in (-1,1):
        b.sweep([(.013*s,.222,.039),(.067*s,.232,.064),(.086*s,.222,.034),
                 (.063*s,.221,.014),(.011*s,.22,.042)],.0121,indigo,8)
        def tail(u,t):
            return Vector((s*(.023+.079*t)+.054*(u-.5),.206+.097*t+.019*sin(pi*t)+.005*sin(u*7),
                           .022-.289*t+.021*u))
        b.patch(9,24,tail,indigo,True)
    return b


def smock_arm():
    b=Batch()
    def fold(a,t,p):
        r=.0032*sin(18*a-1.75*t)+.0031*cos(9*a+t*1.66)
        return p+Vector((sin(a)*r,-cos(a)*r,.006*sin(5*a+t)))
    arm=shell(b,[(-.284,.056,.062),(-.239,.062,.065),(-.206,.066,.075),(-.143,.076,.079),
                 (-.068,.082,.09),(.009,.085,.088),(.047,.065,.073),
                 (.065,.021,.023)],warp,56,23,fold,True)
    linen=shell(b,[(-.289,.065,.069),(-.282,.074,.078),(-.252,.073,.078),
                   (-.246,.078,.08),(-.214,.076,.081),(-.196,.066,.067)],weft,52,16,fold)
    for t in (.031,.397,.684,.942):seam(b,linen,t,.0047,hemp)
    b.sweep([arm(-1.5,j/18) for j in range(19)],.0037,floss,6)
    return b


def make(w):
    w.section("Women's work clothes")
    w.add('f-work-braces',braces())
    w.add('f-work-apron',pinafore())
    w.add('f-work-arm',smock_arm())
