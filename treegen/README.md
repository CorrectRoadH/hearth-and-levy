# TreeGen, native

Grows trees, shrubs, flowers, ferns, crops, grasses, fungi, water plants and rocks: 1,536 species, each from a short
recipe. You get triangles with normals and colours, and painted pictures for bark and leaves. Nothing is scanned or
downloaded. The same recipe grows the same plant on every computer.

This is the C++ version of [ProcThreeTree](https://github.com/SamG-Coder/ProcThreeTree), for programs that have no
browser. It grows the same plants: the tests compare every corner and every texel with what the JavaScript version
makes. An English oak with all its leaves takes a tenth of a second on 16 threads, where JavaScript takes one and a
half.

It grows the world of [iso-native](https://github.com/SamG-Coder/iso-native), a path traced game engine on Vulkan.

## Use it

One header, [`treegen.h`](include/treegen/treegen.h), in plain C. Every language that can load a library can use it.

```c
tg_recipe* recipe;
tg_recipe_create("Silver Birch", &recipe);
tg_recipe_set_number(recipe, "height", 13);
tg_recipe_set_text(recipe, "habit", "old");

tg_plant* plant;
tg_grow(recipe, &plant);

tg_part leaves = TG_INIT(tg_part);
tg_plant_part(plant, 1, &leaves);  // positions, normals, colours, uvs, indices, pictures
```

[`samples/grow.c`](samples/grow.c) writes any plant as an `.obj` file, and [`samples/grow.py`](samples/grow.py) grows
plants from Python without any package.

## Build it

It needs CMake and a C++ 23 compiler, and nothing else.

```
cmake -S . -B build
cmake --build build --config Release
```

From another CMake project: `add_subdirectory(vendor/treegen)` and `target_link_libraries(my_game PRIVATE treegen)`.

## What is in here

| Folder | What lies there |
| --- | --- |
| `include/treegen` | The C interface |
| `src` | One folder for each family: `trees`, `plants` (flowers, ferns, crops, grasses), `nature`, `rocks`, `ground` |
| `src/data` | Tables of all species, written by `tools/tables.mjs` |
| `samples` | Small programs that use the library |
| `tests`, `tools` | The comparison with the JavaScript version, see [PORTING.md](PORTING.md) |

Not in here are the parts of TreeGen that belong to its editor: drawn branches, growth over years, seasons by date,
roots on a terrain, plants that grow on trees, shader graphs, and levels of detail.

MIT licence, like TreeGen itself.
