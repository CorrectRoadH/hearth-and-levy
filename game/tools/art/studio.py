"""Orthographic review and command portraits of the actual meshes and C++ grip poses."""
from pathlib import Path
import sys
import bpy
import numpy as np
from mathutils import Vector,Matrix

AXES=Matrix(((1,0,0,0),(0,0,-1,0),(0,1,0,0),(0,0,0,1)))
VERTEX=np.dtype([('p','<f4',3),('n','<f4',3),('rgb','<f4',3),('m','<f4'),
                 ('joint','<u4'),('r','<f4'),('finish','<u4')])
ASSERT_ORDER=['tool','sword','spear','bow','cart']
def link(ob):
    bpy.context.scene.collection.objects.link(ob)
    return ob

def load(art,names):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for file in names:
        with bpy.data.libraries.load(str(art/(file+'.blend')),link=False) as (source,into):
            into.objects=source.objects
        for ob in into.objects:
            link(ob)
            ob.hide_render=True

def reference(file):
    with Path(file).open('rb') as stream:
        nv,ni,count=np.fromfile(stream,'<u4',count=3)
        vertices=np.fromfile(stream,VERTEX,count=nv)
        triangles=np.fromfile(stream,'<u4',count=ni).reshape((-1,3))
        values=np.fromfile(stream,'<f4').reshape((5,count,3,4))
    poses={}
    for i,name in enumerate(ASSERT_ORDER):
        poses[name]=[AXES@Matrix(rows.tolist()+[[0,0,0,1]])@AXES.transposed() for rows in values[i]]
    albedo=np.column_stack([vertices[k] for k in ['rgb','m','r','finish']])
    paint,assign=np.unique(albedo,axis=0,return_inverse=True)
    pal=[]
    for i,(r,g,b,m,rough,finish) in enumerate(paint):
        mat=bpy.data.materials.new("Harness "+str(i))
        mat.diffuse_color=(r,g,b,1.)
        mat["iso_metal"]=float(m);mat["iso_finish"]=int(finish)
        mat.metallic=max(0.,m)
        mat.roughness=float(rough)
        pal.append(mat)
    for part in range(count):
        which=triangles[vertices['joint'][triangles[:,0]]==part]
        if not len(which):continue
        first,inv=np.unique(which,return_inverse=True)
        data=vertices[first]
        def blender(key):
            a=data[key]
            return np.column_stack((a[:,0],-a[:,2],a[:,1]))
        mesh=bpy.data.meshes.new('joint'+str(part))
        mesh.from_pydata(blender('p').tolist(),[],inv.reshape((-1,3)).tolist())
        for m in pal:mesh.materials.append(m)
        mesh.polygons.foreach_set('material_index',assign[which[:,0]].astype(np.int32))
        mesh.polygons.foreach_set('use_smooth',np.ones(len(which),bool))
        mesh.update()
        mesh.normals_split_custom_set_from_vertices(blender('n').tolist())
        link(bpy.data.objects.new(mesh.name,mesh)).hide_render=True
    return poses

def piece(key,matrix=None):
    ob=bpy.data.objects[key].copy()
    link(ob)
    ob.hide_render=False
    ob.matrix_world=matrix or Matrix.Identity(4)
    return ob

def fittings(folder):
    people={}
    for line in (folder/'fittings.tsv').read_text().splitlines():
        body,role,key,*values=line.split()
        transform=np.array(values,dtype=float).reshape((3,4)).tolist()
        matrix=AXES@Matrix(transform+[[0,0,0,1]])@AXES.transposed()
        people.setdefault((int(body),int(role)),[]).append((key,matrix))
    return people

def dressed(library,body,role):
    return [piece(name,pose) for name,pose in library[body,role]]

def light(name,direction,power,colour,angle=.24):
    lamp=bpy.data.lights.new(name,'SUN')
    lamp.energy=power;lamp.color=colour;lamp.angle=angle
    o=link(bpy.data.objects.new(name,lamp))
    o.rotation_euler=(-Vector(direction)).to_track_quat('-Z','Y').to_euler()

def prepare(target,eye,width,size,path,samples=24,transparent=False):
    s=bpy.context.scene
    for item in list(s.objects):
        if item.type in ('CAMERA','LIGHT'):bpy.data.objects.remove(item,do_unlink=True)
    for m in bpy.data.materials:
        if 'iso_metal' not in m:continue
        colour=tuple(m.diffuse_color)
        m.use_nodes=True
        node=m.node_tree.nodes.get('Principled BSDF')
        node.inputs['Base Color'].default_value=(.017,.069,.18,1.) if m['iso_metal']<0 else colour
        node.inputs['Metallic'].default_value=max(0,m['iso_metal'])
        node.inputs['Roughness'].default_value=m.roughness
        if m['iso_finish'] in (2,3,6,7,8):
            nodes=m.node_tree.nodes
            noise=nodes.new('ShaderNodeTexNoise')
            noise.inputs['Scale'].default_value={2:46,3:126,6:104,7:38,8:85}[m['iso_finish']]
            noise.inputs['Detail'].default_value=4
            bump=nodes.new('ShaderNodeBump')
            bump.inputs['Strength'].default_value=.24
            bump.inputs['Distance'].default_value=.007
            m.node_tree.links.new(noise.outputs['Fac'],bump.inputs['Height'])
            m.node_tree.links.new(bump.outputs['Normal'],node.inputs['Normal'])
    data=bpy.data.cameras.new('Inspection')
    data.type='ORTHO';data.ortho_scale=width
    cam=link(bpy.data.objects.new(data.name,data));s.camera=cam
    cam.rotation_euler=(-Vector(eye)).to_track_quat('-Z','Y').to_euler()
    cam.location=Vector(target)+Vector(eye).normalized()*32.
    light('Afternoon',(-3,-5,8),5.45,(1,.819,.647))
    light('Rim',(1,3,3),3.98,(1,.71,.521))
    light('Skylight',(3,-4,1),1.22,(.58,.747,1))
    s.world=bpy.data.worlds.new('Sky')
    s.world.color=(.347,.397,.48)
    s.render.engine='CYCLES'
    s.cycles.samples=samples
    s.cycles.max_bounces=4
    s.cycles.use_denoising=True
    try:
        prefs=bpy.context.preferences.addons['cycles'].preferences
        prefs.compute_device_type='OPTIX';prefs.get_devices()
        if any(d.type=='OPTIX' for d in prefs.devices):
            for dev in prefs.devices:dev.use=dev.type=='OPTIX'
            s.cycles.device='GPU'
    except Exception as e:print(e)
    s.render.resolution_percentage=100
    s.render.resolution_x,s.render.resolution_y=size
    s.render.film_transparent=transparent
    s.render.image_settings.file_format='PNG'
    s.render.image_settings.color_mode='RGBA'
    s.render.filepath=str(path)
    s.view_settings.look='AgX - Medium High Contrast'
    return cam

def floor_plane():
    bpy.ops.mesh.primitive_plane_add(size=500,location=(0,0,-.012))
    plane=bpy.context.object
    mat=bpy.data.materials.new('Floor')
    mat.diffuse_color=(.062,.052,.047,1)
    plane.data.materials.append(mat)

if __name__=='__main__':
    base=Path(__file__).resolve().parents[2]/'art'/'blender'
    folder=Path(sys.argv[1]).resolve()
    load(base,['company','equipment'])
    reference(folder/'harness.dat')
    outfits=fittings(folder)
    for i,(body,role) in enumerate([(0,0),(0,1),(1,0)]):
        for ob in dressed(outfits,body,role):
            ob.matrix_world=Matrix.Translation(((i-1)*1.166,0,0))@Matrix.Rotation([.17,-.04,-.27][i],4,'Z')@ob.matrix_world
    floor_plane()
    prepare((0,0,.878),(-.173,-1,.38),3.97,(1336,866),folder/'tailor.png',28)
    bpy.ops.render.render(write_still=True)
    prepare((-1.166,0,1.489),(.47,-1,.092),.818,(842,691),folder/'detail.png',32)
    bpy.ops.render.render(write_still=True)
