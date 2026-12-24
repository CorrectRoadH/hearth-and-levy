# Changelog

[Home](README.md) · [Player guide](docs/play.md) · [Releases](https://github.com/SamG-Coder/hearth-and-levy/releases)

## Unreleased

* The game speaks **Simplified Chinese**, thanks to a translation by [CorrectRoadH](https://github.com/CorrectRoadH). It follows the language of your computer, and you can choose another one under **Settings**, **Interface**. The newest texts are machine translated and wait for a native reader. Player names and chat still take only Latin letters.

## 1.0.0

The first full release, for Windows and Linux. Players of both systems can share a match, and saved towns move between them.

**Start a new town for this version.** Rules, saves and multiplayer differ from the Alpha. Version 1.0 leaves older saves untouched but cannot open them.

### Playing

* **Hero mode** follows one resident. Serve the town, or leave it to camp in the wild and lead a band of outlaws.
* **Research** offers eight subjects, from crop rotation to tempered steel. Workshops study them while the town pays.
* **Rivals** play on easy, normal or hard. They raid for goods, name their terms, end pacts when they feel strong and storm a town centre with a battering ram.
* A **rally flag** marks where newly armed people and a raised militia gather.
* The **result page** shows how every town did and offers a rematch. You can surrender without ending the match for others.
* **How to play** introduces the game in seven short topics, in the main menu and during a match.
* **News** of births, buildings and attacks appears beside the map. Click a line to go there.
* First person and the command view share the same rolling land, roads and meadows.

### Settings and saves

* A **settings** page covers display, graphics, interface, mouse, keys and saves. You can change every key, and the hints in the game follow.
* The first start picks a picture quality that suits your graphics card.
* Interface size, reduced motion, side colours for colour-blind players, a frame limit and fullscreen are new.
* Keep as many **saved towns** as you like. The game also saves every five minutes and when you leave.

### Playing together

* Write to everyone or only to your allies, in the lobby and during a match.
* All connected players vote on returning to normal speed.
* A saved match can be hosted again, even if someone is missing.
* A slow connection no longer throws a guest out of the match.
* Players with different versions get a clear message.

### Graphics cards and systems

* **Linux** has its own version, with an entry for the applications menu.
* First person no longer needs opacity micromaps. Hardware ray tracing with ray queries is enough, which includes current AMD and Intel cards.
* Computers with several graphics cards can choose one.
* The game starts faster, on slower graphics cards several times as fast.
* Graphics that need more than ten seconds for a step no longer end the game while it loads.

### Development

* The game builds with Visual Studio on Windows and GCC on Linux. Both compute the same match to the last bit.
* `package.cmake` packs and checks a release for either system. `check_network.py` plays ten matches between separate programs.
* The [MCP server](docs/mcp.md) runs on Linux, starts games without a window and can close them.

## 0.1 Alpha

The [first public version](https://github.com/SamG-Coder/hearth-and-levy/releases/tag/v0.1.0-alpha), for Windows. Civilian combat, food conflicts, siege crews, Estuary and trade agreements.
