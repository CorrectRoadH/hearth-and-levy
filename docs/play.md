# Playing Hearth & Levy

[Home](../README.md) · [Rivals](#rivals) · [LAN](#playing-together) · [Saving](#continue-a-town) · [Settings](#settings) · [Controls](#town-controls) · [First person](#first-person)

## Your first day

1. Start the game and click **Quick game**. **How to play** in the main menu and in the match menu sums up what follows. The workers already have orders for the town centre. Click **Locate** to see the work and click a foundation to check progress. The card follows the site as you turn or zoom the camera.
2. Press **U** to see the four households. They need homes, food and fuel. Open **Build** or press **5** to pick a house. Place it beside a lane with space for its front door. **Fund now** pays up front. **Submit plan** registers the demand while the town gathers supplies.
3. Check **Town** for a paid errand. Press **J** to volunteer someone or select a free worker, press **V** and take the job yourself. After working, check **Accounts** and the family's purse.
4. Add a farm and keep seed for another planting. Use **Work & pay** to raise a bonus if nobody takes a shift. Residents have their own schedules. Use the **Work orders** tab in **People** to direct someone.
5. Appoint a leader in **Town**. Set a priority or leave it on **Auto**. See [how the leader chooses sites](streets.md) and [how taxes, rewards and penalties affect households](frontier.md).

## Rivals

Set easy, normal or hard beside **AI rivals** before a local game. A host clicks a seat in the lobby to change its level. The levels differ in how rivals plan. They gather, build and train by the same rules as you.

| | Easy | Normal | Hard |
| --- | --- | --- | --- |
| First raid for goods | from day 16 | from day 12 | from day 9 |
| Marches on your town centre | never | from day 28 | from day 18 |
| Ends a trade pact with you | never | from day 24 | from day 6 |

* **Raids** come for food, timber, stone or ore. Whoever marches names a price first. Pay it for two days of peace, or meet them at the gate.
* A **storm** aims at the town centre itself and offers no terms. The town sends soldiers with a battering ram once its scouts think the attack can succeed. Swords stop a ram. Arrows hardly scratch it.
* A **trade pact** keeps the peace. A rival who has grown strong ends it and tells you so first.
* On **Frontier**, scarce timber and ore set the towns against each other, whatever their level.

A side wins when no rival town is left standing. A town falls with its centre. The result page then shows how the towns did and offers a rematch. **Surrender** in the match menu gives up your town while the match goes on for the others.

## Playing together

Everyone needs the same version of the game. Windows and Linux computers can share a match.

![The multiplayer lobby with buttons to host a match or join by address](screens/lobby.webp)

1. One player chooses **Host on LAN**, opens the seats and shares the displayed address. **Copy** puts it on the clipboard. Windows asks once whether the game may accept connections. Allow private networks.
2. The others enter that address in **Join by address** and click **Join town**. The default is TCP port 27770.
3. Choose factions and ready up. The host sets teams, fills spare seats with AI and begins the match. There are four seats, including the host.

Press **Enter** to write to the others and **Tab** to switch between everyone and your allies. If somebody leaves, the council of their town takes over and the match goes on.

The [host](../game/src/rts/session.cpp) controls time, visibility, construction, work, trade, meals, births and combat. Guests send orders over TCP. The host checks ownership before applying an order and limits what each guest can see. Each player receives their own household accounts. Names are self-reported and the connection is not encrypted. Play with people you trust on your own network or over a VPN.

You can also start from a terminal in the folder of the game. Replace the example address with the host's.

```powershell
.\HearthAndLevy.exe --host --port 27770
.\HearthAndLevy.exe --join 192.168.1.8:27770
.\HearthAndLevy.exe --screen town --map ridge --rivals 2 --level hard
```

On Linux, use `./HearthAndLevy` with the same options. `--help` lists them.

## Continue a town

Press **Escape** until **Match** opens and choose **Save town**. Every save gets its own entry under **Saved towns**, with the map, the day and the time you saved. The game also keeps the last three automatic saves, one every five minutes unless you change that under **Settings → Game**, and one when you leave a running match.

* **Local game:** choose **Continue** in the main menu for the newest town, or pick another under **Saved towns**.
* **Hosted match:** choose **Host again** under **Saved towns**. A lobby opens with the seats of that match. Players return to their towns under the names they had. If someone is missing, you can go on without them. Their council then takes over for good.

The host rebuilds the town from its starting rules and all accepted orders, then checks the result against the save. A long match takes a little while. **Cancel** stops it. The town starts paused. Press **Space** to go on.

A save belongs to one version of the game. Version 1.0 leaves saves of the Alpha and the previews untouched but cannot open them. Keep the old game for those. Windows and Linux can open each other's saves. A saved match holds up to six hours of game time and 500,000 orders. A hosted save stays with the host, because it contains the orders of every player.

**Settings → Game → Open folder** shows the files.

| System | Folder |
| --- | --- |
| Windows | `%LOCALAPPDATA%\HearthAndLevy` |
| Linux | `$XDG_DATA_HOME/hearth-and-levy`, usually `~/.local/share/hearth-and-levy` |

Settings, the log of the last start and the `saves` folder are all there. Deleting the folder resets the game.

## Settings

Open **Settings** in the main menu or in the match menu. A local match waits meanwhile. Every page can be set back to its usual values.

![The graphics settings with quality, render resolution, light samples and graphics card](screens/settings.webp)

| Page | What you can change |
| --- | --- |
| Display | Fullscreen, window size, vertical sync and a frame limit |
| Graphics | Quality from Low to Ultra, or render resolution and light samples one by one. Pick a graphics card if the computer has several. |
| Interface | Language, size, hints, reduced motion and side colours for colour-blind players |
| Controls | Look speed, inverted look, field of view, camera speed and scrolling at the edges of the screen |
| Keys | Every key for the town and for first person. A key that is already taken changes places. |
| Game | Automatic saves, pausing while you use another program, and your files |
| About | Version, graphics card, licences and privacy |

The first time you start the game, it measures the main menu and lowers the quality until your graphics card keeps up. If the picture still stutters, lower **Render resolution** first. Text and icons stay sharp.

The game speaks English and Simplified Chinese, and starts in the language of your computer if it can. Players of one match can use different languages. Names and chat take only Latin letters.

## Town controls

These are the usual keys. You can change them under **Settings → Keys**, and the hints in the game follow your choice.

| Input | Action |
| --- | --- |
| WASD or middle drag, wheel, Q / E | Move, zoom around the pointer and rotate. Home returns to the town centre. |
| Minimap | Click or drag to travel. Scroll over it to switch between Local (96 m), Region (224 m) and World (512 m). |
| Space, minus, plus | The host can pause and cycle through ½×, 1×, 2× and 4×. On LAN, switching to 1× starts a vote. |
| 0, Y, N | Request 1×, approve or decline. These keys work in both views. |
| Tab | Hide or show the interface |
| Enter | Write to the other players. Tab switches between everyone and your allies. |
| F11 or Alt + Enter | Fullscreen or window |
| Click a line in the news | Go to the place where it happened |
| 1, 2, 3 | Town, People, Work & pay. Use Town to appoint a leader and choose goals, pay, taxes and penalties. |
| J | Volunteer for a town errand. In command view, press again to locate it. |
| 4, 5, 6 | Trade, Build, Accounts |
| I or 7 | Inventory. Choose town stores, personal items or a family chest. Right-click a stack to set a quantity and destination. |
| 8 | Clothing. Choose a garment, cut, pattern and dye for a resident. |
| L | Life skills, including inherited ranks and remaining capacity |
| U or the population counter | Household supplies, shopping preferences and savings |
| B, Ctrl + A, M | Open Field orders, select every adult or muster the selection with personal arms |
| Right click | Move on ground, work at a resource or building, or attack a visible enemy |
| G | Watch orders, patrol priorities and the roster. Hold Shift to change a minimum by five. |
| Shift + G | War council, household petitions and incoming demands |
| Ctrl + 1–4, Alt + 1–4 | Save or recall a group. Recall again to centre the camera. |
| F1, F2, F3, F4 | Line, column, square or loose formation when available |
| T | Trade office, appointments and trade policies |
| V | Take control of the selected resident or return to town |
| Ctrl + right click | Advance and engage, including from the minimap |
| P then click, H, X | Patrol, hold or stop where you are. Militia stay under your orders. |
| R, Ctrl + R | Stand down and return issued equipment, or recall to town while staying mobilised |
| Click a house or farm | Inspect the site, then open the chest or choose the next crop |
| F | Follow the selected resident with the camera |
| 9 | Show the controls |
| Escape | Cancel the current action, close a page or open the match menu |

The smaller starts give you eight adults in four households. On Frontier you begin with 64 adults in 32 households. Open **Build** to fund homes, workshops and defences. Offer better pay to attract workers or assign someone directly. Contract terms determine who receives goods and wages. Residents can gather for themselves in their own time. An attack raises demand for protection. A smith needs materials to make weapons. A guard needs an actual weapon and training.

Houses have beds and limited storage. A delivery from town reserves goods until a resident collects them and enters the house. Recall cancels an errand and returns reserved goods. Residents also go indoors to sleep and change clothes. A day lasts 120 seconds at normal speed. Children mature after three days. The host defaults to eight Life Skill ranks per resident, three per skill and a 35% chance per parent to pass on a rank. Inherited ranks count towards the same limits. Use `--skill-cap 8 --rank-cap 3 --inheritance 35` to adjust these settings.

Farms grow wheat, barley and peas. Cooks reserve seed for another crop. Sheep supply wool for cloth. Prices and demand reflect stock, production, household needs and orders. Each garment keeps its fit, condition, pattern and dye. The inventory uses portraits rendered from the clothing models. TreeGen grows the plants around homes and in fields.

The war council tracks a negotiated truce separately for each rival. The defending town can see the agreed quantity, time remaining and whether the goods are reserved, collected by envoys or returned to stores. A truce ends that raid. Manually issued attack orders stay in force.

## Research

Open **Build** and choose **Research**. A workshop studies one subject at a time while the town pays with stone, timber and coins. Begin with the **Town charter**. It opens the five subjects marked with a star.

| Subject | Studied at | Cost | Effect |
| --- | --- | --- | --- |
| Town charter | Town centre | 40 stone, 40 coins | Opens five crafts and wins six trust |
| Crop rotation | Farm | 30 wood, 20 coins | Fields and berries are gathered 40% faster |
| Frame saw | Town centre | 40 wood, 20 coins | Trees are felled 40% faster |
| Masonry * | Town centre | 70 stone, 25 coins | Buildings take four less damage from every hit |
| Tempered steel * | Smithy | 40 wood, 45 coins | Swords and spears strike four harder |
| Reinforced mail * | Smithy | 30 wood, 50 coins | Soldiers in a coat gain two armour |
| Fletching * | Archery range | 55 wood, 30 coins | Bows gain three damage and two metres of range |
| Merchant guild * | Market | 35 wood, 50 coins | Carts carry half as much again |

You can give up a study and get back what has not been used yet. Rival towns study too.

## Taking the field

Select one person and click **Orders**, or drag a group. **Ctrl+A** also selects people indoors. Open **B** and choose **Civilians** to leave the watch at its post. Direct orders interrupt current work and can cost a family trust. A fishing crew must reach shore before carrying out a new land order.

* **Right-click an enemy** for an immediate attack. **Attack** also takes a ground point for an advance. An empty-handed adult can fight. Someone attacked at close range may strike back once and resume walking.
* **Fists** leaves the hands free. **Clubs** uses an existing club or one wood per person. **Stones** uses loose throwing stones or splits one stone per pouch of six. Wait for the collection and preparation to finish. A fresh order can interrupt it. When the last stone leaves the hand, the next attack is a punch.
* **Set rally flag** in Field orders marks where newly armed people and a raised militia gather. The small cross takes the flag down.
* **M** calls up a militia with personal equipment. **Sword**, **Spear** and **Archer** need an appropriate yard or armoury and time to train. **Scout** gives a better view of the road ahead. Select **Armoury** to buy, borrow or commission individual weapons, shields and coats. Household purchases go to the chest.
* To breach a wall, build an armoury and select three available soldiers. **Build ram** spends 130 wood and 70 coins. The crew walks to the yard to assemble the ram. Select a crew member to move it and attack a gate. A ram needs a wider lane than a person.
* **Ctrl+R** brings the force home. **R** ends service. Residents keep their own arms and unthrown stones. Town loans are available again after someone returns them to a store.

## Households and the town watch

Open Households to see food and firewood already at home. Green additions are deliveries on the way. Choose a family to set its target meals per person, nights of fuel, savings and permission to trade. A family can use savings for an urgent meal. Family purses, town funds, public supplies, carried goods and private chests are accounted for separately.

Open Town watch and set a minimum for guards or archers. Auto lets residents respond to danger and pay. A watch shift costs two coins plus the council bonus every 30 seconds. Shared duty can supply a meal when the treasury runs short. An unpaid volunteer can stand down after a day in safety. Trained residents still belong to a household. They eat and leave a civilian job vacant. A guard normally trains with a sword or spear. During an early raid a town centre can run an emergency drill with a spare weapon. A range can make a bow from six wood. Use Work & pay to adjust bonuses or People to assign a particular person.

Patrols favour busy or exposed workplaces. Right-click a completed building in Watch orders to give it priority. Sentries respond to visible attackers and can check the last sighting. Civilians carrying goods seek shelter and retain their original delivery terms. In Roster, select the watch, guards or archers and choose Advance, Patrol or Hold.

In **Build**, choose **Defence** and drag a line on clear, visible ground. Each palisade section costs **4 wood**. A stone wall costs **12 stone** per section. Leave two sections for a **16 wood** timber gate. It snaps to the wall, lets traffic through in peace and closes under threat when the entrance clears. Connect wall runs by starting at an existing end. A line can contain up to 16 new sections.

**Fund now** checks the whole cost first. **Submit plan** reserves the route as one project and lets builders work one section at a time. Foundations are passable until the wall rises. Walls intercept low arrows. Towers can shoot over nearby walls.

## Trade office

Press **T** or choose **Trade → Trader**. Appoint an eligible resident and build a market. They finish their current shift before taking a new shipment. Choose one policy at home and another for foreign trade. Changing policy or replacing the trader preserves agreed delivery terms.

| Policy | At home | Foreign trade |
| --- | --- | --- |
| Economy | Meet household and town needs. Leave private sales untaxed. | Buy shortages from known suppliers and sell spare stock. |
| Tax | Keep 10% of eligible private sales of at least five coins, rounded down with a one-coin minimum. Food and crops are exempt. | Sell public surpluses while protecting food, seed and construction reserves. |
| Defence | Reserve weapons and materials for the watch. | Seek swords, stone and ore first. Keep defence materials in town. |

Manual orders have priority. Turn **Automatic shipments** off to dispatch only those orders. Urgent food purchases take precedence over routine automatic trade. The office shows settled imports, exports and tax receipts. The host checks stock, ownership, payment, lot availability and delivery.

## Neighbours and the town court

Open **Trade → Neighbours**. Both towns must agree to free trade. Choose **Stay home**, **Visits** or **Settlement** for travel. A scout's report records the last known position. The host keeps each rival's private inventory hidden.

Review cases in the **Town court**. A pardon cancels a debt. Collection protects money for meals. Repeat misconduct or overdue debt may permit exile. The town protects its leaders, sole carers and last resident. Return loans first. Exile is permanent. An outcast can join a band, shelter at a camp and raid another town or come back to yours.

On [Estuary](estuary.md), choose **Build → Fishing** to place a wharf and follow its crew.

## Hero mode

Choose **Hero mode** in the lobby or start the game with `--screen town --hero`. It needs hardware ray tracing. On LAN each human can choose a role independently before readying up. The council runs a Hero player's town. Your character is a real resident with a household, possessions and obligations. Use **V** to survey the area or return to that person.

* **B** opens the journal. Use **E** for public work, **F** for personal gathering, **J** to volunteer and **R** to inspect a workplace.
* With the journal open, **G** cycles usable personal weapons and empty hands. **K** uses one private timber to shape a club. **P** turns one stone into six missiles. Complete outstanding work and return any loans first.
* Press **L** in the journal and confirm with **Enter** to leave permanently. Your possessions come with you. The household purse, the town's stores and its view of the map stay behind.
* As an outlaw, hold **E** to gather wood, berries or stone. Find a clearing beyond town, use **C** to pitch camp for four timber, then hold **E** to build it. At the camp, **E** stores supplies or lets you eat. **R** offers a volunteer two portions of stored food. An eligible resident must exist and make the journey.
* **1** calls followers to you, **2** holds position, **3** advances in the direction you face, **4** recalls the band to camp and **5** lets the band raid independently. A surviving member can take the lead if the leader falls.

### Shared time on LAN

If the host runs at 4×, everyone stays at 4× when someone takes control or returns to the map. A 120-second day takes 30 real seconds. Combat, travel and work advance on the same clock. Press **0** in either view to propose normal speed. The proposer counts as a yes. Every other connected human, including the host, must press **Y** within 20 real seconds. **N**, a disconnect, a timeout or another speed change cancels the proposal. AI seats have no vote. Voting also works while paused.

## First person

Choose an adult in **People** and press **V** or use **Take over trader** in the Trade office. The host must accept the request. A resident carrying a household delivery or being fitted must finish it first. Taking over a resident indoors brings them out through their building's entrance. The town keeps running. In solo play the clock returns to normal speed for direct control and restores the previous speed when you leave. In a LAN game everyone stays on the host's shared clock.

| Input | Action |
| --- | --- |
| Mouse, W A S D, Shift | Look, walk and sprint |
| Hold E while stationary | Work at a site, build, repair, sow, harvest, shear, cook, craft or train. Face the plant, sheep, field or workplace and follow the prompt. |
| Tap E | Pick up an approved shipment at a market, exchange cargo at the post, deliver a load or step outside after resting. |
| Hold F while stationary | Gather wild resources for personal use |
| R at a building | Open its counter. Use the wheel or left and right arrows to browse. The card shows what E, F and Q do on that page. Press R or Escape to close it. |
| Left click | Punch, swing a club or strike with a weapon. Use A or D to direct a cut. Hold and release for a power attack. |
| Q with a sword | Thrust. A well-timed parry opens a short window for a cheaper riposte. An open building counter uses its own Q action. |
| Right mouse button | Guard, or lower a wound-up strike to feint. Time the block to parry. Attack while guarding with a shield to bash. |
| Stones | Hold left to aim and release to throw. Cancelling keeps the stone. |
| Bow | Hold left to draw and release to shoot. Right cancels the draw. Aim above distant targets. |
| Tab | Toggle control hints |
| V, or Escape with the counter closed | Return to the strategy view and resume the resident's schedule |

Stand still and face a finished building. At a **market**, press **R** to buy and sell with the household purse. Press **Q** to switch to town freight for the same good. An import carries public coins out and goods home. An export reverses the trip. Follow the compass and press **E** at both stops. Returning public loads can go to any completed store in your town. A private delivery keeps its own address.

At **town stores** you can take one item or donate one from your bag. At the **tailor**, press **R** then **Q** to choose a garment. The quoted price caps the order. A tailor still needs the materials and the household must be able to afford the fitting. If you stay in control, collect the finished piece in your wardrobe at home.

Use your **home** counter to store goods, stock the pantry, change clothes or rest. You can also shelter in a tower or town centre. The camera looks out from the entrance while the resident rests inside. Press **E** to leave. To leave military service, use **Stand down** at the training yard or town centre. The armour returns to its owner.

The host decides movement, work, stamina, hits and arrow impacts. A guest sends look direction, buttons and counter requests. Leaving first person preserves cargo ownership and any outstanding shipment. Losing focus releases the mouse. The host clears stale input and returns the resident to their schedule on timeout or disconnect.

First person uses hardware ray tracing for the entire scene, including terrain, TreeGen plants, buildings, people and equipment. It requires hardware ray queries. The overhead camera retains its own rendering mode and works without them. High quality uses three primary samples per pixel in first person. The clock controls sunlight, building lamps and sleeping hours in both views. Only visible fixtures contribute light.

Run these examples in the folder of the game to try a local role. The town must supply and train a guard or archer before the camera can enter that role.

```powershell
.\HearthAndLevy.exe --screen town --as worker --time 145
.\HearthAndLevy.exe --screen town --as guard --time 775 --look 114 -6
.\HearthAndLevy.exe --screen town --as archer --look -51 -13
.\HearthAndLevy.exe --screen town --as trader --look -45 -38
```
