"""Clothes and faces made to the dimensions of the combat harness. No imported bodies."""

from forms import *

cord=material('Waxed thread','c5a979',3)
brown=material('Worn saddle leather','633925',6,0,.59)
skin_warm=material('Cheeks','b57857',8,0,.63)
lip=material('Lip','854535',0,0,.71)
felt=material('Felt','5a432f',3)
wool=material('Chausses','4f463d',3)
sole=material('Sole','2e221a',6)
russet=material('Rust linen','8e4b2e',3)
dull_brass=material('Aged fastenings','b38348',1,.73,.46)

def section(stations,t):
    f=min(.999999,max(0,t))*(len(stations)-1)
    k=int(f);u=f-k
    p,q,a,b=[stations[min(len(stations)-1,max(0,k+j))] for j in (-1,0,1,2)]
    return [y+.5*u*(z-x+u*(2*x-5*y+4*z-w+u*(3*(y-z)+w-x))) for x,y,z,w in zip(p,q,a,b)]

def shell(b,stations,m,sides=40,rows=20,fold=None,caps=False):
    # Rings run round the body from the centre front. Intermediate sections
    # are cubic. A callback can cut the hem, shape muscles or pleat the cloth.
    def coord(a,t):
        values=section(stations,t)
        z,rx,ry=values[:3]
        yoff=values[3] if len(values)>3 else 0.
        xoff=values[4] if len(values)>4 else 0.
        p=Vector((xoff+rx*sin(a),yoff-ry*cos(a),z))
        return fold(a,t,p) if fold else p
    pts=[coord(2*pi*i/sides,j/rows) for j in range(rows+1) for i in range(sides)]
    faces=[]
    for j in range(rows):
        for i in range(sides):
            l=j*sides+i;r=j*sides+(i+1)%sides
            faces.append((l,r,r+sides,l+sides))
    if caps:faces.extend([tuple(reversed(range(sides))),tuple(range(sides*rows,len(pts)))])
    b.add(pts,faces,m,True)
    return coord

def seam(b,sheet,t,r,m,n=52):
    b.sweep([sheet(i*pi*2/n,t) for i in range(n)],r,m,6,close=True)

def button(b,p,r,m=dull_brass):
    b.blob(p,(r,r*.64,r),m,0,2,smooth=True)

def cloth_fold(a,t,p):
    f=.0064*sin(12*a+2.63*t)+.0038*cos(19*a-3.24*t)+.0025*sin(29*a+t)
    f+=.0026*sin(44*t+4.91*cos(a)+a)*(.59+.41*cos(6*a))
    return p+Vector((sin(a)*f,-cos(a)*f,.0031*cos(7*a+4*t)))

# Use the original source patterns, with a dedicated working cut and tool pivots.
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent/'fitting'))
import clothes
import period
import form
import human
import hair as grooming
from figure import ARM_JOINT, ELBOW, WRIST

linen=material('Unbleached flax','c7b697',3)
hemp=material('Sleeve hem','ad9d7e',3)
apron=material('Oiled work apron','78472b',6,0,.68)
apron_dark=material('Worn pocket edges','44291b',6,0,.66)
bast=material('Plaited rush','d4b272',3)
rush=material('Sun bleached straw','c4a068',3)
braid=material('Rush bindings','88613a',3)
locks=material('Umber hair','34241b',6)
sun_skin=material('Tanned skin','b37a54',8,0,.62)
sclera=material('Sclera','baada1',0,0,.36)
eye=material('Iris','514b37',0,0,.27)
dark_hair=material('Brow and lashes','2f241e',6)
grey=material('Ash brown hair','574437',6)
lead=material('Hammered ferrules','87877c',1,.78,.55)

def bind(batch,source,frame,mat,accept=None,flip=False):
    """Bake the fitted pattern in one joint frame. Keep the real cut and every selected face."""
    obj=source.data
    colour=obj.color_attributes.get('Col')
    index={}
    groups={}
    for face in obj.polygons:
        c=face.center
        if accept and not accept(c):continue
        raw=colour.data[face.vertices[0]].color if colour else None
        surface=mat(c,raw) if callable(mat) else mat
        group=groups.setdefault(surface,[])
        indices=[]
        for i in face.vertices:
            if i not in index:index[i]=len(index)
            indices.append(index[i])
        group.append(tuple(reversed(indices)) if flip else tuple(indices))
    start=len(batch.verts)
    batch.verts.extend(frame(obj.vertices[i].co.copy()) for i in index)
    for surface,faces in groups.items():
        if surface not in batch.palette:batch.palette.append(surface)
        batch.surface.extend([batch.palette.index(surface)]*len(faces))
        batch.smooth.extend([True]*len(faces))
        batch.faces.extend(tuple(i+start for i in f) for f in faces)

def local(v,origin,d):
    z=-d.normalized()
    y=z.cross(X).normalized()
    x=y.cross(z).normalized()
    q=v-origin
    return Vector((q.dot(x),q.dot(y),q.dot(z)))


def fit_body_layer(batch, female, pivot):
    """Apply the same standing-space fit to every layer before returning to its pivot."""
    mesh=bpy.data.meshes.new('fit')
    mesh.from_pydata([Vector(v)+Vector(pivot) for v in batch.verts],[],[])
    item=bpy.data.objects.new('pattern',mesh)
    form.fit(item,female)
    batch.verts=[v.co-Vector(pivot) for v in mesh.vertices]
    bpy.data.objects.remove(item)
    bpy.data.meshes.remove(mesh)
    return batch

def radial(batch, factor):
    # Taper about the limb axis without changing the placement of a joint.
    batch.verts=[Vector((x*factor,y*factor,z)) for x,y,z in batch.verts]
    return batch

def discard_sources(before):
    for ob in set(bpy.data.objects)-before:
        bpy.data.objects.remove(ob,do_unlink=True)
