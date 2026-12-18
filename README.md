# iso-battle

A native isometric RTS in development for Windows. The game, Vulkan renderer and native TreeGen library build together from one checkout. Each library also builds independently.

![Original battle fighters](docs/fighters.png)

## Character checkpoint

The playable executable at this checkpoint is the large battle sandbox. The command system, strategy simulation, AI, economy and network session run in tests. The interactive RTS interface and new settlement art are still in development. The original combat models now share their rig with the [character system](game/src/people).

| Folder | Responsibility |
| --- | --- |
| [game](game) | Units, combat, animation, RTS rules, multiplayer, field generation and controls |
| [engine](engine) | General Vulkan renderer, path tracing, animation support and public C API |
| [treegen](treegen) | Deterministic native plant, terrain material and rock generation |

Read the [project goal](GOAL.md), [art and engineering style](STYLE.md) and [working agreement](.agent).

## Build and run

Use 64-bit Windows, a C++23 compiler supporting AVX2, CMake 3.28 or newer, the Vulkan SDK with Slang and a compatible graphics driver. The following commands use a Visual Studio multi-configuration generator.

```powershell
git clone https://github.com/SamG-Coder/iso-battle.git
Set-Location iso-battle
cmake -S . -B build
cmake --build build --config Release --parallel 8
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\battle.exe
```

Keep `iso.dll` and `treegen.dll` beside the executable. No external asset checkout or submodule is required.

```powershell
cmake -S engine -B build-engine
cmake --build build-engine --config Release --parallel 8
cmake -S treegen -B build-treegen -DTREEGEN_TESTS=OFF -DTREEGEN_SAMPLES=OFF
cmake --build build-treegen --config Release --parallel 8
```

## Sandbox

The default battle starts with 4,096 soldiers. Press Space to pause. The simulation resolves all contacts on a fixed 60 Hz tick. The close model has articulated plates, several helmet styles, shields, weapon grips, mail, mantles and scabbards. The path tracer renders blood, wound marks and detached limbs. Hardware rays default to two samples per pixel. Use `--spp 0` for the raster crowd fallback.

| Input | Action |
| --- | --- |
| Click or drag | Select soldiers. Shift extends the selection. |
| 1 through 4 | Select a wing or the entire army |
| Right click | March to a point and hold formation |
| F, then click | Fight on the way to a point and charge |
| C or H | Charge or hold |
| Space, minus and plus | Pause or change speed |
| WASD or arrows, wheel, Q and E | Pan, zoom and rotate |
| Home or map click | Frame the armies or move the camera |
| Tab or F11 | Toggle the HUD or fullscreen |
| R | Restart |
| F1 through F6 | Start battles from 256 to 24,576 soldiers |
| Escape | Cancel, clear selection or exit |

Run the hidden-window input check and a reproducible offscreen stress test with these commands.

```powershell
.\build\bin\Release\battle.exe --smoke --validate --size 1280 720
.\build\bin\Release\battle.exe --size 2560 1440 --each 12288 --heading 0 --zoom 118 --pan --spp 2 --bench 300
```

## Character inspection

The Wardrobe is a development tool. The regular executable still opens the battle sandbox. Run these commands from the repository after building.

~~~powershell
.\build\bin\Release\battle.exe --screen wardrobe --outfit 1
.\build\bin\Release\battle.exe --screen company
.\build\bin\Release\battle.exe --screen harvest
.\build\bin\Release\battle.exe --screen clash
~~~

Select a preset in the Wardrobe and use the side panel to change clothing or equipment. M, F and B show the male model, female model or both. Space plays the action. Arrow keys turn the models, the mouse wheel zooms, Tab hides the controls and Escape exits.

The [BlenderCLI generators](game/tools/art) produce the editable scenes and runtime packs in [game/art](game/art). Run BlenderCLI with the script 'tools/art/bake.py' from the game directory to rebuild the packs. Source patterns and work motions were adapted from [iso-rpg-engine](https://github.com/SamG-Coder/iso-rpg-engine/tree/743186211d790fc2001bc1cb4b59348cf4197988), with the [MIT licence](game/tools/art/people/fitting/LICENSE) retained.

## Motion review

Launch the live C++ player directly to inspect any clip on the two original rigs. A paused seek evaluates the same foot placement, equipment and pose as the offline export.

~~~powershell
.\build\bin\Release\battle.exe --screen motion --clip cut-right
.\build\bin\Release\battle.exe --screen motion --clip bow --time 0.8 --paused
~~~

Use `--clip fall`, `--clip fall-forward` or `--clip fall-side` to compare how the same soldier loses balance after different hits. Use Up and Down to switch clips, B for bow, C for sword and H to jump to the contact or release frame. Space toggles playback. Left and Right step by 1/60 second, S changes speed, D toggles depth, and Q and E rotate the camera. Drag the timeline to scrub, scroll to zoom and press Tab to hide the controls.

Render the live character rigs at 60 Hz, including colour and camera depth. The example uses a local build directory with at least 10 GB free for uncompressed frames. Python needs NumPy and Pillow, and FFmpeg must be on PATH.

~~~powershell
.\build\bin\Release\battle.exe --screen wardrobe --size 640 360 --spp 6 --review .\build\motion
.\build\bin\Release\test_catalogue.exe | Set-Content .\build\motion\catalogue.csv -Encoding utf8
python .\game\tools\animation_review.py .\build\motion --clean --metrics .\build\motion\catalogue.csv
Start-Process .\build\motion\index.html
~~~

The page has silent 60 fps playback, frame stepping, speed controls, 60 selectable samples per sheet, a depth sheet and a heat map of depth changes. The male rig faces forward and the female rig faces sideways in the same capture. Both use the gameplay pose solver. A short attack returns to guard for the rest of the second. The viewer skips frames evenly on longer clips to fit the sheet. Full playback retains every frame.

To check the rig without a GPU export, run `test_catalogue.exe`. It samples all clips on both bodies and checks for lost foot contact, stretched or inverted limbs, sudden changes and drift after landing. The CSV records the largest one-frame displacement and rotation among joints 0 through 14. Frame numbers in the file start at zero. Click a measurement in the viewer to inspect it. Use `--review-falls` in place of `--review` with an existing export to update just the fall clips.

The heat map uses a scale per clip. It shows motion and changing occlusion, including terrain at the feet. Use the joint data to distinguish foot sliding from a change in how much of the boot is visible. CSV positions use metres in the capture scene, with Y up and the camera following travel. Body 0 is male and 1 is female. Joint numbers 0 through 14 follow the shared rig. Review marker 23 tracks the tool edge, weapon point or bow grip and falls back to the right hand when unequipped. The converter's optional `--clean` removes a clip's intermediate RGBA file after a successful encode.

## Town systems

The town is currently a host-side C++ module under [game/src/town](game/src/town), exercised through the session API. The graphical town and lobby are still in development. The interactive game opens the battle sandbox by default.

* `Session::start()` founds a town. Eight adults in four households build their hall and homes. The host runs time, visibility, construction, job choices, travel, meals, wages, trade, birth and maturation. Town days take 120 seconds. Children are tracked in household ledgers and mature after three days. Additional families can form as adults move out.
* `Project` funds a site. `Pledge` changes pay for a role. `Assign` and `Release` set or clear a resident's occupation. Direct field orders temporarily suspend autonomous work. Demand for safety increases after an attack. Mining near a depot supplies a staffed forge. Residents take a kit and train in a barracks or range to become guards or archers.
* Guests submit orders to their host over TCP. The host validates ownership, then sends private household accounts, visible objects, fog and combat events. `Session::start(false)` selects the earlier skirmish rules and replay saves. Town saves are still in development.

## Sources and licence

[MIT](LICENSE). The engine and game landscape helpers derive from [iso-native at 5df43f7](https://github.com/SamG-Coder/iso-native/tree/5df43f7b8c40604b5d391e4002b2db947dba76bf) with the crowd, ray tracing, vegetation update and overlay changes included here. The armoured fighters are generated in [game/src/people/armour.cpp](game/src/people/armour.cpp) and [game/src/people/harness.inl](game/src/people/harness.inl).

[TreeGen](treegen) is a source snapshot of [treegen-native at f7b595a](https://github.com/SamG-Coder/treegen-native/tree/f7b595af7b1575b7dd7fb67f33c2697b9152f6f3). Its [MIT licence](treegen/LICENSE) and the [engine licence](engine/LICENSE) are included.
