# Project goal

Build a native isometric real-time strategy game for Medieval, Rome and Greek factions. Give each faction a recognisable settlement, units and economic strengths. The original high-detail battle sets the quality standard for the whole game.

## Player experience

1. Open directly into a multiplayer lobby. A player can host or join by address on a LAN, choose a faction and team, and fill open seats with AI. Keep a single-player skirmish available.
2. Start with a functioning town. Assign workers to wood, food, stone or gold. Show them travel, work, carry loads and return to storage.
3. Place buildings, expand housing, train troops, research upgrades, defend the settlement and repair damage. Support production queues, rally points, groups and formation orders.
4. Exchange goods at markets and protect traders travelling to trading posts or allied markets.
5. Scout through fog, coordinate with allies, break defences and defeat opposing towns. Show clear victory, defeat and rematch options.
6. Zoom from a settlement to a duel. Preserve fast, fluid fighting, believable armour and impacts in the live game. Keep the large battle sandbox for scale and performance testing.

## Quality checks

* Verify a new checkout builds with the checked-in game, engine and TreeGen sources.
* Exercise a complete match including harvesting, construction, trade, combat and victory.
* Compare host and guest state through a match. Exercise a disconnect and confirm that another match can start.
* Inspect a settlement, a worker, a TreeGen grove being harvested and a close fight under the game camera. Check the normal command view and a wide battle too.
* Measure frame time on a stated machine with stated settings. Record any missing manual or hardware checks.

These are the goals for development. [README.md](README.md) describes the features available in a given checkpoint.
