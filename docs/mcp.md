# Controlling a playtest with MCP

[Home](../README.md) · [Player controls](play.md) · [Python server](../game/tools/mcp/server.py) · [Native game commands](../game/src/play/game_actions.cpp)

Hearth & Levy has an optional [Model Context Protocol](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports) server for local playtesting. It uses the [Python SDK](https://github.com/modelcontextprotocol/python-sdk) over standard input and output. The server connects to a single Windows game process through a local named pipe. The game only creates that endpoint with the `--mcp` switch.

Each server controls one player's view. It can read the game frame, issue real orders, operate the menus, enter first person and manage the host clock. Those orders change the running match. Use a test match and a trusted client. LAN play uses the game's separate TCP connection.

## Setup on Windows

Use a checkout of this repository and Python 3.12. Run these commands at the repository root.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r .\game\tools\mcp\requirements.txt
```

In your MCP client, configure a stdio server with the following executable and arguments. This example uses a source build. Replace the absolute paths with your checkout and the exact game executable you want the server to launch. You can also use the executable from the portable ZIP.

```json
{
  "mcpServers": {
    "hearth-and-levy": {
      "command": "C:/Games/hearth-and-levy/.venv/Scripts/python.exe",
      "args": [
        "C:/Games/hearth-and-levy/game/tools/mcp/server.py",
        "--exe", "C:/Games/hearth-and-levy/build/bin/Release/HearthAndLevy.exe"
      ]
    }
  }
}
```

To attach to a specific window, launch the game with the endpoint enabled and pass the printed process ID to the server as `--pid` in place of `--exe` and its path.

```powershell
$game = Start-Process .\build\bin\Release\HearthAndLevy.exe -ArgumentList '--screen lobby --mcp --speed 4' -PassThru
$game.Id
```

The server remains attached to that process. Close the game normally when you finish. A server configured with only a PID cannot start another game.

## A first run

1. With an executable configured, call `game_start` with `{"map_name":"plains","seed":2187,"rivals":1,"paused":true}`. When attached by PID, start with `game_state` and `controls` instead.
2. Call `view_game` for a PNG and `visible_objects` with `{"group":"residents","limit":8}`. Use the returned IDs. The `household` tool takes a resident ID, even if you want the whole family's chest.
3. Call `game_clock` with `{"paused":false,"speed":4}` on the host. Inspect `town_council` and `market_book`. For a close view, call `camera` with the chosen `object_id`, `follow:true` and a zoom such as 12 metres.
4. Call `select` with that ID and `key` with `{"name":"v"}`. Wait for `game_state.camera.eyes` to match the selection. Use `look` in degrees and `interaction` to check the target, distance and available actions. Tap R at a nearby building to inspect it.
5. For continuous controls, pair a `key` down with an up, including after errors. Hold E for public work or F for private gathering. Use `pointer` for mouse buttons, including held attacks. Tap V to hand control back.

Check the next tick, inventory and host message after an order. A reply confirms submission. The host may decline the action, and a character may need to travel before goods change hands. If a request times out, inspect the match before repeating it.

## Multiplayer

Use a separate MCP server per player. With `--exe` configured on both, call `game_lan` with `{"mode":"host","name":"Host","port":27770,"loopback":true}` for a one-PC test. On the second server use `{"mode":"join","name":"Guest","address":"127.0.0.1","port":27770}`. For a LAN, omit `loopback` and join the host's displayed IPv4 address. Click Ready and Start through `controls` and `pointer`. Game launches through MCP default to 4×. A normal launch defaults to 1×. Only the host can change match speed.

## Command reference

| Tools | Use |
| --- | --- |
| `game_start`, `game_lan`, `game_state`, `game_clock` | Launch, check the local seat, pause and change host speed |
| `view_game`, `controls`, `pointer`, `key`, `lobby_text` | Read the current viewport, click a control and type in a focused lobby field. Coordinates use pixels from the top left. Alt+1 to Alt+4 recall groups. |
| `camera`, `select`, `panel`, `visible_objects` | Navigate the map, select units or sites and inspect visible objects. World X and Z use metres. |
| `household`, `market_book`, `town_council` | Read the local player's accounts, demand, orders, watch and leadership records |
| `catalogue`, `order`, `build` | Discover verb, good, style and job indices. Give commands and place or queue projects. Supply both endpoints for wall runs. |
| `look`, `interaction` | Aim and inspect first-person interactions, counter pages and stamina |

For repeatable gameplay tests with no MCP client, see [the native checks](development.md#checking-a-match).
