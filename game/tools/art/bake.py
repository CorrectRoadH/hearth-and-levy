"""Usage: blender.exe tools/art/bake.py [output folder] [collection ...]"""
from pathlib import Path
import sys
import importlib
import random

import bpy
sys.path.insert(0,str(Path(__file__).resolve().parent))
bpy.ops.wm.read_factory_settings(use_empty=True)
from library import Workshop, ROOT

parts={'company':['people.model','people.clothing'],'equipment':['people.weapons','people.cargo'],
       'settlement':['settlement.homes','settlement.yard','settlement.estates','settlement.civic','settlement.designs','settlement.fields','settlement.livestock','settlement.markets','settlement.textiles','settlement.industry','settlement.defence','settlement.bridge','settlement.maritime','settlement.military','settlement.siege'], 'atelier':['people.atelier','people.cuts','people.menswear','people.workwear','people.protection'],
       'grips':['people.grasp']}
output=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else ROOT/'art'
for key in (sys.argv[2:] or parts):
    w=Workshop(output,key)
    for i,module in enumerate(parts[key]):
        random.seed(12813+i)
        importlib.import_module(module).make(w)
    # The finished hairstyles are ordinary meshes. Drop the temporary
    # Blender hair tools so an editable scene has no local library paths.
    for group in list(bpy.data.node_groups):
        if group.type == 'GEOMETRY' and not any(
                getattr(mod, 'node_group', None) == group for obj in w.pieces for mod in obj.modifiers):
            bpy.data.node_groups.remove(group, do_unlink=True)
    for library in list(bpy.data.libraries):
        if not library.users_id:
            bpy.data.libraries.remove(library)
    w.export()
    for ob in w.pieces:
        bpy.data.objects.remove(ob,do_unlink=True)
    for mesh in list(bpy.data.meshes):
        if not mesh.users:
            bpy.data.meshes.remove(mesh)
