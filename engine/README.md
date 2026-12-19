# Native engine

This folder builds the standalone `iso` library. The [public C header](include/iso/iso.h) describes world setup, plant registration, animation, instanced crowd meshes, hardware paths, overlay drawing and frame readback.

```powershell
cmake -S engine -B build-engine
cmake --build build-engine --config Release --parallel 8
```

CMake compiles the Slang shaders into the library. The renderer consumes mesh data through the C interface and has no dependency on the game or TreeGen. The host program supplies the world, camera, plant recipes, models, transforms and commands. A unique nonzero geometry revision lets the renderer retain immutable geometry between frames.

## Perspective and moving surfaces

Pass a world-space eye, yaw, pitch and vertical field of view through `iso_frame.perspective`. Angles are in radians. Yaw starts along +Z and turns towards +X. Leave the pointer null for the overhead renderer. Perspective requires `hardware_rays` and an articulated crowd with positive `path_samples`. Set `ISO_ENGINE_PERSPECTIVE_PLANTS` at creation to include small plants in the perspective acceleration structures.

The optional visibility arrays provide a mask per instance and independent piece. Ordinary objects use `ISO_PRIMARY | ISO_INDIRECT`. An object marked only `ISO_INDIRECT` contributes to world lighting while staying invisible to the lens. Use `ISO_PRIMARY | ISO_FOREGROUND` for geometry that receives light from the scene and its own foreground group. This lets an alternate camera rig cast shadows on itself without receiving the shadow of another representation of the same object.

For a changing foreground surface, supply `iso_deformed_mesh` with world-space positions and normals, an index per vertex into the immutable material library, and local triangle indices. Keep those arrays alive until `iso_render` returns. Each buffered frame reuses its own allocation. Rest coordinates keep procedural finishes attached to the surface. Perspective traces primary rays, direct visibility and indirect light. At up to four primary samples per pixel it takes extra bounce samples for smooth foreground materials. Set `debug_view` to 6 for inverse depth.

Use `iso_frame.lamps` for up to `ISO_MAX_LAMPS` local lights in linear RGB. Set the radius to cover each luminous housing. The caller chooses visible lights. Use `ISO_INIT(iso_frame)` to initialize unused fields.

The optional hardware tests check low-sample lighting against a reference, motion, perspective, foreground occlusion, deformation and local light visibility.

```powershell
cmake -S engine -B build-engine -DISO_PATH_TESTS=ON
cmake --build build-engine --config Release --parallel 8
ctest --test-dir build-engine -C Release --output-on-failure
.\build-engine\bin\Release\test_iso_paths.exe --validate
```

The source derives from [iso-native](https://github.com/SamG-Coder/iso-native/tree/5df43f7b8c40604b5d391e4002b2db947dba76bf). See the [project licence](../LICENSE).
