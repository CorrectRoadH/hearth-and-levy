"""Build and render the Hearth & Levy shield with BlenderCLI.

    blender.exe game/tools/art/crest.py --output game/art
    blender.exe game/tools/art/crest.py --output build/art --source game/art/blender/crest.blend

The editable scene uses procedural finishes and local geometry. Each icon
size is a fresh orthographic Cycles render, including the transparent edge.
"""
import argparse
import math
from pathlib import Path
import struct
import sys
import tempfile

import bpy
import numpy as np
from mathutils import Vector, geometry


SIZES = (16, 24, 32, 48, 64, 128, 256)


def link(name, data, collection):
    obj = bpy.data.objects.new(name, data)
    collection.objects.link(obj)
    return obj


def material(name, colour, metal, rough, grain=0, coat=0, glow=None):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*colour, 1)
    if not mat.node_tree:
        mat.use_nodes = True
    graph = mat.node_tree
    shader = graph.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*colour, 1)
    shader.inputs["Metallic"].default_value = metal
    shader.inputs["Roughness"].default_value = rough
    shader.inputs["Coat Weight"].default_value = coat
    shader.inputs["Coat Roughness"].default_value = .16
    if glow:
        shader.inputs["Emission Color"].default_value = (*glow[0], 1)
        shader.inputs["Emission Strength"].default_value = glow[1]
    if grain:
        noise = graph.nodes.new("ShaderNodeTexNoise")
        noise.location = (-660, 65)
        noise.inputs["Scale"].default_value = grain
        noise.inputs["Detail"].default_value = 2.5
        finish = graph.nodes.new("ShaderNodeBump")
        finish.location = (-390, 65)
        finish.inputs["Strength"].default_value = .201
        finish.inputs["Distance"].default_value = .0050
        graph.links.new(noise.outputs["Fac"], finish.inputs["Height"])
        graph.links.new(finish.outputs["Normal"], shader.inputs["Normal"])
    if metal > .8 or coat > .2:
        # The raised faces reflect in a shallow arc, like the shield below.
        point = graph.nodes.new("ShaderNodeNewGeometry")
        point.location = (-680, -260)
        distance = graph.nodes.new("ShaderNodeVectorMath")
        distance.operation = 'DOT_PRODUCT'
        distance.location = (-420, -260)
        for socket in distance.inputs[:2]:
            graph.links.new(point.outputs['Position'], socket)
        curve = graph.nodes.new("ShaderNodeBump")
        curve.invert = True
        curve.location = (-130, -260)
        curve.inputs["Strength"].default_value = .9
        curve.inputs["Distance"].default_value = .18 if metal > .8 else .39
        if grain:
            graph.links.new(finish.outputs["Normal"], curve.inputs["Normal"])
        graph.links.new(distance.outputs['Value'], curve.inputs['Height'])
        graph.links.new(curve.outputs["Normal"], shader.inputs["Normal"])
    return mat


def mesh(group, name, vertices, faces, materials):
    data = bpy.data.meshes.new(name)
    data.from_pydata(vertices, [], faces)
    for mat in materials:
        data.materials.append(mat)
    data.update()
    return link(name, data, group)


def positive(points):
    area = sum(x * v - y * u for (x, y), (u, v) in zip(points, points[1:] + points[:1]))
    return points if area > 0 else points[::-1]


def roll(obj, radius):
    if radius:
        bevel = obj.modifiers.new("Rolled edge", "BEVEL")
        bevel.width = radius
        bevel.segments = 5
        bevel.limit_method = 'ANGLE'
        bevel.angle_limit = .38
        bevel.harden_normals = True
        normal = obj.modifiers.new("Face normals", "WEIGHTED_NORMAL")
        normal.keep_sharp = True


def relief(group, name, points, back, top, mat, bevel=0):
    points = positive(points)
    vertices = [(x, y, z) for z in (back, top) for x, y in points]
    n = len(points)
    faces = [tuple(range(n - 1, -1, -1)), tuple(range(n, n * 2))]
    for i in range(n):
        j = (i + 1) % n
        faces.append((i, j, n + j, n + i))
    obj = mesh(group, name, vertices, faces, [mat])
    roll(obj, bevel)
    return obj


def curve(start, *segments, steps=14):
    points = [start]
    for a, b, end in segments:
        x, y = points[-1]
        for i in range(1, steps + 1):
            t = i / steps
            d = 1 - t
            points.append((d**3 * x + 3*d*d*t * a[0] + 3*d*t*t * b[0] + t**3 * end[0],
                           d**3 * y + 3*d*d*t * a[1] + 3*d*t*t * b[1] + t**3 * end[1]))
    return points


def shield(group, bronze, gold, edge, line, enamel):
    # Mirror the hand-drawn half profile. A series of concentric contours
    # gives the forged lip, recessed channel and lenticular enamel one skin.
    half = curve((0, .966),
                 ((.278, .823), (.547, .820), (.827, .823)),
                 ((.881, .824), (.906, .797), (.904, .734)),
                 ((.893, .428), (.881, .221), (.860, .057)),
                 ((.804, -.406), (.513, -.731), (.041, -.956)),
                 ((.022, -.966), (.010, -.971), (0, -.971)), steps=20)
    profile = positive(half + [(-x, y) for x, y in half[-2:0:-1]])
    bands = [
        (.953, -.122, bronze), (.989, -.101, bronze), (1, -.066, bronze),
        (1, .003, bronze), (.994, .038, gold), (.981, .060, gold),
        (.972, .068, edge), (.961, .070, gold), (.925, .068, gold),
        (.916, .059, gold), (.913, .054, bronze), (.905, .055, bronze),
        (.899, .063, edge), (.892, .063, gold), (.883, .053, bronze),
        (.881, .037, line), (.864, .030, line), (.852, .032, enamel),
        (.824, .037, enamel), (.75, .040, enamel), (.60, .045, enamel),
        (.42, .049, enamel), (.23, .052, enamel), (.09, .053, enamel)]
    n = len(profile)
    vertices, faces, surfaces = [], [], []
    for i, (scale, z, mat) in enumerate(bands):
        vertices.extend((scale*x, scale*y, z) for x, y in profile)
        if i:
            for j in range(n):
                a, b = (i-1)*n + j, (i-1)*n + (j+1) % n
                faces.append((a, b, b+n, a+n))
                surfaces.append(mat)
    faces.extend([tuple(range(n-1, -1, -1)), tuple(range(len(vertices)-n, len(vertices)))])
    surfaces.extend([bronze, enamel])
    palette = [bronze, gold, edge, line, enamel]
    plate = mesh(group, "Shield • fired peacock enamel", vertices, faces, palette)
    for face, mat in zip(plate.data.polygons, surfaces):
        face.material_index = palette.index(mat)
        face.use_smooth = True


def round_top(x, spring, width, bottom):
    radius = width / 2
    return [(x+radius, bottom)] + [
        (x+radius*math.cos(a*math.pi/20), spring+radius*math.sin(a*math.pi/20))
        for a in range(21)] + [(x-radius, bottom)]


def miniature(obj, size, outline):
    # Widen the openings and space the merlons on whole pixels where the
    # original casting would collapse into a smudge. These are edit-friendly
    # relative shape keys on the same extrusions, ahead of the live booleans.
    if not obj.data.shape_keys:
        obj.shape_key_add(name="Basis")
    key = obj.shape_key_add(name=f"{size}px", from_mix=False)
    ring = positive(outline)
    for vertex, (x, y) in zip(key.data, ring + ring):
        vertex.co.xy = (x, y)


def keep(group, cutters, details, gold, wall, lip, bronze):
    def pierce(obj, name, window):
        cutter = relief(cutters, name, window, -.12, .25, bronze)
        cutter.hide_render = True
        cutter.display_type = 'WIRE'
        cutter.hide_set(True)
        opening = obj.modifiers.new("Arrow slit", "BOOLEAN")
        opening.operation = 'DIFFERENCE'
        opening.solver = 'EXACT'
        opening.object = cutter
        roll(obj, .018)
        return cutter

    # The arched entrance is cut into the silhouette, open at the foot.
    arch = round_top(0, -.142, .475, -.484)
    right = [(.358, -.401), (.358, .116), (.252, .184),
             (.252, .406), (.286, .444), (.286, .669), (.171, .669),
             (.171, .548), (.061, .548), (.061, .669)]
    outline = arch + [(-x, y) for x, y in right] + right[::-1]
    body = relief(group, "Keep • vaulted hearth", outline, .025, .164, gold)
    centre = pierce(body, "Keep • lancet", round_top(0, .339, .088, .231))
    # Positions of the inner and outer merlons, height of the embrasures.
    for size, a, b, c, top, notch, slit in [
            (16, .108, .234, .355, .661, .498, .197),
            (24, .084, .168, .265, .678, .510, .148),
            (32, .065, .188, .268, .693, .510, .119)]:
        rampart = right[:4] + [(c, .444), (c, top), (b, top),
                                (b, notch), (a, notch), (a, top)]
        miniature(body, size, arch + [(-x, y) for x, y in rampart] + rampart[::-1])
        miniature(centre, size, round_top(0, .326, slit, .216))
    for sign in (-1, 1):
        label = "West" if sign < 0 else "East"
        def mirror(points):
            return [(sign*x, y) for x, y in points]
        tower = [(.301, -.423), (.498, -.290), (.628, -.157),
                 (.628, .145), (.678, .199), (.678, .434),
                 (.568, .434), (.568, .310), (.447, .310),
                 (.447, .434), (.337, .434), (.337, .199),
                 (.301, .126)]
        side = relief(group, label+" tower", mirror(tower), .024, .129, wall)
        slit = pierce(side, label+" tower • lancet", round_top(sign*.487, .048, .073, -.126))
        for size, a, b, c, d, top, notch, x, w in [
                (16, .387, .493, .621, .738, .505, .272, .56, .14),
                (24, .338, .429, .588, .680, .427, .262, .47, .096),
                (32, .316, .448, .564, .689, .445, .316, .48, .076)]:
            crown = tower[:4] + [(d, .199), (d, top), (c, top), (c, notch), (b, notch),
                                 (b, top), (a, top), (a, .199), tower[-1]]
            miniature(side, size, mirror(crown))
            miniature(slit, size, round_top(sign*x, .059, w, -.131))
        relief(details, label+" parapet",
               mirror([(.323, .179), (.659, .179), (.687, .220),
                       (.687, .244), (.323, .244)]), .103, .154, lip, .010)
        relief(details, label+" jamb",
               mirror([(.236, -.485), (.299, -.442), (.299, -.146), (.236, -.146)]),
               .144, .189, lip, .006)
    relief(details, "Keep • cornice", [(-.256, .406), (.256, .406), (.291, .443),
                                       (.291, .468), (-.291, .468), (-.291, .443)],
           .132, .189, lip, .011)
    for i in range(7):
        # Raked voussoirs, with one heavier projecting keystone.
        def arc(rad, reverse):
            values = range(8, -1, -1) if reverse else range(9)
            angles = [(i + .020 + .96*j/8) * math.pi/7 for j in values]
            return [(rad*math.cos(a), -.142+rad*math.sin(a)) for a in angles]
        wedge = arc(.337 if i == 3 else .301, False) + arc(.231, True)
        relief(details, "Arch • keystone" if i == 3 else f"Arch • voussoir {i+1}", wedge,
               .147, .203 if i == 3 else .189, lip, .007)


def cabochon(group, name, outline, z, height, mat):
    # Round the fire like poured glass. Constrained triangulation preserves
    # the points and re-entrant curls where a constant radius bevel pinches.
    outline = positive(outline)
    step = .005
    x, y = np.asarray(outline).T
    xx, yy = np.meshgrid(np.arange(x.min(), x.max(), step), np.arange(y.min(), y.max(), step))
    xx[1::2] += step * .5
    inside = np.zeros_like(xx, bool)
    nearest = np.full_like(xx, np.inf)
    for (a, b), (c, d) in zip(outline, outline[1:] + outline[:1]):
        dx, dy = c-a, d-b
        if dy:
            inside ^= ((b > yy) != (d > yy)) & (xx < dx * (yy-b) / dy + a)
        t = np.clip(((xx-a)*dx + (yy-b)*dy) / (dx*dx + dy*dy), 0., 1.)
        nearest = np.minimum(nearest, (xx-a-t*dx)**2 + (yy-b-t*dy)**2)
    inside &= nearest > (.7 * step)**2
    thick = height * (1 - np.exp(-np.sqrt(nearest[inside]) / height))**.54
    n = len(outline)
    points = outline + list(zip(xx[inside], yy[inside]))
    verts = [(a, b, z) for a, b in outline]
    verts += list(zip(xx[inside], yy[inside], z + thick))
    cdt = geometry.delaunay_2d_cdt([Vector(p) for p in points], [], [range(n)], 1, 1e-7)
    origin = [ids[0] for ids in cdt[3]]
    faces = [tuple(origin[i] for i in face) for face in cdt[2]]
    start = len(verts)
    verts.extend((a, b, z - .043) for a, b in outline)
    for i in range(n):
        j = (i+1) % n
        faces.append((i, start+i, start+j, j))
    faces.append(tuple(range(start+n-1, start-1, -1)))
    obj = mesh(group, name, verts, faces, [mat])
    for face in obj.data.polygons:
        face.use_smooth = len(face.vertices) == 3


def ornaments(group, gold, edge):
    def diamond(name, x, y, w, h, z):
        corners = [(x+w, y, z), (x, y+h, z), (x-w, y, z), (x, y-h, z)]
        obj = mesh(group, name, corners + [(x, y, z+w*.65), (x, y, z-w*1.5)],
                   [(i, (i+1)%4, 4) for i in range(4)] + [((i+1)%4, i, 5) for i in range(4)], [edge])
        roll(obj, .003)

    def kernel(x0, y0, x1, y1, radius):
        # Fold opposite faces toward the middle rib of each grain.
        angle = math.atan2(y1-y0, x1-x0)
        dx, dy = -math.sin(angle), math.cos(angle)
        vertices = [(x0, y0, .070)]
        faces = []
        n, rows = 12, 9
        for i in range(1, rows):
            t = i / rows
            r = radius * math.sin(math.pi*t)**.81
            for j in range(n):
                a = 2*math.pi*j/n
                w = math.cos(a)*r
                z = math.sin(a)*r * (.79 if j != 3 else .50)
                vertices.append((x0+(x1-x0)*t+dx*w, y0+(y1-y0)*t+dy*w, .061+z))
        vertices.append((x1, y1, .052))
        for j in range(n):
            a, b = 1+j, 1+(j+1)%n
            faces.append((0, b, a))
            for _ in range(rows-2):
                faces.append((a, b, n+b, n+a))
                a, b = n+a, n+b
            faces.append((a, b, len(vertices)-1))
        grain = mesh(group, "Ear of wheat • grain", vertices, faces, [gold])
        for face in grain.data.polygons:
            face.use_smooth = True

    diamond("Lower finial", 0, -.712, .039, .067, .065)
    for sign in (-1, 1):
        diamond("Shoulder boss", sign*.498, .558, .038, .057, .060)
        def stem(t):
            return sign * (.031 + .381*t), -.696 + .150*t + .118*t*t
        line = [stem(i/16) for i in range(17)]
        relief(group, "Ear of wheat • stem",
               [(x, y-.009) for x,y in line] + [(x, y+.009) for x,y in line[::-1]],
               .035, .064, gold, .004)
        for i in range(4):
            t = .075 + i*.202
            x, y = stem(t)
            theta = math.atan2(.150+.236*t, .375)
            for s in (-1, 1):
                a = theta + s*.518
                length = .120 - i*.004
                kernel(x, y, x + sign*length*math.cos(a), y + length*math.sin(a), .019)
        x, y = stem(.835)
        kernel(x, y, x+sign*.090, y+.102, .020)


def hearth(group, ember, glow):
    fire = curve((-.053, .038),
                 ((.018, -.062), (.131, -.092), (.082, -.239)),
                 ((.128, -.225), (.150, -.188), (.143, -.155)),
                 ((.230, -.287), (.177, -.462), (.036, -.498)),
                 ((-.116, -.524), (-.218, -.365), (-.154, -.210)),
                 ((-.139, -.246), (-.121, -.262), (-.092, -.276)),
                 ((-.135, -.136), (-.005, -.095), (-.053, .038)))
    cabochon(group, "Hearth • vermilion glass", fire[:-1], .072, .046, ember)
    tongue = curve((.007, -.177),
                   ((.059, -.249), (.007, -.299), (.069, -.334)),
                   ((.121, -.426), (.040, -.474), (.001, -.480)),
                   ((-.105, -.456), (-.100, -.353), (-.055, -.296)),
                   ((-.059, -.338), (-.044, -.341), (-.026, -.361)),
                   ((-.037, -.291), (.019, -.263), (.007, -.177)))
    cabochon(group, "Hearth • amber core", tongue[:-1], .109, .022, glow)


def light(group, name, at, width, height, strength, colour):
    lamp = bpy.data.lights.new(name, 'AREA')
    lamp.shape = 'RECTANGLE'
    lamp.energy = strength
    lamp.color = colour
    lamp.size, lamp.size_y = width, height
    obj = link(name, lamp, group)
    obj.location = at
    obj.rotation_euler = (-Vector(at)).to_track_quat('-Z', 'Y').to_euler()


def create():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.name = "Hearth & Levy"
    def layer(name):
        group = bpy.data.collections.new(name)
        scene.collection.children.link(group)
        return group

    main = layer("Heraldry")
    fine = layer("Chased details")
    cuts = layer("Openings")
    studio = layer("Studio")
    bronze = material("Dark bronze", (.133, .045, .008), .80, .32)
    gilt = material("Hammered gold", (.764, .339, .045), .83, .309, 147)
    edge = material("Burnished gold", (1., .681, .214), .94, .19)
    wall = material("Tower gold", (.882, .361, .036), .88, .331, 118)
    keep_gold = material("Keep gold", (.938, .468, .053), .88, .302, 142)
    lip = material("Carved borders", (1., .578, .103), .90, .273, 82)
    line = material("Niello", (.005, .009, .014), .69, .375)
    enamel = material("Peacock enamel", (.002, .031, .049), .10, .497, 50, .035)
    varnish = enamel.node_tree.nodes.get("Principled BSDF")
    varnish.inputs["Specular IOR Level"].default_value = .080
    flame = material("Vermilion", (.778, .109, .003), .26, .34, coat=.25,
                     glow=((1., .166, .0008), .36))
    core = material("Amber", (1., .499, .012), .31, .245, coat=.29,
                    glow=((1., .451, .023), 1.07))
    shield(main, bronze, gilt, edge, line, enamel)
    keep(main, cuts, fine, keep_gold, wall, lip, bronze)
    hearth(main, flame, core)
    ornaments(fine, gilt, edge)
    camera = bpy.data.cameras.new("Orthographic portrait")
    camera.type = 'ORTHO'
    camera.ortho_scale = 2.036
    scene.camera = link(camera.name, camera, studio)
    scene.camera.location = (0, 0, 5.)
    scene.world = bpy.data.worlds.new("Ambient")
    scene.world.color = (.251, .276, .327)
    light(studio, "Linen softbox", (-1.77, 2.65, 4.1), 3.05, 5.1, 143, (1., .935, .758))
    light(studio, "Silver fill", (3.14, -.9, 4.5), 4.20, 2.50, 89, (.792, .907, 1.))
    light(studio, "Top glint", (-2., 2.65, 1.1), .35, 3.1, 112, (1., .915, .720))
    light(studio, "Lower glint", (2.1, -3.2, 1.8), .55, 2.7, 98, (1., .742, .402))
    light(studio, "Gold bounce", (-1.87, -2.25, 4.5), 3.35, 2.64, 61, (1., .824, .641))
    light(studio, "Miniature fill", (.12, .18, 4.5), 5.4, 5.4, 72, (1., .946, .787))
    bpy.data.objects["Miniature fill"].hide_render = True
    scene.view_settings.view_transform = 'Khronos PBR Neutral'
    return scene


def configure(scene, size, samples):
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = samples
    scene.cycles.max_bounces = 4
    scene.cycles.use_denoising = size >= 128
    scene.cycles.seed = 491
    scene.cycles.use_adaptive_sampling = False
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = scene.render.resolution_y = size
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGBA'
    scene.render.image_settings.color_depth = '8'
    scene.render.filepath = "//../brand/crest.png"
    # Blender embeds the file path and time in PNG metadata by default.
    for setting in dir(scene.render):
        if setting.startswith("use_stamp"):
            setattr(scene.render, setting, False)
    scene.cycles.filter_width = .79 if size <= 32 else 1.18 if size <= 64 else 1.5
    for shape in bpy.data.shape_keys:
        for key in shape.key_blocks:
            if key.name in {"16px", "24px", "32px"}:
                key.value = float(key.name == f"{size}px")
    fill = bpy.data.objects.get("Miniature fill")
    if fill:
        fill.hide_render = size > 48


def icon(path, images):
    # PNG-compressed ICO directory. A zero dimension encodes 256 pixels.
    offset = 6 + 16 * len(images)
    data = bytearray(struct.pack("<HHH", 0, 1, len(images)))
    for size, payload in images:
        if payload[:8] != b"\x89PNG\r\n\x1a\n" or struct.unpack_from(">IIBB", payload, 16) != (size, size, 8, 6):
            raise ValueError(f"Unexpected image format for {size}px")
        data.extend(struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(payload), offset))
        offset += len(payload)
    path.write_bytes(data + b"".join(payload for _, payload in images))


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--output", required=True, type=Path)
    args.add_argument("--source", type=Path)
    args.add_argument("--size", type=int, default=768)
    args.add_argument("--samples", type=int, default=72)
    args.add_argument("--draft", action="store_true", help="Render only the large PNG for a lighting review")
    options = args.parse_args(sys.argv[1:])
    if options.size < 64 or options.samples < 1:
        args.error("Use a portrait of at least 64 pixels with positive sample count")
    output = options.output.resolve()
    brand = output / "brand"
    blend = output / "blender" / "crest.blend"
    brand.mkdir(parents=True, exist_ok=True)
    blend.parent.mkdir(parents=True, exist_ok=True)
    if options.source:
        bpy.ops.wm.open_mainfile(filepath=str(options.source.resolve()), load_ui=False, use_scripts=False)
        scene = bpy.context.scene
    else:
        scene = create()
    if not scene.camera or bpy.data.libraries or any(
            i.source in {'FILE', 'SEQUENCE', 'MOVIE', 'TILED'} and not i.packed_file for i in bpy.data.images):
        raise ValueError("Use a local scene with a camera and embedded materials")
    configure(scene, options.size, options.samples)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.preferences.filepaths.file_preview_type = 'NONE'
    if not options.source or options.source.resolve() != blend:
        bpy.ops.wm.save_as_mainfile(filepath=str(blend), compress=True, relative_remap=False)
    scene.render.threads_mode = 'FIXED'
    scene.render.threads = 2
    scene.render.filepath = str(brand / "crest.png")
    bpy.ops.render.render(write_still=True)
    if options.draft:
        return
    images = []
    with tempfile.TemporaryDirectory(dir=brand) as staging:
        for size in SIZES:
            configure(scene, size, max(112, options.samples))
            fine = bpy.data.collections.get("Chased details")
            if fine:
                fine.hide_render = size < 48
            scene.render.filepath = str(Path(staging) / f"{size}.png")
            bpy.ops.render.render(write_still=True)
            images.append((size, Path(scene.render.filepath).read_bytes()))
    icon(brand / "crest.ico", images)
    print("Wrote Hearth & Levy crest", brand)


if __name__ == "__main__":
    main()
