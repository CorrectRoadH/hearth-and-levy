# Playing Hearth & Levy

[Home](../README.md) · [Controls](#town-controls) · [LAN](#playing-together) · [Saving](#continue-a-town) · [First person](#first-person)

## Your first day

1. Run **HearthAndLevy.exe** and click **Quick game**. The workers already have orders for the town centre. Click **Locate** to see the work and click a foundation to check progress. The card follows the site as you turn or zoom the camera.
2. Press **U** to see the four households. They need homes, food and fuel. Open **Build** or press **5** to pick a house. Place it beside a lane with space for its front door. **Fund now** pays up front. **Submit plan** registers the demand while the town gathers supplies.
3. Check **Town** for a paid errand. Press **J** to volunteer someone or select a free worker, press **V** and take the job yourself. After working, check **Accounts** and the family's purse.
4. Add a farm and keep seed for another planting. Use **Work & pay** to raise a bonus if nobody takes a shift. Residents have their own schedules. Use the **Work orders** tab in **Residents** to direct someone.
5. Appoint a leader in **Town**. Set a priority or leave it on **Auto**. See [how the leader chooses sites](streets.md) and [how taxes, rewards and penalties affect households](frontier.md).

## Playing together

![The multiplayer lobby with buttons to host a match or join by address](screens/lobby.webp)

Use the same preview on every PC. Choose **Host on LAN**, open the seats you need and share the host's displayed address and port. On the other PCs, enter that address in **Join by address**, click **Join town**, then choose factions and ready up. The default is TCP port 27770. There are four seats, including the host. You can fill spare seats with AI. Use **Local game** for a solo match.

The [host](../game/src/rts/session.cpp) controls time, visibility, construction, work, trade, meals, births and combat. Guests send orders over TCP. The host checks ownership before applying an order and limits what each guest can see. Each player receives their own household accounts.

Run one of these commands from the repository root. For a LAN game, run the first command on the host and the second on the guest, replacing the example address with the host's address. The third command starts a local town.

```powershell
.\build\bin\Release\HearthAndLevy.exe --host --port 27770
.\build\bin\Release\HearthAndLevy.exe --join 192.168.1.8:27770
.\build\bin\Release\HearthAndLevy.exe --screen town
```

## Continue a town

Use **Escape** to close the current panel, then **Escape** to open Match. Choose **Save town** or **Save LAN town**. Click again to replace an existing save. The host has a separate file for each mode under `%LOCALAPPDATA%\HearthAndLevy\saves`. Keep the hosted file on the host PC. It contains orders from every player.

* For local play, choose **Resume** on the main menu.
* For LAN play, choose **Host on LAN**. Players should join in the original order with the same names, factions, seats and teams. Have everyone ready up, then choose **Resume LAN**. The host verifies the lobby choices. As in a new LAN match, player names are self-reported. Play with people you trust.
* **Escape** cancels the load. The host rebuilds the town from its starting rules and accepted orders, verifies the result, then sends each guest their private view. The restored game starts paused. The host presses **Space** to continue.

Save before anyone disconnects and after all players have left first person. Let queued orders run for a turn first. The current build supports up to six hours of game time including the Muster opening, 500,000 orders and 8,388,608 selected unit IDs across the match. Saves require compatible game builds. Older prototype saves remain in their original folder. The larger map and revised game rules require a fresh match.

## Town controls

| Input | Action |
| --- | --- |
| WASD or middle drag, wheel, Q / E | Move, zoom around the pointer and rotate. Home returns to the town centre. |
| Minimap | Click or drag to travel. Scroll over it to switch between Local (96 m), Region (224 m) and World (512 m). |
| Space, minus, plus, 0 | Pause, slow down, speed up or restore normal time. The host controls ½×, 1×, 2× and 4×. |
| Tab | Hide or show the interface |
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
| Click a house or farm | Inspect the site, then open the chest or choose the next crop |
| 9 or Escape | Help or cancel the current action |

The smaller starts give you eight adults in four households. On Frontier you begin with 64 adults in 32 households. Open Projects to fund homes, workshops and defences. Offer better pay to attract workers or assign someone directly. Contract terms determine who receives goods and wages. Residents can gather for themselves in their own time. An attack raises demand for protection. A forge needs ore, and residents need a kit and training to join the guard.

Houses have beds and limited storage. A delivery from town reserves goods until a resident collects them and enters the house. Recall cancels an errand and returns reserved goods. Residents also go indoors to sleep and change clothes. A day lasts 120 seconds at normal speed. Children mature after three days. The host defaults to eight Life Skill ranks per resident, three per skill and a 35% chance per parent to pass on a rank. Inherited ranks count towards the same limits. Use `--skill-cap 8 --rank-cap 3 --inheritance 35` to adjust these settings.

Farms grow wheat, barley and peas. Cooks reserve seed for another crop. Sheep supply wool for cloth. Prices and demand reflect stock, production, household needs and orders. Each garment keeps its fit, condition, pattern and dye. The inventory uses portraits rendered from the clothing models. TreeGen grows the plants around homes and in fields.

The war council tracks a negotiated truce separately for each rival. The defending town can see the agreed quantity, time remaining and whether the goods are reserved, collected by envoys or returned to stores. A truce ends that raid. Manually issued attack orders stay in force.

## Households and the town watch

Open Households to see food and firewood already at home. Green additions are deliveries on the way. Choose a family to set its target meals per person, nights of fuel, savings and permission to trade. A family can use savings for an urgent meal. Family purses, town funds, public supplies, carried goods and private chests are accounted for separately.

Open Town watch and set a minimum for guards or archers. Auto lets residents respond to danger and pay. A watch shift costs two coins plus the council bonus every 30 seconds. Shared duty can supply a meal when the treasury runs short. An unpaid volunteer can stand down after a day in safety. Trained residents still belong to a household. They eat and leave a civilian job vacant. A guard normally needs a barracks and a kit. During an early raid a town centre can run an emergency drill with a spare kit. An archer needs a range, a kit and six wood. Use Work & pay to adjust bonuses or Residents to assign a particular person.

Patrols favour busy or exposed workplaces. Right-click a completed building in Watch orders to give it priority. Sentries respond to visible attackers and can check the last sighting. Civilians carrying goods seek shelter and retain their original delivery terms. In Roster, select the watch, guards or archers and choose Advance, Patrol or Hold.

In **Projects → Defence**, drag a line on clear, visible ground. Each palisade section costs **4 wood**. A stone wall costs **12 stone** per section. Leave two sections for a **16 wood** timber gate. It snaps to the wall, lets traffic through in peace and closes under threat when the entrance clears. Connect wall runs by starting at an existing end. A line can contain up to 16 new sections.

**Fund now** checks the whole cost first. **Submit plan** reserves the route as one project and lets builders work one section at a time. Foundations are passable until the wall rises. Walls intercept low arrows. Towers can shoot over nearby walls.

## Trade office

Press **T**, or open **Trade office** from the Market. Appoint an eligible resident and build a market. They finish their current shift before taking a new shipment. Choose one policy at home and another for foreign trade. Changing policy or replacing the trader preserves agreed delivery terms.

| Policy | At home | Foreign trade |
| --- | --- | --- |
| Economy | Meet household and town needs. Leave private sales untaxed. | Buy shortages from known suppliers and sell spare stock. |
| Tax | Keep 10% of eligible private sales of at least five coins, rounded down with a one-coin minimum. Food and crops are exempt. | Sell public surpluses while protecting food, seed and construction reserves. |
| Defence | Aim for four spare kits above watch vacancies. Raise demand for building and forging supplies. | Seek kits, stone and ore first. Keep defence materials in town. |

Manual orders have priority. Turn **Automatic shipments** off to dispatch only those orders. Urgent food purchases take precedence over routine automatic trade. The office shows settled imports, exports and tax receipts. The host checks stock, ownership, payment, lot availability and delivery.

## First person

Choose an adult in **Residents** and press **V** or use **Take over trader** in the Trade office. The host must accept the request. A resident carrying a household delivery or being fitted must finish it first. Taking over a resident indoors brings them out through their building's entrance. The town keeps running. In solo play the clock returns to normal speed for direct control and restores the previous speed when you leave. In a LAN game everyone stays on the host's shared clock.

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
