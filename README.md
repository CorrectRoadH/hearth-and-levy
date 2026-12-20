<p align="center">
  <img src="game/art/brand/crest.png" width="92" alt="">
</p>
<h1 align="center">Hearth &amp; Levy</h1>
<p align="center">A medieval real-time strategy game where every soldier has a home.</p>
<p align="center">
  <a href="https://github.com/SamG-Coder/hearth-and-levy/releases/download/v0.1.0-alpha/hearth-and-levy-win64.zip"><strong>Download 0.1 Alpha for Windows</strong></a>
  &nbsp; · &nbsp; <a href="docs/play.md">Player guide</a>
  &nbsp; · &nbsp; <a href="#build-and-run">Build from source</a>
  &nbsp; · &nbsp; <a href="docs/development.md">Developer guide</a>
</p>

![The market square on Frontier, with homes lining the roads, a cart approaching the keep and archers training by the keep](docs/screens/market-square.webp)

A family needs firewood. The builders need timber. Your watch wants a gate before nightfall. All three draw on the same woodcutters, and those woodcutters have households to feed.

In **Hearth & Levy** you decide which work the town will pay for, who leads it and when to call people away from their trades to defend it. Follow a single resident from the market to their front door, take over in first person, or pull back to command the whole settlement.

## Play

**0.1 Alpha for Windows x64** · Single player and direct LAN multiplayer for up to four towns · Silent

[Download the ZIP](https://github.com/SamG-Coder/hearth-and-levy/releases/download/v0.1.0-alpha/hearth-and-levy-win64.zip), extract the whole folder and open **HearthAndLevy.exe**. The [release page](https://github.com/SamG-Coder/hearth-and-levy/releases/tag/v0.1.0-alpha) includes the checksum and build notes. You need an AVX2 processor and a compatible Vulkan 1.4 driver. First person also needs hardware ray tracing with ray queries, acceleration structures and opacity micromaps.

* **Quick game** starts on Plains with eight adults in four households. Follow the founding objective, find a site for a farm and check the household pantries before spending the last of your timber.
* **Frontier** puts you in charge of 64 adults. Appoint a leader, set a wage tax and choose which districts to grow. The portable build includes `Frontier.cmd` with a leader already appointed.
* **Estuary** joins four towns by river and road. Run `Estuary.cmd` to scout a riverbank, build a fishing wharf and choose which bridge to defend.
* **Muster** opens on day 13 with armies in the field. Launch `Muster.cmd`, press **Space** to resume, **Alt+1** to select your army and **Home** to return to town.

Use this release on every computer and start a fresh town. The Alpha changes the network and save formats used by Preview 1. For multiplayer, choose **Host on LAN** and share the displayed IPv4 address and port. Guests use **Join town** with the same build. The host runs the clock, economy, movement and combat. [LAN setup, controls and saves →](docs/play.md#playing-together)

## Development build

The current source includes [Hero mode](docs/play.md#hero-mode). Start as a single resident, earn a living in town or leave with your own equipment and lead a band. First person and the command view share the same rolling terrain, roads and TreeGen meadows. On LAN, entering first person keeps the host's clock running. Press **0** to propose 1× and **Y** or **N** to vote.

These changes are newer than the 0.1 Alpha download. [Build from source](docs/development.md), start a fresh town and use the same revision on every PC. Keep existing Alpha saves with the Alpha executable.

## From the first house to the town watch

| Found a settlement | Lay out the streets |
| --- | --- |
| [![A new town on Plains with four households and fog of war](docs/screens/start.webp)](docs/screens/start.webp) | [![Frontier housing lanes, workshop yards and cultivated fields](docs/screens/districts.webp)](docs/screens/districts.webp) |
| Fund the first homes. Each family has a purse, food supplies and a chest. Children can inherit a share of their parents’ skills. | Streets grow as new plots open. Give the leader a housing, food, trade or defence goal. Follow the tracks people wear into the ground. |
| **Work at street level** | **Take a watch shift** |
| [![Olive approaches the market while residents deliver goods](docs/screens/markets.webp)](docs/screens/markets.webp) | [![Marcus on guard beside a textile stall, with sword and shield](docs/screens/sentry.webp)](docs/screens/sentry.webp) |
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

Use 64-bit Windows, a C++23 compiler with AVX2 support, CMake 3.28 or later and the Vulkan SDK with Slang. These commands use Visual Studio with the C++ desktop tools.

```powershell
git clone https://github.com/SamG-Coder/hearth-and-levy.git
Set-Location hearth-and-levy
cmake -S . -B build -A x64
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
.\build\bin\Release\HearthAndLevy.exe
```

The checkout includes the runtime art, editable Blender files and original walk and run actions. Playing and compiling require no Blender installation. The [developer guide](docs/development.md) covers independent library builds, packaging, multiplayer tests, the battle sandbox and 60 Hz animation review.

| Source | Responsibility |
| --- | --- |
| [game](game) | Town simulation, host and guest sessions, characters, controls and art |
| [engine](engine) | Vulkan renderer, path tracing, animation support and the public C API |
| [treegen](treegen) | Procedural vegetation, terrain materials and rocks |

[Rebuild the art](game/art/README.md) · [Control a playtest with MCP](docs/mcp.md) · [Project goals](GOAL.md) · [Style](STYLE.md) · [Working agreement](.agent) · [Credits](docs/development.md#sources-and-licence)
