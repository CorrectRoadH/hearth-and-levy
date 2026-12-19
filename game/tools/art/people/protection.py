"""Men's issued body armour. The cut replaces a civilian coat.

Torso, upper arm and forearm live on the same pivots as menswear.py.
Only bindings and insignia accept the issuing town's dye. The rings use
ISO_LINKS for the body and a sewn row of real links at the open hems.
"""
from math import cos, pi, sin

from forms import Batch, Vector, X, Y, Z, material, brass, bronze, team
from .patterns import shell, seam, button, brown, dull_brass

hide = material("Waxed oxhide", "71452b", 6, 0, .618)
skive = material("Pared hide", "a46639", 6, 0, .622)
welt = material("Dark shoulder leather", "3d281e", 6, 0, .619)
cord = material("Rawhide thong", "d1a46f", 6)
wool = material("Madder undercoat", "804735", 3)
flax = material("Quilted flax", "c0a379", 3)
sewing = material("Backstitch", "79573a", 3)
binding = material("Unbleached binding", "e0c697", 3)


def _weave(name,links):
    """Preview the alternating links in Blender as well as in-game.

    The pack stores the stock ISO_LINKS finish. Keeping a procedural preview
    on the same material lets the inventory render resolve the pattern without
    including tens of thousands of rings in every moving coat.
    """
    m = material(name,"737975",4,.83,.399)
    m.use_nodes = True
    nodes = m.node_tree.nodes
    connect = m.node_tree.links.new

    depth = {}
    free = {}

    def math(op,a,c=0):
        n = nodes.new("ShaderNodeMath")
        n.operation = op
        for index,v in enumerate((a,c)):
            if isinstance(v,(float,int)):
                n.inputs[index].default_value = v
            else:
                connect(v,n.inputs[index])
        rank = 1+max(depth.get(a,0),depth.get(c,0))
        depth[n.outputs[0]] = rank
        n.location = ((rank-17)*194,free.get(rank,0))
        free[rank] = n.location.y-229
        return n.outputs[0]

    pos = nodes.new("ShaderNodeTexCoord")
    pos.location = (-3610,0)
    xyz = nodes.new("ShaderNodeSeparateXYZ")
    xyz.location = (-3390,0)
    connect(pos.outputs["Object"],xyz.inputs[0])
    x,y,z = xyz.outputs
    a = math("ARCTAN2",x,math("MULTIPLY",y,-1))
    courses = math("MULTIPLY",z,155)
    stagger = math("MULTIPLY",math("FLOOR",courses),.5)
    around = math("ADD",math("MULTIPLY",a,links/(2*pi)),stagger)
    u = math("SUBTRACT",math("FRACT",around),.5)
    v = math("SUBTRACT",math("FRACT",courses),.5)
    radius = math("SQRT",math("ADD",math("MULTIPLY",u,u),math("MULTIPLY",v,v)))
    distance = math("ABSOLUTE",math("SUBTRACT",radius,.349))
    relief = math("MAXIMUM",0,math("SUBTRACT",1,math("MULTIPLY",distance,7.6)))
    bump = nodes.new("ShaderNodeBump")
    bump.location = (-364,-249)
    bump.inputs["Distance"].default_value = .002
    bump.inputs["Strength"].default_value = .68
    connect(relief,bump.inputs["Height"])
    dye = nodes.new("ShaderNodeMixRGB")
    dye.location = (-364,99)
    dye.inputs[1].default_value = (.022,.023,.025,1)
    dye.inputs[2].default_value = (.268,.274,.272,1)
    connect(relief,dye.inputs[0])
    surface = nodes.get("Principled BSDF")
    surface.location = (-88,98)
    nodes.get("Material Output").location = (276,98)
    connect(dye.outputs[0],surface.inputs["Base Color"])
    connect(bump.outputs[0],surface.inputs["Normal"])
    return m


mail = _weave("Dark riveted mail",106)
sleeve_mail = _weave("Sleeve rings",44)
rings = material("Bright edge rings", "898d85", 1, .847, .395)
strap = material("Bridle leather", "563222", 6, 0, .611)

# Both sleeves project above the socket into the shoulder and below the
# elbow so neither layer detaches as an archer raises or draws the bow.
CHEST = ((-.065,.202,.177),(-.028,.209,.17),(.034,.201,.158),(.079,.193,.146),
         (.163,.196,.154),(.237,.207,.161),(.322,.234,.17),(.397,.246,.162),
         (.436,.237,.145),(.478,.192,.118),(.499,.117,.109))
ARM = ((-.379,.037,.047),(-.348,.063,.067),(-.314,.068,.071),(-.256,.077,.079),
       (-.171,.083,.086),(-.096,.09,.096),(-.021,.098,.102),(.027,.088,.093),
       (.052,.064,.075),(.069,.024,.029))
FORE = ((-.263,.047,.049),(-.237,.054,.057),(-.181,.063,.066),(-.106,.073,.078),
        (-.051,.078,.08),(-.003,.069,.074),(.048,.057,.058))


def _normal(a):
    return Vector((sin(a),-cos(a),0))


def _chest(a,t,p):
    z = p.z
    p.y -= .018*max(0,cos(a))**3*sin(pi*t)**1.6
    p.y += .014*max(0,-cos(a))**2*(1-t)**5
    p.y += .008*max(0,cos(a))**3*max(0,1-abs(t-.292)*7)
    p.y += .009*max(0,-cos(a))**3*t
    p.z -= .056*t**7*max(0,cos(a))**6
    p.z += .043*(1-t)**3*abs(sin(a))**2
    p.z += .019*(1-t)**5*abs(cos(a))**13
    f = .004*sin(8*a+4*t)+.003*cos(13*a-2*t)+.002*sin(24*a+4*t)
    f += .006*sin(61*z+3*cos(4*a))*(1-t)**2
    return p+_normal(a)*f


def _arm(a,t,p):
    f = .0027*sin(13*a+2*t)+.0019*cos(8*a+5*t)
    f += .0031*sin(11*pi*t+1.622*cos(4*a))*(1-t)
    return p+_normal(a)*f


def _border(b,base,lo,hi,m=team,thick=.004,n=64):
    def band(u,v):
        a = u*pi*2
        return base(a,lo+(hi-lo)*v)+_normal(a)*thick
    b.patch(n,4,band,m,True)
    for v in (0,1):
        b.sweep([band(j/n,v) for j in range(n)],.0025,cord,5,close=True)


def _link_edge(b,base,t,n):
    # The central fabric is shaded with the engine's filtered link finish.
    # Only the silhouette needs distinct links catching light at oblique angles.
    for i in range(n):
        a = 2*pi*i/n
        p = base(a,t)+_normal(a)*.002
        tangent = (base(a+.013,t)-base(a-.013,t)).normalized()
        normal = _normal(a)
        axis = (Z+normal*(.429 if i%2 else -.429)).normalized()
        loop = [p+.0078*(tangent*cos(j*pi/4)+axis*sin(j*pi/4)) for j in range(8)]
        b.sweep(loop,.0018,rings,4,close=True)


def _buckle(b,p):
    for s in (-1,1):
        b.rod(p+s*X*.017-Z*.014,p+s*X*.017+Z*.014,.0031,brass,7)
        b.rod(p+s*Z*.014-X*.018,p+s*Z*.014+X*.018,.0031,bronze,7)
    b.rod(p-X*.017-Y*.004,p+X*.02-Y*.004,.0024,brass,7)


def _cuff(kind):
    b = Batch()
    def shape(a,t,p):
        p += (_arm(a,t,p)-p)*min(1,t*4+.08)
        p.z += .002*sin(6*a+8*t)
        if kind=="gambeson":
            p += _normal(a)*(.0032*(1-cos(10*a)))
        p.x *= 1-.108*max(0,t-.619)/.381
        p.y *= 1-.108*max(0,t-.619)/.381
        return p
    fore = shell(b,FORE,{"hide":wool,"gambeson":flax,"mail":sleeve_mail}[kind],50,24,shape,True)
    if kind=="hide":
        # A cut vambrace, narrower at the wrist, fastened over a rolled sleeve.
        def cover(u,v):
            a = .29+u*(2*pi-.58)
            return fore(a,.069+(.53+.087*sin(pi*u))*v)+_normal(a)*.008
        b.patch(44,17,cover,hide,True)
        for u in (0,1):
            b.sweep([cover(u,j/14) for j in range(15)],.0032,skive,5)
        for t in (.162,.479):
            _border(b,fore,t,t+.059,welt,.012,44)
            _buckle(b,fore(0,t+.03)-Y*.017)
    elif kind=="gambeson":
        for i in range(10):
            b.sweep([fore(pi*i/5,.084+.776*j/17) for j in range(18)],.00153,sewing,4)
        _border(b,fore,.041,.167,team,.005,50)
        for a in (-.142,.142):
            button(b,fore(a,.093)-Y*.008,.0056,dull_brass)
    else:
        _link_edge(b,fore,.059,27)
        _border(b,fore,.111,.176,strap,.006,50)
        _border(b,fore,.592,.642,strap,.006,50)
        for t in (.151,.611):
            button(b,fore(.33,t)+_normal(.33)*.009,.0062,brass)
    seam(b,fore,.024,.0032,brown if kind!="gambeson" else binding,44)
    return b


def _hide():
    torso,arm = Batch(),Batch()
    chest = shell(torso,CHEST,hide,76,37,_chest,True)
    _border(torso,chest,.026,.078,welt)
    # Grain faces outward on a double thickness yoke.
    def shoulder(u,v):
        a = u*pi*2
        low = .553+.152*sin(a)**2
        return chest(a,low+(.965-low)*v)+_normal(a)*.008+Z*.002
    torso.patch(76,11,shoulder,skive,True)
    for h in (.022,.107):
        torso.sweep([shoulder(i/76,h) for i in range(76)],.0032,welt,5,close=True)
    for i in range(21):
        button(torso,shoulder((i+.5)/21,.055),.0048,dull_brass)
    # Stitched opening with four pairs of working eyelets.
    for s in (-1,1):
        for a in (.119,1.624,2.729):
            torso.sweep([chest(s*a,j/31)+_normal(s*a)*(.003 if j<17 else .009)
                         for j in range(32)],
                        .005 if a<1 else .0038,welt,6)
    for i in range(5):
        t = .493+.085*i
        for s in (-1,1):
            a = .145*s
            p = chest(a,t)-Y*.014
            button(torso,p,.0063,dull_brass)
            if i<4:
                q = chest(-a,t+.085)-Y*.015
                torso.sweep([p,(p+q)*.5-Y*.004,q],.0034,cord,5)
    def neckline(a,t,p):
        p.z -= .083*(1-t*.51)*max(0,cos(a))**7
        p.z += .061*t*t*max(0,-cos(a))**3
        p.y -= .027*max(0,-cos(a))**4*(1-t)**2
        return p
    collar = shell(torso,[(.434,.156,.155),(.482,.136,.123),(.512,.117,.111),
                          (.543,.089,.091)],welt,62,12,neckline)
    _border(torso,collar,.478,.851,team,.006,62)
    seam(torso,collar,.98,.005,cord,58)
    # Separate scales on a flexible shoulder backing. Each lamella overlaps
    # the next as the shoulder turns. The underlying sleeve remains continuous.
    sleeve = shell(arm,ARM,wool,52,28,_arm,True)
    _border(arm,sleeve,.22,.287,team,.006,52)
    for i in range(3):
        def scale(u,v):
            a = 2*pi*u
            t = .36+i*.137+v*.186+.034*(1-v)*cos(5*a)
            return sleeve(a,t)+_normal(a)*(.014-.008*v+i*.003)
        arm.patch(54,7,scale,hide if i%2==0 else skive,True)
        arm.sweep([scale(j/54,0) for j in range(54)],.0046,welt,6,close=True)
        for j in range(10):
            button(arm,scale((j+.5)/10,.109),.0042,bronze)
    seam(arm,sleeve,.89,.0056,welt)
    return torso,arm


def _gambeson():
    torso,arm = Batch(),Batch()
    def quilt(a,t,p):
        p = _chest(a,t,p)
        rise = .0064*(1-cos(a*28))*(1-.38*cos(2*pi*t))
        rise *= 1-.79*max(0,1-abs(t-.294)*6)
        return p+_normal(a)*rise
    chest = shell(torso,CHEST,flax,140,38,quilt,True)
    for i in range(28):
        a = pi*i/14
        torso.sweep([chest(a,.021+.897*j/27) for j in range(28)],.00175,sewing,4)
    _border(torso,chest,.017,.079,team,.007,112)
    # A centre flap closes above the belt. Toggles are three-dimensional
    # so the cords and the edge of the quilt remain separate in close-up.
    def placket(u,v):
        a = (u-.5)*.222
        return chest(a,.334+.516*v)-Y*.013
    torso.patch(6,27,placket,flax,True)
    for u in (0,1):
        torso.sweep([placket(u,i/25) for i in range(26)],.0041,binding,5)
    for j in range(5):
        t = .389+.092*j
        p = chest(0,t)-Y*.039
        l = chest(-.237,t)-Y*.006
        r = chest(.249,t)-Y*.006
        for s in (-1,1):
            torso.sweep([l,p+Z*.004*s,r],.0039,sewing,5)
        torso.rod(p-X*.008-Z*.018,p+X*.008+Z*.018,.0068,brown,9,.0057)
    def neck(a,t,p):
        p.z -= .069*(1-t*.807)*max(0,cos(a))**6
        p.z += .039*t*max(0,-cos(a))**3
        return p+_normal(a)*(.0027*sin(15*a))
    collar = shell(torso,[(.422,.177,.154),(.467,.149,.14),(.492,.121,.127),
                          (.521,.124,.129),(.562,.108,.109)],flax,64,17,neck)
    for i in range(20):
        torso.sweep([collar(i*pi/10,.275+.7*j/9) for j in range(10)],.0019,sewing,4)
    _border(torso,collar,.753,.972,team,.004)
    def roll(a,t,p):
        p = _arm(a,t,p)
        return p+_normal(a)*(.0046*(1-cos(12*a))*sin(pi*t))
    sleeve = shell(arm,ARM,flax,60,27,roll,True)
    for j in range(12):
        arm.sweep([sleeve(j*pi/6,.048+i*.927/24) for i in range(25)],.0018,sewing,4)
    for k in (.203,.641):
        _border(arm,sleeve,k,k+.063,team if k>.5 else binding,.005,60)
    return torso,arm


def _mail():
    torso,arm = Batch(),Batch()
    def weight(a,t,p):
        p = _chest(a,t,p)
        p.z -= .068*(1-t)**3*(1-.794*abs(cos(a))**11)
        p.z -= .006*sin(a*8+.38)*(1-t)**3
        p += _normal(a)*(.006*sin(pi*t)+.029*(1-t)**5-.009*max(0,1-abs(t-.299)*7))
        p.z += .019*(1-t)**5*abs(sin(a))**1.25
        return p
    chest = shell(torso,CHEST,mail,84,38,weight,True)
    _link_edge(torso,chest,.008,98)
    for a in (-.607,.607):
        # The leather baldric runs over the shoulder and is gathered
        # to the belt by a small hinged buckle on either side.
        def belt(u,v):
            t = .274+.637*v
            angle = a*(1+.437*v)+.163*(u-.5)
            return chest(angle,t)+_normal(angle)*.007
        torso.patch(5,24,belt,strap,True)
        _buckle(torso,belt(.5,.398)-Y*.007)
        for j in range(3):
            button(torso,belt(.5,.481+j*.043)-Y*.003,.0038,bronze)
    def neck(a,t,p):
        p.z -= max(0,cos(a))**5*.105*(1-t)**1.26
        p.z += .036*t*max(0,-cos(a))**3
        p.z -= abs(sin(a))*.023*(1-t)
        return p+_normal(a)*(.0031*sin(19*a+t*3)+.004*cos(18*t+cos(4*a)))
    collar = shell(torso,[(.461,.203,.212),(.492,.178,.172),(.516,.149,.148),
                          (.539,.123,.118),(.571,.098,.102)],mail,78,23,neck)
    _link_edge(torso,collar,.009,78)
    _border(torso,collar,.699,.921,team,.006,72)
    seam(torso,collar,.964,.0062,strap)
    sleeve = shell(arm,ARM,sleeve_mail,60,31,_arm,True)
    # A rolled edge on a short mail sleeve protects the padded arming
    # jacket. Its folds fall into the articulated elbow below the trim.
    def sleeve_edge(u,v):
        a = 2*pi*u
        t = .178+.641*v+.014*cos(a*4)*(1-v)
        return sleeve(a,t)+_normal(a)*(.019*(1-v)+.001)
    arm.patch(60,19,sleeve_edge,sleeve_mail,True)
    _link_edge(arm,lambda a,t:sleeve_edge(a/(2*pi),t),.007,42)
    _border(arm,sleeve,.619,.677,team,.015,60)
    return torso,arm


def make(w):
    w.section("Armoury • fitted coats")
    for kind,pattern in (('hide',_hide),('gambeson',_gambeson),('mail',_mail)):
        torso,arm = pattern()
        key = 'm-'+kind
        w.add(key,torso)
        w.add(key+'-arm',arm)
        w.add(key+'-cuff',_cuff(kind))
