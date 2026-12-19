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
       'settlement':['settlement.homes','settlement.yard','settlement.estates','settlement.civic','settlement.designs','settlement.fields','settlement.livestock','settlement.markets','settlement.textiles','settlement.industry','settlement.defence'], 'atelier':['people.atelier','people.cuts','people.menswear','people.workwear'],
       'grips':['people.grasp']}
output=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else ROOT/'art'
for key in (sys.argv[2:] or parts):
    w=Workshop(output,key)
    for i,module in enumerate(parts[key]):
        random.seed(12813+i)
        importlib.import_module(module).make(w)
    w.export()
    for ob in w.pieces:
        bpy.data.objects.remove(ob,do_unlink=True)
