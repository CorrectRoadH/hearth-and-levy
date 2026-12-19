# Building and testing Hearth & Levy

[Home](../README.md) · [Player guide](play.md) · [MCP](mcp.md) · [Art pipeline](../game/art/README.md) · [Animation](#motion-review)

## Build and run

Use 64-bit Windows, a C++23 compiler supporting AVX2, CMake 3.28 or newer, the Vulkan SDK with Slang and a compatible graphics driver. The following commands use a Visual Studio multi-configuration generator.

```powershell
git clone https://github.com/SamG-Coder/hearth-and-levy.git
Set-Location hearth-and-levy
cmake -S . -B build -A x64
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\HearthAndLevy.exe
```

Keep `iso.dll`, `treegen.dll` and the generated `art` directory beside the executable. CMake copies all five runtime packs and the item atlas from [game/art/runtime](../game/art/runtime). The default Windows build links its C++ runtime statically. No other game checkout, art tool or submodule is required.

To assemble a portable folder, a ZIP and its SHA-256 checksum, use a new output directory.

```powershell
.\game\tools\package.ps1 -Build .\build -Output .\build\portable
```

The build target for the Windows game is `battle`. Build it alone with `cmake --build build --config Release --target battle`. To work on a library independently, use its own source and build directory.

```powershell
cmake -S engine -B build-engine
cmake --build build-engine --config Release --parallel 4
cmake -S treegen -B build-treegen -DTREEGEN_TESTS=OFF -DTREEGEN_SAMPLES=OFF
cmake --build build-treegen --config Release --parallel 4
```

## Checking a match

For the hardware path tracing check, add `-DISO_PATH_TESTS=ON` when configuring CMake. It requires a suitable Vulkan GPU. The regular CTest run exercises the simulation and network rules without opening a game window.

To play a live test at four times normal speed or run the full two-process checks, use the following commands from the repository root.

```powershell
.\build\bin\Release\HearthAndLevy.exe --screen town --seed 2187 --map plains --rival barbarian --speed 4
.\game\tools\check-network.ps1 -Build .\build
```

The second command starts separate native processes for town goods, civic orders, melee, archery, shielding, death, two raid scenarios, a war and a settlement. Each test binds a host to an available loopback port. The script writes logs to a fresh folder in the build tree. A physical LAN test still needs two computers.

The Alpha also includes CTest scenarios for civilian weapons, household food petitions, siege equipment and the river economy. Run them from the repository root.

```powershell
ctest --test-dir build -C Release --output-on-failure -R '^(hand_arms|food_war|hunger_network|levy_raid|siege|estuary_network)$'
```

The hunger scenario uses player commands over loopback to withdraw producers and suspend imports. It checks a majority vote, an enforced veto, fresh consent, scouting, an actual demand and collection. The Estuary test starts one host and three guests, follows a crew and checks payment and physical delivery to a neighbouring town.

For long settlement tests, see the [layout and population checks](streets.md) and the [Frontier scenarios](frontier.md). The [game control server](mcp.md) can inspect the match through the same seat as the player. Use the [motion viewer](#motion-review) for gait and timing checks at their original rate.

## Sandbox

![Two opposing shield lines meeting in the separate battle sandbox](screens/battle-close.webp)


Run `HearthAndLevy.exe --each 2048` to start the sandbox with 4,096 soldiers. Press Space to pause. The simulation resolves all contacts on a fixed 60 Hz tick. The close model has articulated plates, several helmet styles, shields, weapon grips, mail, mantles and scabbards. The path tracer renders blood, wound marks and detached limbs. Hardware rays default to two samples per pixel. Use `--spp 0` for the raster crowd fallback.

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
.\build\bin\Release\HearthAndLevy.exe --smoke --validate --size 1280 720
.\build\bin\Release\HearthAndLevy.exe --size 2560 1440 --each 12288 --heading 0 --zoom 118 --pan --spp 2 --bench 300
```

## Character inspection

The Wardrobe is a development tool. The regular executable opens the multiplayer lobby. Run these commands from the repository after building.

~~~powershell
.\build\bin\Release\HearthAndLevy.exe --screen wardrobe --outfit 1
.\build\bin\Release\HearthAndLevy.exe --screen company
.\build\bin\Release\HearthAndLevy.exe --screen harvest
.\build\bin\Release\HearthAndLevy.exe --screen clash
~~~

Select a preset in the Wardrobe and use the side panel to change clothing or equipment. M, F and B show the male model, female model or both. Space plays the action. Arrow keys turn the models, the mouse wheel zooms, Tab hides the controls and Escape exits.

[Editable Blender scenes](../game/art/blender), [source motion](../game/art/motion) and [BlenderCLI generators](../game/tools/art) are included. See [rebuilding the art](../game/art/README.md) for complete rebuilds and exporting your own edits. Fitting and motion derive from [iso-rpg-engine](https://github.com/SamG-Coder/iso-rpg-engine/tree/743186211d790fc2001bc1cb4b59348cf4197988).

## Motion review

The four male and female walk and run clips come from [the RPG rig](../game/art/motion). The stride solver follows distance travelled. `test_stride.exe` samples both rigs at five travel speeds, checking lift, contact, continuity and idle drift at 60 Hz. Use `python .\game\tools\art\people\strides.py --check` to check the imported keys against the runtime data.

Launch the live C++ player directly to inspect any clip on the two original rigs. A paused seek evaluates the same foot placement, equipment and pose as the offline export.

~~~powershell
.\build\bin\Release\HearthAndLevy.exe --screen motion --clip cut-right
.\build\bin\Release\HearthAndLevy.exe --screen motion --clip bow --time 0.8 --paused
~~~

Use `--clip fall`, `--clip fall-forward` or `--clip fall-side` to compare how the same soldier loses balance after different hits. Use Up and Down to switch clips, B for bow, C for sword and H to jump to the contact or release frame. Space toggles playback. Left and Right step by 1/60 second, S changes speed, D toggles depth, and Q and E rotate the camera. Drag the timeline to scrub, scroll to zoom and press Tab to hide the controls.

Render the live character rigs at 60 Hz, including colour and camera depth. The example uses a local build directory with at least 10 GB free for uncompressed frames. Python needs NumPy and Pillow, and FFmpeg must be on PATH.

~~~powershell
.\build\bin\Release\HearthAndLevy.exe --screen wardrobe --size 640 360 --spp 6 --review .\build\motion
.\build\bin\Release\test_catalogue.exe | Set-Content .\build\motion\catalogue.csv -Encoding utf8
python .\game\tools\animation_review.py .\build\motion --clean --metrics .\build\motion\catalogue.csv
Start-Process .\build\motion\index.html
~~~

The page has silent 60 fps playback, frame stepping, speed controls, 60 selectable samples per sheet, a depth sheet and a heat map of depth changes. The male rig faces forward and the female rig faces sideways in the same capture. Both use the gameplay pose solver. A short attack returns to guard for the rest of the second. The viewer skips frames evenly on longer clips to fit the sheet. Full playback retains every frame.

To check the rig without a GPU export, run `test_catalogue.exe`. It samples all clips on both bodies and checks for lost foot contact, stretched or inverted limbs, sudden changes and drift after landing. The CSV records the largest one-frame displacement and rotation among joints 0 through 14. Frame numbers in the file start at zero. Click a measurement in the viewer to inspect it. Use `--review-falls` in place of `--review` with an existing export to update just the fall clips.

The heat map uses a scale per clip. It shows motion and changing occlusion, including terrain at the feet. Use the joint data to distinguish foot sliding from a change in how much of the boot is visible. CSV positions use metres in the capture scene, with Y up and the camera following travel. Body 0 is male and 1 is female. Joint numbers 0 through 14 follow the shared rig. Review marker 23 tracks the tool edge, weapon point or bow grip and falls back to the right hand when unequipped. The converter's optional `--clean` removes a clip's intermediate RGBA file after a successful encode.

## First-person motion checks

The local input check advances at 60 Hz. Add `--review` with a file prefix and `--sequence` with a start frame between 0 and 108 to write 60 consecutive raw RGBA frames. Repeat with `--depth` and a different prefix for inverse depth. Each pixel occupies four bytes. Without a sequence, the check writes selected frames around movement, attack and recovery. Use a fresh output prefix for each run.

```powershell
.\build\bin\Release\HearthAndLevy.exe --screen town --as worker --time 145 --smoke --size 960 540 --no-hud --review .\build\axe --sequence 91
.\build\bin\Release\HearthAndLevy.exe --screen town --as worker --time 145 --smoke --size 960 540 --no-hud --review .\build\axe-depth --sequence 91 --depth
.\build\bin\Release\test_first_person.exe .\build\bin\Release\art .\build\grips.csv
```

The pose test checks the grip, elbow, skin, weapon clearance, bow string, release timing and cargo over 60 samples per action. Its optional CSV contains one row per closed hand per frame. Clearance is in metres. For a two-process raid with the guest controlling a trained archer, start `test_raid.exe --direct host 0` and then `test_raid.exe --direct guest PORT` with the printed port.

### Fighting another town

Run `ctest --test-dir build -C Release -R encounter_ --output-on-failure` to play four encounters over TCP loopback. Each town recruits a resident through its watch plan and sends them on patrol. The guest takes over with the first-person controller. Its opponent continues under town orders.

| Scenario | What the test checks |
| --- | --- |
| `melee` | Time a parry, hold a block, then land quick and heavy cuts. Confirm the kill on both sides. |
| `bow` | Lead a moving guard with two fully drawn arrows. The host resolves the impacts. |
| `shield` | Stop two incoming arrows. The host charges stamina and preserves health. |
| `death` | Lose the controlled resident. Check the enemy kill, the town roster, the return to command view and the loss of sight. |

For separate processes, run `test_encounter.exe melee host 0`, then run `test_encounter.exe melee guest PORT` in a second terminal using the printed port. Replace `melee` with the same scenario on both sides. These checks bind to loopback. A physical LAN test needs two machines.

## Native checks and art tools

The input checks use a hidden game window. They exercise lobby and council controls, a delivery to a family chest, household preferences and a wall drag. The raid test starts a host and guest over loopback, trains soldiers from residents and attacks the unaided host. For separate processes run `test_raid.exe host 0` and then `test_raid.exe guest PORT` using the port printed by the host.

```powershell
.\build\bin\Release\HearthAndLevy.exe --screen lobby --smoke --spp 1 --size 1460 900
.\build\bin\Release\HearthAndLevy.exe --screen town --time 145 --smoke --spp 2 --size 1460 900
.\build\bin\Release\HearthAndLevy.exe --screen town --time 145 --panel family --smoke --size 1460 900
.\build\bin\Release\HearthAndLevy.exe --screen town --panel projects --smoke --size 1460 900
.\build\bin\Release\HearthAndLevy.exe --screen town --time 145 --panel menu --smoke --size 1460 900
.\build\bin\Release\test_raid.exe
.\build\bin\Release\HearthAndLevy.exe --screen architecture --model house --variants
```

[Rebuilding the art](../game/art/README.md) covers the five scene generators, edited meshes, inventory portraits and animation keys.

## Screenshots

The README shows game frames captured with the native renderer. The command view uses `--no-hud` for the market square, district overview and dusk. The opening, worker and guard views keep the game interface. The stills use 20–32 samples per pixel on an RTX 5080 and are encoded as WebP. The interactive defaults on this GPU are two samples overhead and three in first person. The sandbox picture above shows a separate 256-soldier encounter.

To render the cover composition, start in the Release folder. The following example writes a single RGBA frame and uses FFmpeg to encode it. Worker locations and street layouts can change as the simulation evolves.

```powershell
.\HearthAndLevy.exe --screen town --seed 2187 --map frontier --rivals 3 --size 2400 1080 --spp 32 --heading 1 --time 388 --at -85 -80 --zoom 23 --no-hud --shot square.raw
ffmpeg -f rawvideo -pixel_format rgba -video_size 2400x1080 -i square.raw -frames:v 1 -c:v libwebp -quality 94 square.webp
```

## Historical references

The clothing draws on the Fashion History Timeline's [early fifteenth-century dress](https://fashionhistory.fitnyc.edu/1400-1409/) and [doublets and hose in the 1480s](https://fashionhistory.fitnyc.edu/1480-1489/), along with the Met's [ancient Greek dress](https://www.metmuseum.org/fr/essays/ancient-greek-dress). Other references include [wool working at Wroxeter](https://www.english-heritage.org.uk/visit/places/wroxeter-roman-city/history/a-taste-of-roman-life-at-wroxeter/) and [Bayleaf Farmstead](https://www.wealddown.co.uk/buildings/bayleaf-farmstead-chiddingstone/).

The game separates ownership from equipment. Female residents can own armour but cannot equip it. Clothing fit and weapon limits are game rules. Historical practice varied, as the [Royal Armouries account of female gladiators](https://royalarmouries.org/objects-and-stories/stories/the-gladiatrix) illustrates.

## Sources and licence

[MIT](../LICENSE). The engine and game landscape helpers derive from [iso-native at 5df43f7](https://github.com/SamG-Coder/iso-native/tree/5df43f7b8c40604b5d391e4002b2db947dba76bf) with the crowd, ray tracing, vegetation update and overlay changes included here. The armoured fighters are generated in [game/src/people/armour.cpp](../game/src/people/armour.cpp) and [game/src/people/harness.inl](../game/src/people/harness.inl).

[TreeGen](../treegen) is a source snapshot of [treegen-native at f7b595a](https://github.com/SamG-Coder/treegen-native/tree/f7b595af7b1575b7dd7fb67f33c2697b9152f6f3). Its [contributor notice](../treegen/LICENSE) is included.
