# Building the game art

The build reads [runtime](runtime), [fonts](fonts) and [lang](lang) directly. Neither BlenderCLI nor Python is needed to play or compile the game.

| Directory | Contents |
| --- | --- |
| [blender](blender) | Editable meshes, organised in collections at metre scale. `company` contains bodies and base clothing, `atelier` garments, `equipment` weapons and cargo, `grips` hands, and `settlement` buildings, animals and props. `crest` holds the shield, lights and camera. |
| [brand](brand) | The Cycles render and seven-size Windows icon. The Windows executable embeds the icon. The Linux menu entry uses the render. |
| [fonts](fonts) | The interface typefaces Source Sans Pro and Noto Serif with their licence, and the characters of Noto Sans SC and Noto Serif SC that the Chinese texts use. The game draws them itself, so text looks the same on every system. |
| [lang](lang) | The [translations](../../docs/development.md#translations). |
| [manifests](manifests) | Mesh names used by the C++ loader, bounds and triangle counts for each scene. |
| [motion](motion) | The four 60 Hz walk and run actions for the male and female rigs, without character meshes. |
| [runtime](runtime) | Five compressed model packs, the inventory atlas and the crest for the interface, written by [crest_pixels.py](../tools/art/crest_pixels.py). These, the fonts and the translations are the only art files copied beside the executable. |
| [Generators](../tools/art) | The construction scripts, palette, exporter and inventory renderer. |

## Rebuild or edit

Run from the repository root on Windows x64. Extract the [BlenderCLI package](https://github.com/SamG-Coder/BlenderCLI/releases) with its bundled modules and data. The recipes use its `bl_shape` tools, Blender hair tools, Cycles, NumPy and the Windows Compression API. The tested BlenderCLI source revision is [516734b](https://github.com/SamG-Coder/BlenderCLI/tree/516734bf359df9c585364862588faa529272064c).

```powershell
$cli = '.\BlenderCLI\blender.exe'
.\game\tools\rebuild-art.ps1 -BlenderCLI $cli -Output .\build-art
```

The script creates a fresh output folder, regenerates the five model scenes, reopens each one and verifies identical pack bytes. It also renders the inventory cells and rebuilds the [crest](../tools/art/crest.py) from a separate, self-contained Blender scene. Use `-FromScenes` to render an edited crest alongside the edited models. Small changes in Cycles pixels can occur between devices. Use a new output path for each run. Add `-Apply` to replace tracked art after validation.

To export hand-edited scenes, preserve existing mesh names, origins and metric scale. Materials carry the custom properties `iso_metal` and `iso_finish`. Export uses local mesh coordinates. Apply intended object rotations and scales in Blender. The collection display offsets do not move game pivots. Keep the generator in sync if a change should survive procedural regeneration.

```powershell
.\game\tools\rebuild-art.ps1 -BlenderCLI $cli -FromScenes -Output .\build-edits -Apply
cmake --build build --config Release --target battle
```

`-FromScenes` keeps the edited Blender files. The packer reads the names in the manifests and rejects missing meshes or unresolved external files. Add new named parts in a generator and in the game code that will use them.

## Motion and runtime geometry

With Python 3.10+ and NumPy installed, verify or regenerate the C++ keys from the bundled source.

```powershell
python game/tools/art/people/strides.py --check
python game/tools/art/people/strides.py
```

The animation source was extracted from [human.glb](https://github.com/SamG-Coder/iso-rpg-engine/blob/743186211d790fc2001bc1cb4b59348cf4197988/game/assets/hero/human.glb) at the RPG checkpoint. To update that extract from a compatible rig, pass `--import-from path\to\human.glb`. The original file is optional.

The equipment solver and [armoured fighter geometry](../src/people/armour.cpp) live in C++. Vegetation grows from [TreeGen](../../treegen) recipes. These parts are generated at runtime and have no additional Blender source files.
