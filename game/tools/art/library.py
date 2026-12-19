"""BlenderCLI workshop. Blender is Z up. In game coordinates Y is up and +Z is forward."""
from pathlib import Path
import ctypes
import json
import struct
import sys
import io

import bpy
import bl_shape
import numpy as np
from forms import Batch

ROOT=Path(__file__).resolve().parents[2]
VERTEX=np.dtype([('position','<f4',3),('normal','<i2',3),('material','<u2')])
assert VERTEX.itemsize==20

def buffer(items,field,size,dtype=np.float32):
    result=np.empty((len(items),size),dtype)
    items.foreach_get(field,result.ravel())
    return result

def game_axes(a):
    return np.column_stack((a[:,0],a[:,2],-a[:,1]))

def surface(ob,graph,palette):
    """Preserve hard edges, split normals, real material boundaries and the local pivot."""
    obj=ob.evaluated_get(graph)
    mesh=obj.data
    mesh.calc_loop_triangles()
    points=buffer(mesh.vertices,'co',3)
    corners=buffer(mesh.loops,'vertex_index',1,np.int32).ravel()
    normals=buffer(mesh.corner_normals,'vector',3)
    local=buffer(mesh.loop_triangles,'loops',3,np.int32)
    tri=points[corners[local]]
    area=np.linalg.norm(np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0]),axis=1)
    valid=area>1.e-10
    if not np.isfinite(tri).all() or not np.isfinite(normals).all():
        raise ValueError('Invalid position or normal in '+ob.name)
    by_slot=np.array([palette[m.original] for m in mesh.materials],np.uint16)
    slot=buffer(mesh.loop_triangles,'material_index',1,np.int32).ravel()[valid]
    ids=local[valid].ravel()
    vertices=np.empty(len(ids),VERTEX)
    vertices['position']=game_axes(points)[corners[ids]]
    vertices['normal']=np.rint(np.clip(game_axes(normals)[ids],-1,1)*32767).astype(np.int16)
    vertices['material']=np.repeat(by_slot[slot],3)
    # Sort compact bytes to merge only identical vertices. Retain original index order.
    _,first,inv=np.unique(vertices.view('V20'),return_index=True,return_inverse=True)
    return vertices[first],inv.astype('<u4').ravel(),int(np.count_nonzero(~valid))

def compress(raw):
    """The game uses Windows Compression API for bounded, single-call decoding."""
    cab=ctypes.WinDLL('cabinet',use_last_error=True)
    handle=ctypes.c_void_p()
    if not cab.CreateCompressor(4,None,ctypes.byref(handle)):raise ctypes.WinError(ctypes.get_last_error())
    try:
        size=ctypes.c_size_t()
        cab.Compress(handle,raw,ctypes.c_size_t(len(raw)),None,0,ctypes.byref(size))
        output=ctypes.create_string_buffer(size.value)
        if not cab.Compress(handle,raw,ctypes.c_size_t(len(raw)),output,ctypes.c_size_t(len(output)),ctypes.byref(size)):
            raise ctypes.WinError(ctypes.get_last_error())
        return output.raw[:size.value]
    finally:
        cab.CloseCompressor(handle)

class Workshop:
    def __init__(self,out,stem):
        self.out=Path(out)
        for folder in ('blender','manifests','runtime'):
            (self.out/folder).mkdir(exist_ok=True,parents=True)
        self.scene=bpy.context.scene
        self.scene.unit_settings.system='METRIC'
        self.pieces=[]
        self.stem=stem
        self.row=0
    def section(self,name):
        self.group=bpy.data.collections.new(name)
        self.scene.collection.children.link(self.group)
        self.row+=1
        self.x=0.
    def add(self,key,shape,bevel=0):
        if len(key.encode('ascii'))>=24 or any(ob.name==key for ob in self.pieces):
            raise ValueError('Duplicate or long key '+key)
        if isinstance(shape,Batch):
            if not shape.faces:raise ValueError('Empty model '+key)
            obj=shape.finish(key,(0,0,0),self.group,bevel)
        else:
            obj=shape
            for c in list(obj.users_collection):c.objects.unlink(obj)
            self.group.objects.link(obj)
            obj.name=key
        if obj.name!=key:raise ValueError('Unexpected name '+obj.name)
        if obj.data.validate(verbose=True):raise ValueError('Invalid topology in '+key)
        bound=np.array(obj.bound_box)
        lo=bound.min(axis=0)
        hi=bound.max(axis=0)
        obj.location=(self.x-lo[0],-13*self.row,-lo[2])
        self.x+=max(hi[0]-lo[0],.56)+1.12
        self.pieces.append(obj)
        return obj
    def export(self,save_scene=True):
        bpy.context.view_layer.update()
        preflight=bl_shape.command("shape","preflight",{})
        if preflight.get('risks'):
            raise RuntimeError(str(preflight))
        bpy.context.preferences.filepaths.save_version=0
        if save_scene:
            bpy.ops.wm.save_as_mainfile(filepath=str(self.out/'blender'/(self.stem+'.blend')),compress=True)
        graph=bpy.context.evaluated_depsgraph_get()
        # Order by first use so a single-scene build, a full build and
        # a re-export from an edited .blend use the same material slots.
        palette={}
        for ob in self.pieces:
            for m in ob.data.materials:
                if not m or 'iso_metal' not in m or 'iso_finish' not in m:
                    raise ValueError('Missing iso surface values on '+ob.name)
                palette.setdefault(m,len(palette))
        stream=io.BytesIO()
        stream.write(struct.pack('<II',len(palette),len(self.pieces)))
        for m in palette:
            stream.write(struct.pack('<fffffI',*m.diffuse_color[:3],m['iso_metal'],m.roughness,m['iso_finish']))
        manifest={}
        for ob in self.pieces:
            data,ids,removed=surface(ob,graph,palette)
            if not len(data) or not len(ids):raise ValueError('Invalid asset '+ob.name)
            manifest[ob.name]={'vertices':len(data),'triangles':len(ids)//3,'degenerate_filtered':removed,
                'dimensions':[round(x,4) for x in ob.dimensions]}
            stream.write(struct.pack('<24sII',ob.name.encode('ascii'),len(data),len(ids)))
            stream.write(data.tobytes())
            stream.write(ids.tobytes())
        raw=stream.getvalue()
        packed=compress(raw)
        prefix=self.out/'runtime'/self.stem
        tmp=prefix.with_suffix('.pack.tmp')
        tmp.write_bytes(struct.pack('<8sII',b'ISOPACK3',len(raw),len(packed))+packed)
        tmp.replace(prefix.with_suffix('.pack'))
        (self.out/'manifests'/(self.stem+'.json')).write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8',newline='\n')
        print(self.stem,len(manifest),'models',sum(a['triangles'] for a in manifest.values()),
              'triangles',len(packed),'bytes',flush=True)
