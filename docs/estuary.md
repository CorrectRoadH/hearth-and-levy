# Estuary

Start a town on Estuary to settle beside a river that widens into a sheltered bay. The western and eastern banks have their own trade roads. Three permanent bridges connect them. A two-player match starts beside the lower crossing. Three- and four-player matches also use the upper crossing. The middle bridge and the trade posts along its approaches give military columns and merchants a choice of routes.

Launch `Estuary.cmd` on Windows or `estuary.sh` on Linux for a local game against three towns. **Estuary** is also among the maps of a local game. The host can also select **Estuary** in the LAN lobby.

## Founding a landing

Follow the gate road towards a bridge and send a resident along the riverbank. Look for deep water close to firm ground. The fishing wharf needs a dry foundation, room for its gangway, a floating deck and a clear place for a skiff. A broad beach or the foot of a bridge may have no such site. The planning tool can suggest nearby sites once the surrounding ground is in sight. It keeps an exact legal placement when possible.

Open **Build → Fishing**. The wharf costs 72 wood and 12 stone. If you submit a plan and the shore disappears into fog, the town can pay for a daylight survey. Keep the landing safe for the returning scout.

Commission a skiff for 24 timber and hire a fisher. Use **Pick water** to direct the crew, **Follow boat** to watch them cast off and **Return & hold** to call them in. A catch counts when it comes ashore. At a working landing, the fish counter faces the river and the porter’s path connects to the dry side of the building. The crew can sail to a fishing ground and bring a catch home. Other crews can work the same water. Look at the food stores to distinguish fish from the meals prepared in the kitchen.

## How the map works

The native implementation uses the earlier RPG’s river course, shore profiles and wave rendering as references. It follows the curved stations and changing channel width of `game/scene/course.js` and `game/scene/water.js`. The native engine supplies its own spectral waves and ray queries. The bank, navigation and rendering data are all generated locally. Running a game requires no browser assets.

* `game/src/rts/hydrology.cpp` defines the shared public chart. The waterline is 2.85 m below the terrain datum. A one-metre signed shoreline grid records the river, tidal reach and inlets. The visible bank width varies from 4–5.35 m upriver to 7.4–12.35 m by the ocean. Only Estuary has water.
* `landPassage` keeps land movement on firm ground or a bridge. Each deck is 6 m wide. A wagon’s path also checks its wider clearance. The host prohibits placing a foundation on the bridge itself.
* `berth` orients the fish house towards open water and checks the actual corners of the 4 m by 2.2 m floating deck. The skiff is centred 3.4 m farther out. `wharfSite` searches sites visible to the owner. It checks the surrounding cells before testing occupancy, so a snap suggestion cannot reveal a hidden obstruction.
* `waterRoute` returns a forward list of sailing waypoints. It tests the full path through each bilinear stretch of shoreline and clips it against the bridge piers. If there is no direct passage, the host searches a 3 m grid and removes unnecessary turns. The sailing test considers the piers beneath the road, allowing crews to pass under a bridge while carts cross above.
* The minimap combines the immutable chart with each seat’s own visibility. TreeGen supplies common reed, bulrush, rushes, ferns and grasses on the banks. A new landing clears plants beneath its gangway. The bridge bays, stone piers, fish house, floating deck and skiff are Blender assets.
* Both camera modes share the wave spectrum. In first person the engine tests the water plane against the closest solid surface and traces reflection and refraction against the world and animated figures. At the boundary of the streamed terrain, the last height sample continues across the last half cell, preventing the opposite edge of the texture atlas from appearing as a cliff.

## Verification

Run `ctest -C Release -R landscape --output-on-failure` in the build directory. The test covers dry maps, road and boat access at the same crossing, a near miss at a pier, a route to open water for every starting bank, hidden or occupied wharf sites, automatic alignment and the dry entrance. For visual inspection, compare a command view of the lower crossing with the view from a resident on the near bank. Check the planks where they meet both banks, the shoreline under the ramp, and the horizon downstream.
