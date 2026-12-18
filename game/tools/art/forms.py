"""Small mesh batches for the BlenderCLI scene. Metres, Z up, front toward -Y."""
import math
import random
from math import pi, sin, cos
from mathutils import Matrix, Vector
import bpy
import bmesh

materials = []
def material(name, colour, finish=0, metal=0., rough=.76):
    mat = bpy.data.materials.new(name)
    rgb = [pow(int(colour[i:i+2],16)/255,2.2) for i in (0,2,4)]
    mat.diffuse_color = (*rgb,1.)
    mat.metallic = max(0,metal)
    mat.roughness = rough
    mat["iso_metal"] = metal
    mat["iso_finish"] = finish
    materials.append(mat)
    return mat

stone=material("Dressed limestone","b1a285",7)
slate=material("Ashlar","787572",7)
marble=material("Pentelic stone","ede1c2",8)
plaster=material("Lime plaster","dcc7a2",8)
cream=material("Pale stone trim","d9c9ab",8)
clay=material("Ochre limewash","c6865d",8)
limestone=material("Sunburnt limestone","c5ac84",7)
shadow=material("Recess","251c1b",0)
glass=material("Deep window","1a2427",0,.13,.32)
roof=material("Grey slate","55616a",10)
terracotta=material("Terracotta tiles","ad5336",10)
sienna=material("Weathered clay tiles","b4653b",10)
timber=material("Chestnut","684226",2)
oak=material("Oak","865d3a",2)
dark=material("Tarred wood","3d2d24",2)
board=material("Pine","a2774d",2)
thatch=material("Reeds","b69354",8)
tile=material("Burnt clay","88432c",8)
iron=material("Wrought iron","4b4a46",1,.87,.44)
steel=material("Honed steel","aeb7bc",1,.9,.34)
bronze=material("Bronze","ab783a",1,.81,.34)
brass=material("Brass","e1b762",1,.82,.28)
team=material("Heraldic linen","ffffff",3,-1)
paint=material("Dyed wood","ffffff",5,-1)
cloth=material("Undyed linen","e0cba1",3)
shirt=material("Wool","937c5d",3)
leather=material("Leather","563b2a",6)
skin=material("Skin","be885f",8)
hair=material("Hair","493425",6)
grain=material("Grain","cc9a46",9)
honey=material("Wheat","e0bd65",9)
leaf=material("Leaf","667536",9)
fruit=material("Fruit","a73c29",8)
green=material("Herbs","8b923a",9)
copper=material("Copper","a24c2c",1,.58,.46)
charcoal=material("Charcoal","2a2624")
ore=material("Gold","edac35",1,.66,.36)
earth=material("Earth","694732",8)
bark=material("Bark","564433",8)
X,Y,Z = Vector((1,0,0)),Vector((0,1,0)),Vector((0,0,1))
def rot(a,axis='Z'):
    return Matrix.Rotation(a,3,axis)

class Batch:
    def __init__(self):
        self.verts=[]
        self.faces=[]
        self.palette=[]
        self.surface=[]
        self.smooth=[]
    def add(self,coords,faces,m,smooth=False):
        off=len(self.verts)
        self.verts.extend(coords)
        if m not in self.palette:self.palette.append(m)
        n=self.palette.index(m)
        for f in faces:
            self.faces.append(tuple(off+i for i in f))
            self.surface.append(n)
            self.smooth.append(smooth)
    def box(self,p,d,m,r=None):
        x,y,z=(a*.5 for a in d)
        points=[(-x,-y,-z),(x,-y,-z),(x,y,-z),(-x,y,-z),(-x,-y,z),(x,-y,z),(x,y,z),(-x,y,z)]
        v=Vector(p)
        coords=[v+(r@Vector(q) if r else Vector(q)) for q in points]
        self.add(coords,[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],m)
    def beam(self,a,b,width,m,depth=None):
        a,b=Vector(a),Vector(b)
        d=b-a
        if d.length<1e-5:return
        basis=d.to_track_quat("Z","Y").to_matrix()
        self.box((a+b)*.5,(width,depth or width,d.length),m,basis)
    def lathe(self,p,profile,m,n=24,r=None,smooth=False,caps=True):
        p=Vector(p)
        pts=[]
        for row in profile:
            h,x=row[:2]
            y=row[2] if len(row)>2 else x
            offset=row[3] if len(row)>3 else 0
            for i in range(n):
                a=i*2*pi/n
                q=Vector((cos(a)*x,sin(a)*y+offset,h))
                pts.append(p+(r@q if r else q))
        faces=[]
        for j in range(len(profile)-1):
            for i in range(n):
                a,b=i+j*n,(i+1)%n+j*n
                faces.append((a,b,b+n,a+n))
        if caps:
            faces.extend([tuple(reversed(range(n))),tuple(range(len(pts)-n,len(pts)))])
        self.add(pts,faces,m,smooth)
    def rod(self,a,b,radius,m,n=12,end=None,smooth=False):
        a,b=Vector(a),Vector(b)
        d=b-a
        if d.length<1e-5:return
        self.lathe(a,[(0,radius),(d.length,end or radius)],m,n,d.to_track_quat('Z','Y').to_matrix(),smooth)
    def blob(self,p,d,m,noise=0,level=1,r=None,smooth=False):
        points,faces=ico[level]
        coords=[]
        for v in points:
            s=1+noise*random.uniform(-1,1) if noise else 1
            q=Vector((v.x*d[0],v.y*d[1],v.z*d[2]))*s
            coords.append(Vector(p)+(r@q if r else q))
        self.add(coords,faces,m,smooth)
    def patch(self,n,h,fn,m,smooth=False):
        points=[fn(i/n,j/h) for j in range(h+1) for i in range(n+1)]
        faces=[]
        for j in range(h):
            for i in range(n):
                k=j*(n+1)+i
                faces.append((k,k+1,k+n+2,k+n+1))
        self.add(points,faces,m,smooth)
    def sweep(self,points,radii,m,sides=8,caps=True,close=False):
        """Parallel transport a ring down a polyline, retaining the round profile at bends."""
        points=[Vector(p) for p in points]
        if len(points)<2:raise ValueError("A curve needs at least two points")
        coords=[];faces=[]
        across=None
        for i,p in enumerate(points):
            a=points[i-1] if i or close else p
            b=points[(i+1)%len(points)] if close or i<len(points)-1 else p
            d=(b-a).normalized()
            if d.length<.95:raise ValueError("Degenerate spine")
            if across is None or abs(across.dot(d))>.985:
                across=d.orthogonal()
            across=(across-d*across.dot(d)).normalized()
            depth=d.cross(across)
            r=radii[i] if isinstance(radii,(list,tuple)) else radii
            for j in range(sides):
                t=2*pi*j/sides
                coords.append(p+(across*cos(t)+depth*sin(t))*r)
        for row in range(len(points) if close else len(points)-1):
            base=row*sides; nxt=((row+1)%len(points))*sides
            for j in range(sides):
                k=(j+1)%sides
                faces.append((base+j,base+k,nxt+k,nxt+j))
        if caps and not close:
            faces.extend([tuple(reversed(range(sides))),tuple(range(len(coords)-sides,len(coords)))])
        self.add(coords,faces,m,True)
    def hoop(self,p,r,depth,m,turn=None,n=32,tube=8):
        centre=Vector(p)
        def point(i):
            q=Vector((r*cos(i),r*sin(i),0))
            return centre+(turn@q if turn else q)
        self.sweep([point(i*2*pi/n) for i in range(n)],depth,m,tube,close=True)
    def pierce(self,profile,delta,m):
        """Extrusion of a flat polygon along delta."""
        start=[Vector(p) for p in profile]
        d=Vector(delta)
        count=len(start)
        faces=[tuple(reversed(range(count))),tuple(range(count,count*2))]
        for j in range(count):
            k=(j+1)%count
            faces.append((j,k,k+count,j+count))
        self.add(start+[p+d for p in start],faces,m)
    def into(self,other,p=(0,0,0),angle=0):
        basis=rot(angle)
        pivot=Vector(p)
        offset=len(other.verts)
        other.verts.extend([pivot+basis@Vector(v) for v in self.verts])
        for f,m,s in zip(self.faces,self.surface,self.smooth):
            mat=self.palette[m]
            if mat not in other.palette:other.palette.append(mat)
            other.surface.append(other.palette.index(mat))
            other.faces.append(tuple(offset+i for i in f))
            other.smooth.append(s)
    def finish(self,key,location,collection,bevel=0):
        mesh=bpy.data.meshes.new(key)
        mesh.from_pydata(self.verts,[],self.faces)
        for mat in self.palette:mesh.materials.append(mat)
        for polygon,index,smooth in zip(mesh.polygons,self.surface,self.smooth):
            polygon.material_index=index
            polygon.use_smooth=smooth
        mesh.update()
        obj=bpy.data.objects.new(key,mesh)
        collection.objects.link(obj)
        obj.location=location
        if bevel>0:
            modifier=obj.modifiers.new("Worn arrises","BEVEL")
            modifier.width=bevel
            modifier.segments=2
            modifier.limit_method='ANGLE'
            modifier.angle_limit=math.radians(38)
            modifier.use_clamp_overlap=True
        return obj

ico={}
for level in (1,2,3):
    mesh=bmesh.new()
    bmesh.ops.create_icosphere(mesh,subdivisions=level,radius=1)
    mesh.verts.index_update()
    ico[level]=([v.co.copy() for v in mesh.verts],[tuple(v.index for v in f.verts) for f in mesh.faces])
    mesh.free()
