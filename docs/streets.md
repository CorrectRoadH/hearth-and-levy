# Towns and roads

On a new map, follow the cart tracks out of town to find the trade routes. On the way back, look for the main gate, the market green and the narrow paths that turn off towards the houses. The playable ground is 512 m by 512 m. On [Estuary](estuary.md) three bridges carry carts across a river that widens into the sea.

![Plains on day 30, with a palisade around the keep and its streets, fields behind and builders enclosing a new ward at the west gate](screens/plains.webp)

*Day 30 on Plains, seed 913, against one easy rival. This town grew from eight adults to 58 adults in 29 households. The population counter also includes children.*

## How a town grows

On Plains, Ridge, Crossroads and Estuary eight founders arrive with supplies for a hall and two cottages. The first pickers, woodcutters and miners have nearby sources. Mining still requires a working mine. In [Frontier](frontier.md) the town already has a network of workshops, housing lanes and fields. A timber town and a mining town have different local supplies.

The road from the gate divides at the keep. Follow one side of the common to the market and cottages. The other side leads towards the farm track. A shorter lane behind the market connects the workshops and field entrances to the houses. Early settlements reserve these routes when choosing plots. The ground stays in meadow until a building needs the next stretch of road.

The planner groups plots along each side of a street. Front doors face the lane, guard buildings favour the approach and farm buildings face their headlands. New markets favour junctions that would shorten trips for households furthest from a shop. A busy street can attract a shop even if the next plot lies a little further from the keep. Crowded ground, danger and the position of an ore seam can change the choice.

Appoint a leader and use the existing goal to influence the next automatic sites. Leaving the goal on **Auto** lets the leader choose a priority. The goal does not move buildings you already have.

| Current goal | How it affects new sites |
| --- | --- |
| Housing | Fills gaps near neighbours and protects residential frontage. |
| Trade | Favours shops near busy junctions and workshops near the first market. |
| Food | Groups fields near one another and protects land on the farm side. |
| Defence | Brings the watch towards the entrance and favours safer ground for civilian sites. |

To choose the exact location, place a project or submit a plan. The host checks the site, reserves and funding. The placement ring turns red if a new foundation would cover the walking space at a neighbour’s door. The leader checks the same space before filling a gap. When a foundation goes down, its entrance gets a path to a reachable older lane or public road. An isolated outpost beyond a short walk of the network can stand on its own. Workers still have to reach the site and build it.

## Growing the defences

The host surveys the perimeter before selling the first plot. The survey follows the main road, two farm roads and the far side of the residential quarter. Builders leave room inside the line for houses, shops and workers passing behind the wall. Additional farms can lie beyond the field gates. A line on the survey has no collision or protection until residents actually build there.

Once the town can feed its population and has a market and a farm, the watch can commission a gate with short wings of timber palisade. Crews finish the paid stretches before extending them. A tower covers the road when stone and wood are available. The first curtain returns around the town through four gates. When the population reaches 26, or 88 in Frontier, another ward opens along the road beyond the rear gate. Building homes or shops there yourself can bring that forward. Once the core is enclosed, the watch can enclose the new streets too, keeping the old gate between districts.

| Survey | Core including four gates | Both wards including five gates |
| --- | ---: | ---: |
| Founding villages | 90 sections | 129 sections |
| Frontier | 124 sections | 173 sections |

The **Defence** goal lets builders take on longer stretches. A pledge to builders helps attract volunteers. The market requests timber for the coming stretch. After the first day and the first funded gate, an appointed leader with a directed Defence goal can offer additional woodcutting shifts in a large town. The host counts meals already in homes towards each family's next meal. Another household's private surplus stays private. Shortages, a military emergency or an explicit project can pause expansion. A player who lays a defensive line first keeps control of the route. The host respects those works when looking for new house and market sites.

## Attacking a gate

Select at least three available trained soldiers in **Field orders** and choose **Build ram**. Without an armoury, use **Plan armoury** first. The town pays 130 wood and 70 gold for the carriage. The three nearest eligible soldiers walk to an available armoury. Assembly takes 28 seconds of game time once all three arrive. The crew keep their equipment and their places in their households.

Click the carriage or select one of its crew. Use the usual field commands to march, attack a visible gate or advance with an escort. **Stand down** disbands the crew and dismantles the carriage. Cancelling during construction returns just the unworked portion of the materials and funds at a surviving armoury. If the ram is destroyed, surviving crew return to the ground.

The host processes the purchase, assignment, assembly and strikes. Only the owning player receives the names of the occupants and progress at the armoury. An opponent with sight of the ram sees a crew in its public colours.

## Walking through town

Residents favour established paths on ordinary trips. They can cross open ground when the detour is too long. Short steps around the workplace, urgent orders and attacks use direct routes. A path changes the route an NPC chooses. It gives no speed bonus.

The packed gravel at the keep leads to a cart road. On quieter branches, grass grows between the wheel ruts. The verges follow the ground through bends and between map tiles. Residents gradually widen and darken the paths they use. A passing trader counts twice. Standing in a doorway leaves no wear. A cart can take a longer route when a narrow gap would fit only a pedestrian.

The host lays out the roads and handles movement. Public trade routes depend on the map and seed. Each guest receives the branches in their own town and fully visible approaches to scouted buildings. Housing paths meet the same door used to enter the house. A farm's planting and harvest stations follow the direction of its rows.

## Design and checks

Historic England describes [lanes leading off Boston's market place](https://historicengland.org.uk/images-books/publications/boston-lincolnshire/boston-lincolnshire#page=22). The [Wallingford conservation appraisal](https://www.southoxon.gov.uk/wp-content/uploads/sites/2/2022/11/Wallingford-Conservation-Area-Appraisal.pdf#page=28) describes narrow street frontages with access from lanes at the rear. Those arrangements inspired the shared market approach and quieter side lanes. District priorities, distances and walking costs are gameplay choices.

The host charges 10 for a road cell, 12 for the verge and 15 for open ground, with diagonal costs scaled to the longer step. It measures clearance from the centre of each one-metre tile. Pedestrians need 0.32 m beyond an obstacle, carts need 0.54 m, and a siege carriage needs 0.90 m. A change to the navigation map invalidates cached routes. A new foundation must keep the neighbour's entrance clear, including the first 1.8 m of a household path.

Each local path uses at most 12 points. The host sends a count byte and four bytes per point, with coordinates in units of 1/128 m. Two bits of the count byte carry the visible wear grade. The host samples movement once a second per street, stops counting after 96 passes and keeps the raw counts private. Streets and wear under fog stay out of a rival's snapshot.

Run `ctest -C Release -R "landscape|walls|frontier|survival|recovery|battle_scale" --output-on-failure` in the build directory. For a wider sweep, run `.\bin\Release\test_landscape.exe 100` to check 1,500 starts across the five maps and three seat counts.

Run `.\bin\Release\test_landscape.exe --curtain` to follow a funded building campaign. The test gives the council a treasury, appoints a leader and issues orders through the host. Residents still have to build the actual wall, keep the roads open in peace and stop an attacking ram. This isolates the layout and gate behaviour from the time needed to earn the construction budget.

Run `.\bin\Release\test_landscape.exe --growth 2187` to follow 12 days of autonomous development on Plains and Frontier. Add a day count, as in `.\bin\Release\test_landscape.exe --growth 2187 32`, to check denser infill as the towns grow. The test checks access to the common and guest replication every day. It reports peak population, the share of worker travel on streets, wear grades and straight-line centre-to-centre distances to the nearest working market. For visual inspection, follow a worker from their house to the market at command height and in first person.
