iso-battle

Extract the entire ZIP. Keep the art folder and both game DLLs beside
battle.exe. Open battle.exe or Lobby.cmd to host, join or play locally.

Windows requirements

  64-bit Windows, an x64 processor with AVX2 and a compatible Vulkan 1.4
  graphics driver. First person requires hardware ray tracing with Vulkan
  ray queries, acceleration structures and opacity micromaps.

  If Windows reports a missing MSVCP140 or VCRUNTIME140 file, install or
  repair the latest Microsoft Visual C++ v14 Redistributable for x64.
  The game is silent.

Two quick starts

  Frontier.cmd starts a town facing three rivals. Your leader chooses
  goals, persuades residents and can offer bonuses. The 15% wage tax
  setting is a ceiling. Check the current rate and trust on the leader
  panel. Use Records to inspect a household's payments and duties.

  Muster.cmd starts paused after twelve days of training and production.
  Press Space to resume. Alt+1 selects the deployed army, Alt+2 the
  infantry and Alt+3 the archers. Repeat to centre the camera. Use
  Ctrl+right click to advance and fight, H to hold or X to return to
  town duty. Home brings the camera back to town.

LAN play

  Use the same build on every computer. One player chooses Host on LAN.
  The others enter the host's displayed IPv4 address and port, then
  join and ready up. The default port is TCP 27770. The host chooses
  teams and starts the match.

Save and resume

  Close any open panel and press Escape to open Match. The host can
  save one local town and one LAN town. Select the save button twice
  to replace a previous save. Save while everyone is connected and
  in town view. Allow pending orders to complete a turn first.

  Choose Resume in the main menu for local play. For LAN, host again
  and have everyone return to the same seat, name, faction and team.
  Ready up, then select Resume LAN. The host presses Space to continue.
  Keep using the same game build. The save holds up to six game hours
  and 500,000 orders. The host keeps the private files under
  %LOCALAPPDATA%\iso-battle\saves.

Town controls

  1   Town and leader          2   Residents        3   Contracts
  4   Market                   5   Projects         6   Accounts
  I   Inventory                U   Households       T   Trade office
  J   Town errand              G   Watch       Shift+G   War council
  9   Controls               Esc   Back            Tab   Hide interface

  Right-click a stack in Inventory to allocate items. Choose an adult
  and press V to take over. In first person, use WASD to move, hold E
  to work for the town or F to gather for yourself. Left click attacks,
  right click guards and V returns to the town view.

Sources and licences

  The MIT licences for the game, renderer, TreeGen and garment tools
  are in the licences folder. SHA256SUMS.txt lists the packaged files.

  iso-battle
  https://github.com/SamG-Coder/iso-battle

  Engine and landscape helpers derived from iso-native
  https://github.com/SamG-Coder/iso-native/tree/5df43f7b8c40604b5d391e4002b2db947dba76bf

  Native vegetation from treegen-native
  https://github.com/SamG-Coder/treegen-native/tree/f7b595af7b1575b7dd7fb67f33c2697b9152f6f3

  Garment and figure fitting tools derived from iso-rpg-engine
  https://github.com/SamG-Coder/iso-rpg-engine/tree/743186211d790fc2001bc1cb4b59348cf4197988/tools/blender
