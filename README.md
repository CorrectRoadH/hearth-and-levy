<p align="center">
  <img src="game/art/brand/crest.png" width="92" alt="">
</p>
<h1 align="center">Hearth &amp; Levy</h1>
<p align="center">A medieval real-time strategy game where every soldier has a home.</p>
<p align="center">
  <a href="https://github.com/SamG-Coder/hearth-and-levy/releases/download/v1.0.0/hearth-and-levy-win64.zip"><strong>Download 1.0 for Windows</strong></a>
  &nbsp; · &nbsp; <a href="https://github.com/SamG-Coder/hearth-and-levy/releases/download/v1.0.0/hearth-and-levy-linux64.tar.gz"><strong>for Linux</strong></a>
  &nbsp; · &nbsp; <a href="docs/play.md">Player guide</a>
  &nbsp; · &nbsp; <a href="#build-and-run">Build from source</a>
  &nbsp; · &nbsp; <a href="docs/development.md">Developer guide</a>
</p>

![The market square on Frontier, with homes lining the roads, a cart approaching the keep and archers training by the keep](docs/screens/market-square.webp)

A family needs firewood. The builders need timber. Your watch wants a gate before nightfall. All three draw on the same woodcutters, and those woodcutters have households to feed.

In **Hearth & Levy** you decide which work the town will pay for, who leads it and when to call people away from their trades to defend it. Follow a single resident from the market to their front door, take over in first person, or pull back to command the whole settlement.

## Play

**1.0 for Windows and Linux** · Single player and direct LAN multiplayer for up to four towns · Silent

| | Download | Start |
| --- | --- | --- |
| **Windows** 10 or 11, 64-bit | [hearth-and-levy-win64.zip](https://github.com/SamG-Coder/hearth-and-levy/releases/download/v1.0.0/hearth-and-levy-win64.zip) | Extract the whole folder and open **HearthAndLevy.exe**. |
| **Linux** x86-64, glibc 2.38 or newer | [hearth-and-levy-linux64.tar.gz](https://github.com/SamG-Coder/hearth-and-levy/releases/download/v1.0.0/hearth-and-levy-linux64.tar.gz) | Extract it and run `./HearthAndLevy`. `./add-to-menu.sh` adds it to your applications. |

You need a processor with AVX2 and a graphics driver for Vulkan 1.4. First person and Hero mode also need a graphics card with hardware ray tracing. On Linux the game uses X11, or XWayland on a Wayland desktop. The [release page](https://github.com/SamG-Coder/hearth-and-levy/releases/tag/v1.0.0) has the checksums, and the [changelog](CHANGELOG.md) lists what is new.

* **Quick game** starts on Plains with eight adults in four households. Follow the founding objective, find a site for a farm and check the household pantries before spending the last of your timber. **How to play** in the main menu covers the first day.
* **Frontier** puts you in charge of 64 adults. Appoint a leader, set a wage tax and choose which districts to grow. The download includes a `Frontier` starter with a leader already appointed.
* **Estuary** joins four towns by river and road. Use the `Estuary` starter to scout a riverbank, build a fishing wharf and choose which bridge to defend.
* **Muster** opens on day 13 with armies in the field. Use the `Muster` starter, press **Space** to resume, **Alt+1** to select your army and **Home** to return to town.
* **Hero mode** follows a single resident. Earn a living in town, or leave with your own equipment and [lead a band](docs/play.md#hero-mode).

Choose easy, normal or hard rivals for a local game. They raid, name their terms and, given time, march on your town centre with a ram. For multiplayer, choose **Host on LAN** and share the displayed address. Guests use **Join town** with the same version, on Windows or Linux. [Playing together, controls and saved towns →](docs/play.md#playing-together)

[![The settings page with quality, resolution, light samples and the choice of graphics card](docs/screens/settings.webp)](docs/play.md#settings)

Display, graphics, interface, mouse and keys are all under **Settings**, in the main menu and during a match. The game picks a picture quality that suits your graphics card when you first start it.

## From the first house to the town watch

| Found a settlement | Lay out the streets |
| --- | --- |
| [![A new town on Plains, with the first two homes beside the keep and fog of war around them](docs/screens/start.webp)](docs/screens/start.webp) | [![Frontier housing lanes, workshop yards and cultivated fields](docs/screens/districts.webp)](docs/screens/districts.webp) |
| Fund the first homes. Each family has a purse, food supplies and a chest. Children can inherit a share of their parents’ skills. | Streets grow as new plots open. Give the leader a housing, food, trade or defence goal. Follow the tracks people wear into the ground. |
| **Work at street level** | **Take a watch shift** |
| [![Greta beside the market stalls while a neighbour pushes a cart past the keep](docs/screens/markets.webp)](docs/screens/markets.webp) | [![Karl on guard between the fields and the keep, sword in hand](docs/screens/sentry.webp)](docs/screens/sentry.webp) |
| Select an adult and press **V**. Hold **E** to work for the town or **F** to forage privately. Press **R** at a building to see what you can do there. | A guard needs equipment, training and pay. Leaving a trade to join the watch changes what the town can produce. Press **V** again to return to command. |

![Warm lamps in the housing district as workers head home at dusk](docs/screens/dusk.webp)

## When the pantry runs dry

Repeated missed meals can bring a town to a vote. Buy food, protect a fishing crew or negotiate terms with a neighbour. Authorise a raid and your volunteers must carry the food back through hostile territory. Families remember who went hungry and who was pressed into service.

Select an adult or press **Ctrl+A** to select the town. Open **Field orders** with **B**. Anyone can fight with fists, shape a wooden club or carry six throwing stones. Households can buy better weapons and the armoury can lend them out. Choose **Attack** and click a visible enemy. Press **R** to stand the group down.

| A river crossing on Estuary | A gate under siege |
| --- | --- |
| [![First-person view along an Estuary bridge with stone piers](docs/screens/estuary.webp)](docs/screens/estuary.webp) | [![A three-person battering ram strikes a timber gate](docs/screens/siege.webp)](docs/screens/siege.webp) |
| Scout a bank, commission a skiff and bring fish to market. | Choose three trained soldiers and build a ram at the armoury. This test town was given extra timber for the siege. |

A free trade agreement opens the road for visitors and settlers. Sending a debtor into exile can leave a bandit camp along that same road. Watch the approaches and decide whether to keep a reserve at the gate.

[Playing on Estuary](docs/estuary.md) · [Districts and roads](docs/streets.md) · [Frontier and the war council](docs/frontier.md) · [Work, trade and first person](docs/play.md#first-person)

## Build and run

Use a C++23 compiler, CMake 3.28 or later and the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home) with Slang. On Windows, these commands use Visual Studio with the C++ desktop tools.

```powershell
git clone https://github.com/SamG-Coder/hearth-and-levy.git
Set-Location hearth-and-levy
cmake -S . -B build -A x64
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\HearthAndLevy.exe
```

On Linux, use GCC 13 or later and the [X11 development packages](docs/development.md#linux).

```sh
git clone https://github.com/SamG-Coder/hearth-and-levy.git
cd hearth-and-levy
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/bin/HearthAndLevy
```

The checkout includes the runtime art, editable Blender files and original walk and run actions. Playing and compiling require no Blender installation. The [developer guide](docs/development.md) covers independent library builds, packaging, multiplayer tests, the battle sandbox and 60 Hz animation review.

| Source | Responsibility |
| --- | --- |
| [game](game) | Town simulation, host and guest sessions, characters, controls and art |
| [engine](engine) | Vulkan renderer, path tracing, animation support and the public C API |
| [treegen](treegen) | Procedural vegetation, terrain materials and rocks |

[Rebuild the art](game/art/README.md) · [Control a playtest with MCP](docs/mcp.md) · [Project goals](GOAL.md) · [Style](STYLE.md) · [Working agreement](.agent) · [Credits](docs/development.md#sources-and-licence)
