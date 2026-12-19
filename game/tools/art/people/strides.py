"""Retarget the original RPG locomotion clips onto the battle rig.

Usage: python tools/art/people/strides.py [--check]
Reads only the four 60 Hz animations. Coordinates are in metres, Y up, +Z
forward. Only the generated curves are used at runtime.
"""

import argparse
import json
from pathlib import Path
import struct
import hashlib

import numpy as np

ART = Path(__file__).resolve().parents[3] / 'art'
SOURCE = ART / 'motion/locomotion.glb'
CLIPS = ('walk', 'walk-female', 'run', 'run-female')

def rotations(quaternions):
    q = np.asarray(quaternions, dtype=float).reshape(-1, 4)
    x, y, z, w = (q / np.linalg.norm(q, axis=1, keepdims=True)).T
    return np.stack([1-2*(y*y+z*z), 2*(x*y-w*z), 2*(x*z+w*y),
                     2*(x*y+w*z), 1-2*(x*x+z*z), 2*(y*z-w*x),
                     2*(x*z-w*y), 2*(y*z+w*x), 1-2*(x*x+y*y)], axis=1).reshape(-1, 3, 3)


def angles(pose, base):
    r = pose[:, :3, :3] @ base[0, :3, :3].T
    return np.array([np.arctan2(r[:, 0, 2], r[:, 2, 2]), np.arcsin(-r[:, 1, 2]),
                     np.arctan2(r[:, 1, 0], r[:, 1, 1])]).T



def unpack(source):
    with source.open('rb') as stream:
        magic, version, _, length, chunk = struct.unpack('<4sIII4s', stream.read(20))
        assert (magic, version, chunk) == (b'glTF', 2, b'JSON')
        doc = json.loads(stream.read(length))
        length, chunk = struct.unpack('<I4s', stream.read(8))
        assert chunk == b'BIN\0'
        data = stream.read(length)
    return doc, data


def values(doc, data, index):
    a = doc['accessors'][index]
    v = doc['bufferViews'][a['bufferView']]
    assert a['componentType'] == 5126 and 'byteStride' not in v
    offset = v.get('byteOffset', 0) + a.get('byteOffset', 0)
    size = dict(SCALAR=1, VEC3=3, VEC4=4)[a['type']]
    return np.frombuffer(data, '<f4', size * a['count'], offset).reshape(-1, size)


def pose(rpg, name=None):
    doc, data = rpg
    nodes = [node.copy() for node in doc['nodes']]
    count = 1
    if name:
        clip = next(c for c in doc['animations'] if c['name'] == name)
        count = 61 if name.startswith('walk') else 41
        for channel in clip['channels']:
            sampler = clip['samplers'][channel['sampler']]
            times = values(doc, data, sampler['input'])[:, 0]
            keys = values(doc, data, sampler['output'])
            if len(times) == 2:
                assert np.allclose(keys[0], keys[1], atol=1e-5)
                keys = keys[0]
            else:
                assert np.allclose(times, np.arange(count) / 60)
            t = channel['target']
            nodes[t['node']][t['path']] = keys
    result = {}

    def visit(i, parent):
        n = nodes[i]
        transform = np.tile(np.eye(4), (count, 1, 1))
        transform[:, :3, 3] = n.get('translation', (0, 0, 0))
        rotation = rotations(n.get('rotation', (0, 0, 0, 1)))
        transform[:, :3, :3] = rotation * np.asarray(n.get('scale', [1] * 3)).reshape(-1, 1, 3)
        result[n['name']] = absolute = parent @ transform
        for child in n.get('children', ()):
            visit(child, absolute)

    visit(next(i for i, n in enumerate(nodes) if n['name'] == 'hips'), np.eye(4))
    return result


def extract(rpg, name):
    base, played = pose(rpg), pose(rpg, name)

    def position(key):
        return played[key][:-1, :3, 3]

    def turn(key):
        return angles(played[key], base[key])[:-1]

    # Hips relative to bind height. Joint positions for the left limb. The
    # right side of these authored cycles is reflected half a cycle later.
    for limb in ['foot', 'hand', 'forearm']:
        right = position(limb + '.R')
        other = np.roll(position(limb + '.L'), len(right) // 2, axis=0)
        assert np.allclose(other * [-1, 1, 1], right, atol=.0002)
    hips = position('hips') - base['hips'][0, :3, 3]
    columns = np.column_stack([hips[:, :2], turn('hips')[:, [0, 2]], turn('chest'),
                               position('foot.L'), turn('foot.L')[:, 1],
                               position('hand.L'), position('forearm.L')])
    packed = np.rint(columns * 10000)
    assert np.all(np.abs(packed) <= 32767)
    return packed.astype(np.int16)


def isolate_motion(source):
    """Refresh the four source actions from the original glTF, omitting meshes and skins."""
    model, raw = unpack(source)
    actions = [next(a for a in model['animations'] if a['name'] == name) for name in CLIPS]
    root = next(i for i, n in enumerate(model['nodes']) if n['name'] == 'hips')
    used = set()
    def branch(i):
        used.add(i)
        for child in model['nodes'][i].get('children', ()):
            branch(child)
    branch(root)
    indices = {n: i for i, n in enumerate(sorted(used))}
    nodes = [model['nodes'][i] for i in indices]
    for node in nodes:
        if 'children' in node:
            node['children'] = [indices[n] for n in node['children']]
    accessors, views, remapped = [], [], {}
    blob = bytearray()
    for action in actions:
        for c in action['channels']:
            target = c['target']
            target['node'] = indices[target['node']]
        for sampler in action['samplers']:
            for field in ('input', 'output'):
                key = sampler[field]
                if key not in remapped:
                    remapped[key] = len(accessors)
                    acc = dict(model['accessors'][key], bufferView=len(views))
                    src = model['bufferViews'][model['accessors'][key]['bufferView']]
                    start = src.get('byteOffset', 0)
                    views.append(dict(src, buffer=0, byteOffset=len(blob)))
                    blob.extend(raw[start:start + src['byteLength']])
                    accessors.append(acc)
                sampler[field] = remapped[key]
    doc = dict(asset={'version': '2.0', 'generator': 'Hearth & Levy motion source extract'},
               scenes=[{'nodes': [indices[root]]}], scene=0, nodes=nodes, animations=actions,
               accessors=accessors, bufferViews=views, buffers=[{'byteLength': len(blob)}])
    meta = json.dumps(doc, separators=(',', ':')).encode('utf-8')
    meta += b' ' * (-len(meta) % 4)
    blob.extend(bytes(-len(blob) % 4))
    source_bytes = (struct.pack('<4sIII4s', b'glTF', 2, 28 + len(meta) + len(blob), len(meta), b'JSON')
                    + meta + struct.pack('<I4s', len(blob), b'BIN\0') + blob)
    SOURCE.parent.mkdir(parents=True, exist_ok=True)
    SOURCE.write_bytes(source_bytes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    options = parser.add_mutually_exclusive_group()
    options.add_argument('--import-from', type=Path, help='Refresh locomotion.glb from the original human.glb')
    options.add_argument('--check', action='store_true', help='Fail if the checked-in keys have drifted')
    args = parser.parse_args()
    if args.import_from:
        isolate_motion(args.import_from)
    rpg = unpack(SOURCE)
    source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
    lines = ['// Generated by tools/art/people/strides.py from art/motion/locomotion.glb',
             '// SHA-256 ' + source_hash,
             '// Ten-thousandths of metres and radians. One sample per 60 Hz source frame.']
    for clip in CLIPS:
        var = clip.replace('-female', 'Female') + 'Keys'
        lines.append('constexpr Key ' + var + '[]{')
        for row in extract(rpg, clip):
            lines.append('  {' + ','.join(map(str, row)) + '},')
        lines.append('};')
    output = Path(__file__).resolve().parents[3] / 'src/people/stride_keys.inc'
    expected = ('\n'.join(lines) + '\n').encode('utf-8')
    if args.check:
        if output.read_bytes() != expected:
            raise SystemExit('Motion source changed. Re-run strides.py to regenerate the keys.')
    else:
        output.write_bytes(expected)
    print(f'{len(CLIPS)} motion clips verified from {SOURCE.name}')


if __name__ == '__main__':
    main()
