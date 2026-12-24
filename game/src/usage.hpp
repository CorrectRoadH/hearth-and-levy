#pragma once

namespace battle {
// Options for players. The developer guide lists the others.
inline constexpr char usage[] = "Hearth & Levy " GAME_VERSION R"(

Usage: HearthAndLevy [options]

Without options the game opens its lobby.

Play with others
  --host                  Open a lobby that others can join
  --join ADDRESS[:PORT]   Join a host
  --port NUMBER           Port for --host (27770)
  --name NAME             Your name, up to 18 characters
  --faction NAME          medieval, rome or greek

Start a town at once
  --screen town           Skip the lobby
  --map NAME              plains, ridge, crossroads, frontier, estuary or muster
  --rivals NUMBER         1 to 3 AI towns
  --level NAME            How well they play: easy, normal or hard
  --limit NUMBER          80, 120 or 200 people per town
  --seed NUMBER           The number that shapes the map
  --hero                  Lead one person instead of a council

Picture
  --size WIDTH HEIGHT     Window size
  --detail PERCENT        Rendering resolution, 50 to 100
  --spp NUMBER            Light rays per pixel
  --card NAME             Graphics card, or a part of its name

Other
  --lang CODE             Language, for example en or zh-CN
  --data FOLDER           Keep settings, saved towns and the log here
  --version               Show the version
  --help                  Show this text
)";
}  // namespace battle
