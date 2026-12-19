"""Build runtime packs from edited scenes without touching their generators."""
from pathlib import Path
import argparse
import json
import sys

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from library import Workshop, ROOT

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('output', type=Path, help='Art directory for the runtime and manifests subfolders')
parser.add_argument('scenes', type=Path, nargs='+', help='One or more .blend files')
parser.add_argument('--manifests', type=Path, default=ROOT / 'art' / 'manifests',
                    help='Ordered mesh contract for these scenes')
options = parser.parse_args()
for scene in options.scenes:
    scene = scene.resolve(strict=True)
    bpy.ops.wm.open_mainfile(filepath=str(scene), load_ui=False, use_scripts=False)
    if bpy.data.libraries or bpy.utils.blend_paths(absolute=True):
        raise ValueError(f'{scene.name} needs an external file. Pack it or remove the reference first.')
    collection = Workshop(options.output.resolve(), scene.stem)
    # The exported names are the contract with the native mesh loader.
    manifest = options.manifests / (scene.stem + '.json')
    names = json.loads(manifest.read_text(encoding='utf-8'))
    for key in names:
        ob = bpy.data.objects.get(key)
        if not ob or ob.type != 'MESH':
            raise ValueError(f'{scene.name} is missing the mesh {key}')
        collection.pieces.append(ob)
    collection.export(save_scene=False)
