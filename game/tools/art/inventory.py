"""Render the town item atlas with BlenderCLI. Use the generated Blender scenes or the checked-in sources."""
import random
import sys
from pathlib import Path
from math import pi, sin, cos, sqrt
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0,str(Path(__file__).resolve().parent))
import studio

ART=Path(__file__).resolve().parents[2]/'art'
root=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else ART/'runtime'
scenes=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else ART/'blender'
root.mkdir(parents=True,exist_ok=True)
studio.load(scenes,['company','equipment','atelier'])
from forms import (Batch, rot, material, leather, bark, board, oak, stone, slate, iron, steel,
                   bronze, brass, cloth, grain, honey, charcoal, tile, green, plaster, shadow)
from settlement.markets import bolt, crust, meal, madder, weld, woad, plum, balance
from settlement.joinery import pot, fired, ashlar
from settlement.yard import hemp, ironstone, hematite
from settlement.industry import anvil
from settlement.maritime import mackerel
from settlement.military import arming_sword, heater_shield, corselet
from settlement.textiles import buff

COLUMNS,ROWS,TILE=28,26,72
random.seed(219)
scene=bpy.context.scene

# The camera has one orthographic unit per cell. Project the true vertices
# to leave an equal gutter for each silhouette, even for long tools.
eye=Vector((.46,-1,.514))
turn=(-eye).to_track_quat('-Z','Y').to_matrix().to_4x4()
tiles={}
def mesh(key,p=(0,0,0),yaw=0,tilt=0,tone=None):
    ob=studio.piece(key,Matrix.Translation(p)@Matrix.Rotation(yaw,4,'Z')@Matrix.Rotation(tilt,4,'Y'))
    if tone:
        for slot in ob.material_slots:
            if slot.material and slot.material.get('iso_metal',0)<0:
                slot.link='OBJECT'
                slot.material=tone
    return ob

def cell(index,*items,scale=.855):
    if index in tiles or not 0<=index<COLUMNS*ROWS:raise ValueError(index)
    tiles[index]=items
    objects=[it.finish('Plate '+str(index),(0,0,0),scene.collection) if isinstance(it,Batch)
             else it for it in items]
    # Some cuts have several thousand seams and folds. Project the vertex buffer in bulk.
    lo=np.full(3,np.inf)
    hi=-lo
    for ob in objects:
        transform=np.asarray(turn.transposed()@ob.matrix_world)
        data=ob.data.vertices
        points=np.empty(len(data)*3,dtype=np.float32)
        data.foreach_get("co",points)
        projected=points.reshape(-1,3)@transform[:3,:3].T+transform[:3,3]
        lo=np.minimum(lo,projected.min(axis=0))
        hi=np.maximum(hi,projected.max(axis=0))
    fit=scale/max((hi-lo)[:2])
    centre=Vector((index%COLUMNS-(COLUMNS-1)/2,(ROWS-1)/2-index//COLUMNS,0.))
    mat=turn@Matrix.Translation(centre-Vector((lo+hi)*(.5*fit)))@Matrix.Scale(fit,4)@turn.transposed()
    for ob in objects:ob.matrix_world=mat@ob.matrix_world


def staples():
    b=Batch()
    for j in range(3):
        x=(j-1)*.231
        p=Batch()
        p.lathe((0,0,0),[(0,.289,.202),(.047,.322,.218),(.182,.274,.196),
                         (.232,.221,.149),(.261,.101,.072)],(crust,grain,crust)[j],32,smooth=True)
        for i in (-1,0,1):
            p.blob((i*.118,.003,.26-.021*abs(i)),(.028,.106,.019),meal,.081,2,rot(-.39),True)
        p.into(b,(x,.213 if j==1 else -.112,j*.069),.314*j-.371)
    cell(0,b)
    b=Batch()
    for x,z in ((-.139,.143),(.142,.144),(0,.378)):
        start=(x,-.418,z)
        b.rod(start,(x,.446,z),.139,bark,16,.147)
        for i in range(11):
            a=2*pi*i/11
            b.rod((x+.135*cos(a),-.411,z+.135*sin(a)),
                  (x+.139*cos(a+.11),.43,z+.141*sin(a+.11)),.009,oak,5)
        b.rod((x,-.425,z),start,.124,board,18)
        for r in (.039,.082):b.hoop((x,-.43,z),r,.007,oak,rot(pi/2,'X'),21,5)
    for y in (-.216,.246):
        b.hoop((0,y,.232),.299,.023,hemp,rot(pi/2,'X'),26,6)
    cell(1,b)
    for i in (2,4):
        b=Batch()
        for n in range(7):
            a=n*pi/3
            r=.312 if n else .0
            b.blob((r*cos(a),r*sin(a),.149 if n else .361),(.227,.19,.2),
                   random.choice(ashlar) if i==2 else random.choice((ironstone,hematite,charcoal)),.112,2,rot(a))
        if i==4:
            for j in range(17):
                a=2.4*j
                b.blob((.33*cos(a),.328*sin(a),.361),(.063,.073,.073),hematite if j%3 else iron,.184,2,rot(a))
        cell(i,b)
    b=Batch()
    for x,y,n in ((-.233,.156,7),(.18,.089,4),(-.071,-.218,2)):
        for j in range(n):
            X=x+.014*cos(j*4)
            Z=j*.055
            b.lathe((X,y,Z),[(0,.18),(.011,.19),(.042,.19),(.053,.18)],brass,32)
            b.hoop((X,y,Z+.053),.15,.009,bronze,n=26,tube=5)
            b.lathe((X,y,Z+.051),[(0,.094),(.016,.086)],brass,6)
    cell(3,b)
    cell(6,mesh('wool-basket',yaw=.129))
    b=Batch()
    for i in range(3):bolt(b,(i-1)*.151,0,.251 if i==1 else .089,[woad,madder,weld][i])
    cell(7,b)
    b=Batch()
    def skin(u,v):
        x=.276+.119*cos(v*4*pi)+.032*sin(v*11*pi)
        return (x*(u*2-1),.318*v-.141+.061*cos(pi*3*u),.793*v+.091*abs(u-.5))
    b.patch(19,17,skin,buff,True)
    b.sweep([skin(j/24,1) for j in range(25)],.017,leather,7)
    for k in (0,1):b.sweep([skin(k,j/30) for j in range(31)],.014,leather,6)
    cell(8,b)
    b=Batch()
    for i in range(3):
        x,z=(i-1)*.156,.345 if i==1 else .099
        b.rod((x,-.247,z),(x,.284,z),.134,leather,23)
        for j in range(4):b.hoop((x,-.249,z),.033+j*.032,.01,crust,rot(pi/2,'X'),24,5)
        b.hoop((x,-.053,z),.138,.021,hemp,rot(pi/2,'X'),19,6)
    cell(9,b)
    b=Batch()
    for i,m in enumerate((woad,madder,plum)):
        x,y=(i-1)*.284,.261 if i==1 else -.019
        pot(b,(x,y,0),.191,random.choice(fired))
        b.lathe((x,y,.281),[(0,.133),(.012,.134),(.034,.09)],m,21)
        b.blob((x,y,.296),(.123,.117,.047),m,.221,2,smooth=True)
    cell(10,b)
    for j in range(3):
        b=Batch()
        surface=(honey,grain,green)[j]
        if j==0:
            b.lathe((0,0,0),[(0,.223,.209),(.116,.298),(.302,.242),(.362,.257),(.404,.243),(.389,.198)],cloth,24,smooth=True)
            for h in (.301,.318):b.hoop((0,0,h),.243,.016,hemp,n=24,tube=6)
            top=.427
        elif j==1:
            b.lathe((0,0,0),[(0,.192),(.031,.219),(.225,.332),(.264,.339),(.264,.292),(.18,.222)],oak,24,caps=False)
            for i in range(4):b.hoop((0,0,.169+.029*i),.32+.013*i,.016,board,n=23,tube=5)
            top=.327
        else:
            b.lathe((0,0,0),[(0,.179),(.062,.258),(.198,.312),(.213,.326),(.247,.318),(.214,.28)],tile,24,smooth=True)
            b.hoop((0,0,.221),.319,.016,plaster,n=24,tube=6)
            top=.304
        for i in range(139):
            a=2.4*i
            r=(.017,.024,.023)[j]*sqrt(i)
            b.blob((r*cos(a),r*sin(a),top+.037*random.random()-r*.264),
                   ((.047,.019,.017),(.051,.014,.021),(.038,.039,.04))[j],surface,.107,1,rot(a),True)
        cell(11+j,b)


def strung_bow():
    """Assemble the articulated stave from the combat model at half draw."""
    group=Matrix.Rotation(-.655,4,'Y')@Matrix.Rotation(1.983,4,'Z')
    parts=[mesh("bow")]
    thickness=Matrix.Diagonal((1.69,1.69,1.,1.))
    parts[0].matrix_world=group@thickness
    nock=Vector((0,.509,.056))
    for side in (-1,1):
        end=Vector((0,0,.1*side))
        for i in range(6):
            angle=-.945*(i+.5)/6+(.22 if i==5 else 0)
            orientation=rot(pi if side<0 else 0,'Y')@rot(angle,'X')
            section=mesh('stave-'+str(i))
            section.matrix_world=group@Matrix.Translation(end)@orientation.to_4x4()@thickness
            parts.append(section)
            end+=orientation@Vector((0,0,.12))
        axis=end-nock
        string=mesh("string")
        string.matrix_world=(group@Matrix.Translation(nock)@
                axis.to_track_quat("Z","Y").to_matrix().to_4x4()@
                Matrix.Diagonal((3.99,3.99,axis.length,1.)))
        parts.append(string)
    arrow=mesh("arrow")
    arrow.matrix_world=(group@Matrix.Translation(nock+Vector((-.024,-.734,0)))@
                       Matrix.Rotation(pi/2,4,"X")@Matrix.Diagonal((2.17,2.17,1.,1.)))
    parts.append(arrow)
    return parts


def armoury():
    """Item indices follow the stock goods in rts/rules.hpp."""
    sword=Batch()
    arming_sword(sword,(0,0,0))
    sword.verts=[rot(.72,'Y')@Vector((p.x*1.28,p.y,p.z)) for p in sword.verts]
    cell(5,sword,scale=.894)

    spear=mesh("spear",yaw=.18,tilt=.721)
    # Keep slender weapons readable at the 49-pixel list size.
    spear.matrix_world=spear.matrix_world@Matrix.Diagonal((1.86,1.54,1,1))
    cell(14,spear,scale=.913)
    cell(15,*strung_bow(),scale=.896)
    shield=Batch()
    heater_shield(shield,(0,0,0),1,woad)
    cell(16,shield,scale=.894)
    for index,key in ((17,"m-hide"),(18,"m-gambeson"),(19,"m-mail")):
        plates=[mesh(key,tone=woad)]
        for side in (-1,1):
            plates.append(mesh(key+"-arm",(side*.204,0,.443),tilt=-side*.292,tone=woad))
        cell(index,*plates,scale=.879)
    helmet=Batch()
    helmet.lathe((0,0,0),[(0,.201,.236),(.083,.165,.189),(.162,.169,.202),(.238,.149,.191),
                      (.298,.127,.144),(.343,.084,.093),(.366,.02,.036)],steel,32,smooth=True)
    helmet.lathe((0,0,0),[(.016,.201,.231),(.021,.207,.237),(.042,.191,.22)],bronze,32)
    helmet.lathe((0,-.067,0),[(.076,.171,.148),(.157,.157,.222),(.18,.166,.172),
                         (.214,.158,.151),(.239,.143,.141)],iron,32)
    for s in (-1,1):
        helmet.box((.073*s,-.225,.196),(.141,.034,.024),shadow,rot(.138*s))
        for j in range(4):
            helmet.box((s*(.033+j*.027),-.264+.018*j,.134),(.011,.025,.04),shadow,rot(-.314,'X'))
        helmet.blob((s*.163,-.061,.201),(.021,.026,.026),brass,0,2,smooth=True)
    helmet.sweep([(0,-.278,.136),(0,-.251,.203),(0,-.169,.294),(0,-.058,.371),
             (0,.041,.373),(0,.168,.291)],.012,brass,9)
    helmet.verts=[Vector(v)+Vector((0,0,.886)) for v in helmet.verts]
    cuirass=Batch()
    corselet(cuirass,(0,0,0),stand=False)
    cell(20,helmet,cuirass)
    fish=Batch()
    for i,angle in enumerate((-.493,-.351)):
        mackerel(fish,((i-.5)*.109,-i*.046,(i-.5)*.128),rot(angle,'Y'),1.154)
    cell(21,fish,scale=.876)

    club=mesh("rough-stick",yaw=.261,tilt=.701)
    club.matrix_world=club.matrix_world@Matrix.Diagonal((1.342,1.342,1,1))
    cell(22,club,scale=.91)
    cell(23,mesh("thrown-stone",yaw=-.41,tilt=1.039),scale=.803)
    # Generic goods in store use a single representative cut. Household
    # garments still use the exact cut, dye and pattern tiles below.
    cell(24,mesh("straw"),mesh("hatband0"))
    cell(25,mesh("m-coat0-0"),*[mesh("m-arm0",(s*.198,0,.381),tilt=-s*.409) for s in (-1,1)])
    cell(26,mesh("m-belt",(0,0,-.042)),
         *[mesh("trouser0",(s*.094,0,0),tilt=-s*.095) for s in (-1,1)])
    cell(27,*[item for s in (-1,1) for item in (
        mesh("boot0",(s*.092,.031,.431),yaw=-.083*s),
        mesh("bootband0",(s*.092,.031,.431),yaw=-.083*s),
        mesh("turnshoe",(s*.092,0,0),yaw=-.083*s))])


def clothing():
    # Each garment occupies a row. The four patterns and seven colours are
    # precomputed so an inventory scroll never triggers a draw of the 3D mesh.
    hues=[(.63,.514,.339),(.394,.056,.033),(.064,.155,.261),(.168,.254,.122),
          (.502,.249,.045),(.218,.063,.111),(.129,.061,.032)]
    palette=[]
    for i,rgb in enumerate(hues):
        tone=material('Yarn '+str(i),'ffffff',3)
        tone.diffuse_color=(*rgb,1.)
        palette.append(tone)
    for pattern in range(4):
        for colour,tone in enumerate(palette):
            for female in range(2):
                for cut in range(3):
                    offset=(2+12*female+cut)*COLUMNS+7*pattern+colour
                    style(offset,cut,str(pattern),female,tone)


def style(idx,cut,pattern,female,tone):
    hat=('straw','bonnet','kerchief') if female else ('straw','cap','bycocket')
    crown=[mesh(hat[cut],tone=tone)]
    if not (female and cut==1):crown.append(mesh('hatband'+pattern,tone=tone))
    cell(idx,*crown)
    upper=[mesh('f-shirt'+pattern if female else 'm-coat'+str(cut)+'-'+pattern,tone=tone)]
    for s in (-1,1):
        upper.append(mesh('arm'+pattern if female else 'm-arm'+str(cut),(s*.198,0,.381),tilt=-s*.409,tone=tone))
        if female and cut==1:upper.append(mesh('puffs',(s*.198,0,.381),tilt=-s*.409,tone=tone))
    if female:upper.append(mesh('f-yoke'+str(cut),tone=tone))
    cell(idx+3*COLUMNS,*upper)
    lower=[]
    if female:
        skirt=mesh('skirt'+pattern,tone=tone)
        skirt.matrix_world=Matrix.Diagonal((.957 if cut==0 else 1.,1.,(.818,.966,1.094)[cut],1.))
        lower.append(skirt)
        if cut==1:lower.append(mesh('wrap',tone=woad))
    else:
        for s in (-1,1):
            lower.append(mesh('trouser'+pattern,(s*.094,0,0),tilt=-s*.095,tone=tone))
            if cut:lower.append(mesh('breeches' if cut==1 else 'trousers',(s*.094,0,0),tilt=-s*.095,tone=tone))
        waistband=Batch()
        waistband.lathe((0,0,-.038),[(-.127,.187,.106),(-.067,.182,.11),(.023,.177,.136),
                        (.065,.179,.124),(.065,.155,.097),(0.,.154,.092)],tone,26,smooth=True,caps=False)
        lower.extend([waistband,mesh('m-belt',(0,0,-.042))])
    cell(idx+6*COLUMNS,*lower)
    footwear=[]
    for s in (-1,1):
        X=s*.092
        footwear.append(mesh('boot'+str(cut),(X,.031,.431),yaw=-.083*s,tone=tone))
        footwear.append(mesh('bootband'+pattern,(X,.031,.431),yaw=-.083*s,tone=tone))
        footwear.append(mesh('turnshoe',(X,0,0),yaw=-.083*s,tone=tone))
        if female:footwear.append(mesh('strap-shoe',(X,0,0),yaw=-.083*s,tone=tone))
    cell(idx+9*COLUMNS,*footwear)


def trades():
    cell(44,mesh('sickle',tilt=.131))
    cell(45,mesh('hammer',tilt=-.674))
    cell(46,mesh('logs'))
    cell(47,mesh('pick',tilt=.595))
    b=Batch()
    bolt(b,0,0,.1,madder)
    bolt(b,.192,0,.104,weld)
    cell(48,b,mesh('shear-l',(-.06,-.218,.279),tilt=1.322),mesh('shear-r',(-.06,-.218,.279),tilt=1.322))
    b=Batch()
    anvil(b,0,0,0)
    cell(49,b)
    b=Batch()
    balance(b,0,0,0)
    cell(50,b)
    cell(51,mesh('quiver',tilt=-.596))
    cell(52,mesh('grain-sack'))
    cell(53,mesh('seed-pouch'))
    cell(54,mesh('handcart'),mesh('wheel',(.444,-1.06,.36)),mesh('wheel',(-.444,-1.06,.36)))


staples()
armoury()
clothing()
trades()
# A single Cycles pass shades all plates with the same key and fill.
out=root/'inventory.png'
studio.prepare((0,0,0),eye,float(COLUMNS),(COLUMNS*TILE,ROWS*TILE),out,32,True)
scene.cycles.use_denoising=False
scene.render.image_settings.color_depth='8'
bpy.ops.render.render(write_still=True)
# Decode the PNG's display colour as straight alpha for the native sprite atlas.
image=bpy.data.images.load(str(out),check_existing=False)
image.colorspace_settings.name='Non-Color'
image.alpha_mode='STRAIGHT'
pixels=np.empty(COLUMNS*ROWS*TILE*TILE*4,dtype=np.float32)
image.pixels.foreach_get(pixels)
atlas=(np.clip(pixels.reshape(ROWS*TILE,COLUMNS*TILE,4)[::-1],0.,1.)*255+.5).astype('uint8')
for i in tiles:
    row,col=divmod(i,COLUMNS)
    a=atlas[row*TILE:(row+1)*TILE,col*TILE:(col+1)*TILE,3]
    if not np.any(a):raise ValueError('Empty cell '+str(i))
    if np.any(a[[0,-1],:]) or np.any(a[:,[0,-1]]):raise ValueError('Plate spills into adjacent cells '+str(i))
atlas.tofile(root/'inventory.rgba')
print(len(tiles),'town portraits')
