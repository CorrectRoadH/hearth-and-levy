# Hearth & Levy

An isometric multiplayer RTS for Windows. Plan streets, fund work and trade with neighbouring towns. The same people who stock the market and build the houses can volunteer to defend them. Take control of a resident to work or fight in first person.

[Play](#play) · [Build](#build-and-run) · [Frontier](docs/frontier.md) · [Districts and streets](docs/streets.md) · [Blender scenes](game/art/README.md)

![Original battle fighters](docs/fighters.png)

## Play

Run `HearthAndLevy.exe` to open the multiplayer lobby. Host a town, join by address or play locally. See [Town systems](#town-systems) for controls and LAN setup. Choose [Frontier](docs/frontier.md) to govern an established settlement, answer petitions or send a trained watch to a rival store. Choose **Muster** for a Frontier match with the first twelve days of work and training already played by the host. The battle sandbox, motion viewer and Wardrobe remain available separately. Town residents and the original fighters share the [character system](game/src/people).

| Folder | Responsibility |
| --- | --- |
| [game](game) | Units, combat, animation, RTS rules, multiplayer, field generation and controls |
| [engine](engine) | General Vulkan renderer, path tracing, animation support and public C API |
| [treegen](treegen) | Deterministic native plant, terrain material and rock generation |

Read the [project goal](GOAL.md), [art and engineering style](STYLE.md) and [working agreement](.agent).

## Build and run

Use 64-bit Windows, a C++23 compiler supporting AVX2, CMake 3.28 or newer, the Vulkan SDK with Slang and a compatible graphics driver. The following commands use a Visual Studio multi-configuration generator.

```powershell
git clone https://github.com/SamG-Coder/hearth-and-levy.git
Set-Location hearth-and-levy
cmake -S . -B build
cmake --build build --config Release --parallel 8
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\HearthAndLevy.exe
```

Keep `iso.dll`, `treegen.dll` and the generated `art` directory beside the executable. CMake copies all five runtime packs and the item atlas from [game/art/runtime](game/art/runtime). The default Windows build links its C++ runtime statically. No other game checkout, art tool or submodule is required.

To assemble a portable folder, a ZIP and its SHA-256 checksum, use a new output directory.

```powershell
.\game\tools\package.ps1 -Build .\build -Output .\build\portable
```

```powershell
cmake -S engine -B build-engine
cmake --build build-engine --config Release --parallel 8
cmake -S treegen -B build-treegen -DTREEGEN_TESTS=OFF -DTREEGEN_SAMPLES=OFF
cmake --build build-treegen --config Release --parallel 8
```

## Sandbox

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

[Editable Blender scenes](game/art/blender), [source motion](game/art/motion) and [BlenderCLI generators](game/tools/art) are included. See [rebuilding the art](game/art/README.md) for complete rebuilds and exporting your own edits. Fitting and motion derive from [iso-rpg-engine](https://github.com/SamG-Coder/iso-rpg-engine/tree/743186211d790fc2001bc1cb4b59348cf4197988).

## Motion review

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

## Town systems

The [host](game/src/rts/session.cpp) controls time, visibility, construction, work, trade, meals, births and combat. Guests send orders over TCP. The host checks ownership before applying an order and limits what each guest can see. Each player receives their own household accounts. The earlier skirmish rules and replay saves remain available through `Session::start(false)`.

Run one of these commands from the repository root. For a LAN game, run the first command on the host and the second on the guest, replacing the example address with the host's address. The third command starts a local town.

```powershell
.\build\bin\Release\HearthAndLevy.exe --host --port 27770
.\build\bin\Release\HearthAndLevy.exe --join 192.168.1.8:27770
.\build\bin\Release\HearthAndLevy.exe --screen town
```

### Continue a town

Use **Escape** to close the current panel, then **Escape** to open Match. Choose **Save town** or **Save LAN town**. Click again to replace an existing save. The host has a separate file for each mode under `%LOCALAPPDATA%\HearthAndLevy\saves`. Keep the hosted file on the host PC. It contains orders from every player.

* For local play, choose **Resume** on the main menu.
* For LAN play, choose **Host on LAN**. Players should join in the original order with the same names, factions, seats and teams. Have everyone ready up, then choose **Resume LAN**. The host verifies the lobby choices. As in a new LAN match, player names are self-reported. Play with people you trust.
* **Escape** cancels the load. The host rebuilds the town from its starting rules and accepted orders, verifies the result, then sends each guest their private view. The restored game starts paused. The host presses **Space** to continue.

Save before anyone disconnects and after all players have left first person. Let queued orders run for a turn first. The current build supports up to six hours of game time including the Muster opening, 500,000 orders and 8,388,608 selected unit IDs across the match. Saves require compatible game builds.

### Town controls

| Town control | What it opens |
| --- | --- |
| 1, 2, 3 | Town, Residents, Contracts. Use Town to appoint a leader and choose goals, pay, taxes and penalties. |
| J | Volunteer for a town errand. In command view, press again to locate it. |
| 4, 5, 6 | Market, Projects, Accounts |
| I or 7 | Inventory. Choose town stores, personal items or a family chest. Right-click a stack to set a quantity and destination. |
| 8 | Clothing. Choose a garment, cut, pattern and dye for a resident. |
| L | Life Skills, including inherited ranks and remaining capacity |
| U or the population counter | Household supplies, shopping preferences and savings |
| G or the armour counter | Watch orders, patrol priorities and the roster. Hold Shift to change a minimum by five. |
| Shift + G | War council, household petitions and incoming demands |
| Ctrl + 1–4, Alt + 1–4 | Save or recall a group. Recall again to centre the camera. |
| F1, F2, F3, F4 | Line, column, square or loose formation when available |
| T | Trade office, appointments and trade policies |
| V | Take control of the selected resident or return to town |
| Ctrl + right click | Advance and engage, including from the minimap |
| P then click, H, X | Patrol, hold, or end field orders and resume town duty |
| R | Release from a role and return issued equipment |
| Click a house or farm | The house chest or the farm's next planting |
| 9 or Escape | Help or cancel the current action |

The smaller starts give you eight adults in four households. On Frontier you begin with 64 adults in 32 households. Open Projects to fund homes, workshops and defences. Offer better pay to attract workers or assign someone directly. Contract terms determine who receives goods and wages. Residents can gather for themselves in their own time. An attack raises demand for protection. A forge needs ore, and residents need a kit and training to join the guard.

Houses have beds and limited storage. A delivery from town reserves goods until a resident collects them and enters the house. Recall cancels an errand and returns reserved goods. Residents also go indoors to sleep and change clothes. A day lasts 120 seconds. Children mature after three days. The host defaults to eight Life Skill ranks per resident, three per skill and a 35% chance per parent to pass on a rank. Inherited ranks count towards the same limits. Use `--skill-cap 8 --rank-cap 3 --inheritance 35` to adjust these settings.

Farms grow wheat, barley and peas. Cooks reserve seed for another crop. Sheep supply wool for cloth. Prices and demand reflect stock, production, household needs and orders. Each garment keeps its fit, condition, pattern and dye. The inventory uses portraits rendered from the clothing models. TreeGen grows the plants around homes and in fields.

The war council tracks a negotiated truce separately for each rival. The defending town can see the agreed quantity, time remaining and whether the goods are reserved, collected by envoys or returned to stores. A truce ends that raid. Manually issued attack orders stay in force.

### Households and the town watch

Open Households to see food and firewood already at home. Green additions are deliveries on the way. Choose a family to set its target meals per person, nights of fuel, savings and permission to trade. A family can use savings for an urgent meal. Family purses, town funds, public supplies, carried goods and private chests are accounted for separately.

Open Town watch and set a minimum for guards or archers. Auto lets residents respond to danger and pay. A watch shift costs two coins plus the council bonus every 30 seconds. Shared duty can supply a meal when the treasury runs short. An unpaid volunteer can stand down after a day in safety. Trained residents still belong to a household. They eat and leave a civilian job vacant. A guard needs a barracks and a kit. An archer needs a range, a kit and six wood. Use Work & pay to adjust bonuses or Residents to assign a particular person.

Patrols favour busy or exposed workplaces. Right-click a completed building in Watch orders to give it priority. Sentries respond to visible attackers and can check the last sighting. Civilians carrying goods seek shelter and retain their original delivery terms. In Roster, select the watch, guards or archers and choose Advance, Patrol or Hold.

In Projects, choose Defence and Stone wall. Drag a line of up to 16 sections on clear visible land, starting on an existing section to extend it. Each section costs 12 stone. Fund now checks the entire cost first. Submit plan reserves the route as one project and lets builders work one section at a time. Leave an opening for your workers. Foundations are passable until masonry rises. Raised sections block paths and intercept low arrows. Towers can shoot over nearby walls.

### Trade office

Press **T**, or open **Trade office** from the Market. Appoint an eligible resident and build a market. They finish their current shift before taking a new shipment. Choose one policy at home and another for foreign trade. Changing policy or replacing the trader preserves agreed delivery terms.

| Policy | At home | Foreign trade |
| --- | --- | --- |
| Economy | Meet household and town needs. Leave private sales untaxed. | Buy shortages from known suppliers and sell spare stock. |
| Tax | Keep 10% of eligible private sales of at least five coins, rounded down with a one-coin minimum. Food and crops are exempt. | Sell public surpluses while protecting food, seed and construction reserves. |
| Defence | Aim for four spare kits above watch vacancies. Raise demand for building and forging supplies. | Seek kits, stone and ore first. Keep defence materials in town. |

Manual orders have priority. Turn **Automatic shipments** off to dispatch only those orders. Urgent food purchases take precedence over routine automatic trade. The office shows settled imports, exports and tax receipts. The host checks stock, ownership, payment, lot availability and delivery.

### First person

Choose an adult in **Residents** and press **V** or use **Take over trader** in the Trade office. The host must accept the request. A resident carrying a household delivery or being fitted must finish it first. Taking over a resident indoors brings them out through their building's entrance. The town keeps running. Use the same build on every machine.

| Input | Action |
| --- | --- |
| Mouse, W A S D, Shift | Look, walk and sprint |
| Hold E while stationary | Work at a site, build, repair, sow, harvest, shear, cook, craft or train. Face the plant, sheep, field or workplace and follow the prompt. |
| Tap E | Pick up an approved shipment at a market, exchange cargo at the post, deliver a load or step outside after resting. |
| Hold F while stationary | Gather wild resources for personal use |
| R at a building | Open its counter. Use the wheel or left and right arrows to browse. The card shows what E, F and Q do on that page. Press R or Escape to close it. |
| Left click with a melee weapon | Strike. Hold for a power attack and release to swing. |
| Right mouse button | Guard. Time the block to parry. Attack while guarding with a shield to bash. |
| Bow | Hold left to draw and release to shoot. Right cancels the draw. Aim above distant targets. |
| Tab | Toggle control hints |
| V, or Escape with the counter closed | Return to the strategy view and resume the resident's schedule |

Stand still and face a finished building. At a **market**, press **R** to buy and sell with the household purse. Press **Q** to switch to town freight for the same good. An import carries public coins out and goods home. An export reverses the trip. Follow the compass and press **E** at both stops. Returning public loads can go to any completed store in your town. A private delivery keeps its own address.

At **town stores** you can take one item or donate one from your bag. At the **tailor**, press **R** then **Q** to choose a garment. The quoted price caps the order. A tailor still needs the materials and the household must be able to afford the fitting. If you stay in control, collect the finished piece in your wardrobe at home.

Use your **home** counter to store goods, stock the pantry, change clothes or rest. You can also shelter in a tower or town centre. The camera looks out from the entrance while the resident rests inside. Press **E** to leave. To leave military service, use **Stand down** at the training yard or town centre. The armour returns to its owner.

The host decides movement, work, stamina, hits and arrow impacts. A guest sends look direction, buttons and counter requests. Leaving first person preserves cargo ownership and any outstanding shipment. Losing focus releases the mouse. The host clears stale input and returns the resident to their schedule on timeout or disconnect.

First person uses hardware ray tracing for the entire scene, including terrain, TreeGen plants, buildings, people and equipment. It requires hardware ray queries. The overhead camera retains its own rendering mode. The default first-person setting is three primary samples per pixel. The clock controls sunlight, building lamps and sleeping hours in both views. Only visible fixtures contribute light.

Run these examples from the repository root to try a local role. The town must supply and train a guard or archer before the camera can enter that role.

```powershell
.\build\bin\Release\HearthAndLevy.exe --screen town --as worker --time 145
.\build\bin\Release\HearthAndLevy.exe --screen town --as guard --time 775 --look 114 -6
.\build\bin\Release\HearthAndLevy.exe --screen town --as archer --look -51 -13
.\build\bin\Release\HearthAndLevy.exe --screen town --as trader --look -45 -38
```

### First-person motion checks

The local input check advances at 60 Hz. Add `--review` with a file prefix and `--sequence` with a start frame between 0 and 108 to write 60 consecutive raw RGBA frames. Repeat with `--depth` and a different prefix for inverse depth. Each pixel occupies four bytes. Without a sequence, the check writes selected frames around movement, attack and recovery. Use a fresh output prefix for each run.

```powershell
.\build\bin\Release\HearthAndLevy.exe --screen town --as worker --time 145 --smoke --size 960 540 --no-hud --review .\build\axe --sequence 91
.\build\bin\Release\HearthAndLevy.exe --screen town --as worker --time 145 --smoke --size 960 540 --no-hud --review .\build\axe-depth --sequence 91 --depth
.\build\bin\Release\test_first_person.exe .\build\bin\Release\art .\build\grips.csv
```

The pose test checks the grip, elbow, skin, weapon clearance, bow string, release timing and cargo over 60 samples per action. Its optional CSV contains one row per closed hand per frame. Clearance is in metres. For a two-process raid with the guest controlling a trained archer, start `test_raid.exe --direct host 0` and then `test_raid.exe --direct guest PORT` with the printed port.

#### Fighting another town

Run `ctest --test-dir build -C Release -R encounter_ --output-on-failure` to play four encounters over TCP loopback. Each town recruits a resident through its watch plan and sends them on patrol. The guest takes over with the first-person controller. Its opponent continues under town orders.

| Scenario | What the test checks |
| --- | --- |
| `melee` | Time a parry, hold a block, then land quick and heavy cuts. Confirm the kill on both sides. |
| `bow` | Lead a moving guard with two fully drawn arrows. The host resolves the impacts. |
| `shield` | Stop two incoming arrows. The host charges stamina and preserves health. |
| `death` | Lose the controlled resident. Check the enemy kill, the town roster, the return to command view and the loss of sight. |

For separate processes, run `test_encounter.exe melee host 0`, then run `test_encounter.exe melee guest PORT` in a second terminal using the printed port. Replace `melee` with the same scenario on both sides. These checks bind to loopback. A physical LAN test needs two machines.

### Native checks and art tools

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

[Rebuilding the art](game/art/README.md) covers the five scene generators, edited meshes, inventory portraits and animation keys.

### Historical references

The clothing draws on the Fashion History Timeline's [early fifteenth-century dress](https://fashionhistory.fitnyc.edu/1400-1409/) and [doublets and hose in the 1480s](https://fashionhistory.fitnyc.edu/1480-1489/), along with the Met's [ancient Greek dress](https://www.metmuseum.org/fr/essays/ancient-greek-dress). Other references include [wool working at Wroxeter](https://www.english-heritage.org.uk/visit/places/wroxeter-roman-city/history/a-taste-of-roman-life-at-wroxeter/) and [Bayleaf Farmstead](https://www.wealddown.co.uk/buildings/bayleaf-farmstead-chiddingstone/).

The game separates ownership from equipment. Female residents can own armour but cannot equip it. Clothing fit and weapon limits are game rules. Historical practice varied, as the [Royal Armouries account of female gladiators](https://royalarmouries.org/objects-and-stories/stories/the-gladiatrix) illustrates.

## Sources and licence

[MIT](LICENSE). The engine and game landscape helpers derive from [iso-native at 5df43f7](https://github.com/SamG-Coder/iso-native/tree/5df43f7b8c40604b5d391e4002b2db947dba76bf) with the crowd, ray tracing, vegetation update and overlay changes included here. The armoured fighters are generated in [game/src/people/armour.cpp](game/src/people/armour.cpp) and [game/src/people/harness.inl](game/src/people/harness.inl).

[TreeGen](treegen) is a source snapshot of [treegen-native at f7b595a](https://github.com/SamG-Coder/treegen-native/tree/f7b595af7b1575b7dd7fb67f33c2697b9152f6f3). Its [contributor notice](treegen/LICENSE) is included.
