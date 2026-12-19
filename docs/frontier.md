# Frontier

In the lobby choose **Frontier** for a town with 64 adults, 32 households, farms, markets, a forge, barracks and an archery range. Pick a town limit of 80, 120 or 200. The woodland and mining towns start with different supplies. Watch who needs timber or ore before committing your labour to the army.

The host runs the town clock, votes, contracts, combat and deliveries. Everyone in a multiplayer match needs the same build. Each player controls their own town. Guests receive their own household records and the part of the battlefield they can see. See the [LAN instructions and controls](play.md#town-controls).

See [Towns and roads](streets.md) for the effect of leader goals on new districts and the way residents use the town's paths.

## Start with an army

Choose **Muster** for a Frontier game that opens on day 13. The host runs 12 days of growth, production, trade, payroll and training, then gives the watch 24 seconds to reach the field. Watch targets are 42 guards and 18 archers per town. How many actually arrive depends on people, equipment, wages and the route. The town holds back two eligible guards and an archer when available. An ambitious muster can leave your treasury low.

In a local four-town match you and an ally face two opponents. In the LAN lobby the host assigns teams. Your deployed troops hold for orders. **Alt + 1** selects the field army, **Alt + 2** the guards and **Alt + 3** the archers. **Ctrl + right click** advances and engages. **Home** takes you to your town. **G** lets you reduce the watch targets. If a town loses its last adult, a child with a surviving home can still inherit and grow up. Losing every possible heir ends the town. Simultaneous elimination of all teams is a draw.

## Your first day

1. Press **1** and choose **Appoint leader**. Pick an adult. A leader keeps their day job. Familiarity with a trade helps that leader persuade people to take related shifts.
2. Leave the goal on **Auto** to have the leader decide, or pick a priority. The progress bar explains the choice. Click it to visit the related panel. A term lasts one game day, 120 seconds.
3. Choose how to ask for help. Check **Records** to see which families support the leader, who has paid tax and who owes duty. Open **U** to see what a family needs at home.
4. Check the **Town** page for a paid errand. Press **J** to volunteer an eligible resident. Press it again to find the work. In first person, **J** volunteers the person you control.
5. Open **G** for the watch and **Shift + G** for the war council. You can let households petition while keeping the final decision yourself.

### What the leader promises

| Goal | Work that counts | What to check |
| --- | --- | --- |
| Food | Food brought to town stores and meals cooked | Check seed and labour before selling food. |
| Housing | Timber or stone brought in and building shifts finished | Fund projects in **5**. A family needs an actual home. |
| Defence | Arms forged and watch training completed | Directing this goal also aims to staff one in three adults for the term. A shortage of recruits, weapons, wood or wages can leave posts open. |
| Trade | Completed trading trips | Check the trader and the buy and sell orders in **T**. |

Auto considers hunger, danger, shelter, planned work, trade and watch needs. It can choose Defence without ordering a mass enlistment. A completed goal builds trust. A missed deadline hurts it. Changing an unfinished goal keeps the deadline. Replacing the leader passes the promise on. After success you can choose the next term's priority.

### Pay, tax and refusal

| Approach | What happens to a household |
| --- | --- |
| Persuade | Trust and the leader's skills influence whether an adult takes the job. |
| Reward | The treasury can reserve one to five extra coins for an eligible public shift. The family earns them on completion. A cancelled shift returns the bonus. |
| Entrust | Set ceilings for bonuses and tax. The leader starts with persuasion and can offer bonuses if work falls behind, food runs short, defence is urgent or trust is low. |
| Compel | The leader can call a family at most once per day on a funded, eligible shift. A refusal gives the resident time for personal work. Even a successful call costs trust. |

Set **Tax** from 0% to 40% in five-point steps. The host records the rate when the household earns wages or bonuses and collects whole coins daily. Fractional amounts carry forward. Savings and a meal allowance are protected. The trade office's market policy is separate.

Under **Entrust** the leader budgets for watch pay and regular shifts before posting bonuses. The leader reviews tax at collection. A healthy treasury can lower the rate. Low trust or hunger and cold affecting at least a fifth of families can suspend it. Your limit always applies. The panel shows the current offer and tax. A penalty requires choosing Compel yourself. Frontier rivals run their own budgets.

Under **Compel**, choose **Warning**, a **Fine** of up to two spare coins or **Duty** for one extra paid shift. Children, direct assignments and unavailable jobs do not incur penalties. Hunger, cold and poor trust make refusal more likely. Below 40 trust, families favour personal work when safe. Open a household's record to pardon its outstanding duty, or forgive all outstanding duties together. The record keeps earlier payments, refusals and pardons.

### Take a job yourself

Choose a resident and press **V**. Look for the errand on the HUD. Use **J** to take it, then hold **E** while stationary at the work site. Bring town supplies back to stores. **F** gathers for your household. On an escort, keep within nine metres of the cart for at least three seconds and be there when it delivers. The town reserves the reward on acceptance. A successful job pays the family. Abandoned work returns the reserved bonus to the treasury.

## From shortage to battle

A shortfall in food, wood, stone or ore can lead to a petition. Families weigh their own hardship and the deliveries already coming. A family votes for action at 60 pressure. A petition needs more than half the households. The council checks supplies, soldiers, pay, sightings and threats at home before marching.

When a majority of homes miss repeated meals, families can offer their own weapons for a small food expedition. Only one volunteer per household can leave this way. A town with no treasury can owe march pay. The debt follows the resident home and is paid from later revenue. A trade agreement rules out that neighbour as a raid target. A delivery that covers the shortage can end a petition before the force leaves.

* **Ask me** keeps scouting and declaring war separate. Sending a scout when there is no known target leaves the decision to attack with you.
* **Delegate** lets the council act on a majority vote. Watch the household support, supply and troop figures change as work finishes.
* **Defend** recalls expeditions and keeps the watch home.

When another town declares, open **Shift + G**. There are 18 game seconds to review and accept terms if you have the goods. The host sets the goods aside for collection and grants a two-day truce between the towns. Fighting carries its own risks. Raiders must reach a store, take what is there and survive the journey back. A carrier can take at most six units.

Use **G** to set watch minimums. Hold **Shift** to change a minimum by five. Select a force from the roster and use **Ctrl + 1** through **Ctrl + 4** to store groups. **Alt** with the same digit selects the survivors. Repeat to centre on them. Choose a formation with **F1** through **F4**. Use **Ctrl + right click** to advance and engage. **X** stops movement. **Ctrl + R** recalls the group. **R** stands it down. Leave space for civilians and carts when building walls.

## Local examples

Run from the Release directory. **Space** resumes a paused game. These examples fast-forward the live simulation from a seed. Changing the map, number of rivals, policies or orders can change the result.

```powershell
.\HearthAndLevy.exe --screen town --map frontier --rivals 3 --seed 913 --leader reward --tax 10 --panel leader
.\HearthAndLevy.exe --screen town --map frontier --rivals 3 --seed 913 --leader compel --penalty duty --tax 30 --time 365 --panel leader --paused
.\HearthAndLevy.exe --screen town --map frontier --seed 925 --time 209 --panel war --paused
.\HearthAndLevy.exe --screen town --map frontier --rivals 3 --leader entrust --tax 15 --panel leader
.\HearthAndLevy.exe --screen town --map muster --seed 913 --paused
.\HearthAndLevy.exe --screen town --as worker --panel errand --time 5
```

For a local military start, add `--goal defence` to a game with a leader. Add `--delegate` to allow your war council to launch expeditions. In multiplayer set policies in town after joining. Players can change their own orders while the host checks ownership, eligibility and available funds.

## Repeatable checks

Build with `BUILD_TESTING=ON`. Run [CTest](../README.md#build-and-run) first. These longer checks are optional and run from the same Release directory.

```powershell
.\test_civic_policies.exe 5 8 912 --tax 10
.\test_civic_policies.exe 5 8 912
.\test_frontier_sweep.exe 128 900 8
.\test_frontier.exe --long 913 3600
.\test_field_armies.exe --full 913
.\test_battle_scale.exe --loopback
```

The first two commands compare leadership across the same starting seeds at common and varying tax settings. Entrust treats the rate as a ceiling. Compare the assessed rate and the actual tax paid separately. The sweep pairs ordinary and abundant supplies, with one CSV row per match. The long game exercises four towns. The field test builds a force through actual training, supplies and orders over loopback. The last check puts 800 combatants straight into a stress fixture. It measures simulation and replication under load. It does not measure rendered frame rate.
