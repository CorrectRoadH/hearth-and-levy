# Native engine

This folder builds the standalone `iso` library. The [public C header](include/iso/iso.h) describes world setup, plant registration, animation, instanced crowd meshes, hardware paths, overlay drawing and frame readback.

```powershell
cmake -S engine -B build-engine
cmake --build build-engine --config Release --parallel 8
```

CMake compiles the Slang shaders into the library. The renderer consumes mesh data through the C interface and has no dependency on the game or TreeGen. The host program supplies the world, camera, plant recipes, models, transforms and commands. A unique nonzero geometry revision lets the renderer retain immutable geometry between frames.

The source derives from [iso-native](https://github.com/SamG-Coder/iso-native/tree/5df43f7b8c40604b5d391e4002b2db947dba76bf). See the [MIT licence](LICENSE).
