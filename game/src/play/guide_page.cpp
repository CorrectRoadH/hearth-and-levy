#include "council.hpp"

namespace battle::rts {
using namespace ink;

namespace {
struct Advice {
  std::string_view title, text;
};
struct Topic {
  std::string_view name;
  Mark symbol;
  std::string_view heading;
  std::span<const Advice> list;
};
constexpr Advice day[]{
    {"Look around", "Move with [W] [A] [S] [D], zoom with the wheel and turn with [Q] and [E]. [Home] brings you back."},
    {"Watch the first work", "Your people already build the town centre. Click a foundation to see who works there."},
    {"Give every family a home", "Open Build with [5] and place a house beside a lane. Fund it now or submit a plan."},
    {"Keep the pantry full", "Farms feed the town. Cooks need grain and firewood. The top bar turns red when stock runs short."},
    {"Pay for what matters", "Work & pay raises the bonus of a job nobody wants. People choose their own shifts."},
    {"Appoint a leader", "A leader sets goals and finds helpers while you look after the rest."},
    {"Take your time", "[Space] pauses. Press [-] or [+] to change the pace. A day lasts two minutes at normal speed."}};
constexpr Advice people[]{
    {"Everyone has a life", "Residents work, eat, sleep, trade and raise children. Open People with [2] to meet them."},
    {"Families keep their own books", "Food, fuel, coins and clothes belong to a household. Open Homes with [U] to see who lacks what."},
    {"Skills grow with practice", "Children inherit part of what their parents learned. Life skills are under [L]."},
    {"Clothes and tools", "The tailor fits garments to one person. Arms from the town are loans and come back after service."},
    {"Errands", "Families ask for help and pay for it. [J] sends a volunteer."},
    {"Trust", "Fair pay, full stores and kept promises earn trust. Forced work and fines cost it."}};
constexpr Advice trade[]{
    {"Plan the town", "Homes want lanes, workshops want supplies nearby and walls want a gate. [5] shows what you can afford."},
    {"Goods have to be carried", "A workshop runs when its materials arrive. Short ways make a rich town."},
    {"Your market", "Buy what is missing and sell what is left over with [4]. Prices follow stock and demand."},
    {"A trader on the road", "Appoint one with [T]. Shipments travel in person and can be robbed."},
    {"Research", "Open Build with [5] and choose Research. Workshops study better tools, arms and walls for the town."},
    {"Fish", "On Estuary, a wharf sends boats out. A crew has to come ashore before it can do other work."}};
constexpr Advice war[]{
    {"The watch", "Set how many guards and archers stand ready with [G]. They patrol, eat and draw pay."},
    {"Call people to arms", "Select people and press [M]. They gather at your flag if Orders has one. [R] sends them home again."},
    {"Move and fight", "Right-click to move or attack. Hold Ctrl to advance and engage on the way."},
    {"Groups", "Ctrl + 1 to 4 keeps a group and Alt + 1 to 4 brings it back. F1 to F4 set the formation."},
    {"Walls and gates", "Drag a palisade or a stone wall. Leave room for a gate, which opens for your people."},
    {"The war council", "Shift + [G] shows threats, demands and what your households think about a raid."},
    {"Winning", "A side wins when no rival town is left standing. Losing the town centre ends a town."}};
constexpr Advice rivals[]{
    {"Choose their level", "Set easy, normal or hard beside AI rivals before a local game. A host clicks the seat."},
    {"Raids", "Small bands come for your timber and stone. Guards, archers and towers send them home."},
    {"Terms", "Whoever wants your goods names a price first. Pay it for two days of peace, or fight."},
    {"Storms", "Later a normal or hard rival marches on the town centre itself and offers no terms."},
    {"The battering ram", "It breaks gates and walls but moves slowly. Meet it with swords. Arrows hardly scratch it."},
    {"Trade pacts", "A signed pact keeps the peace. A rival who has grown strong ends it and tells you so."},
    {"Frontier", "Here scarce timber and ore set the towns against each other, whatever their level."}};
constexpr Advice eyes[]{
    {"Step into someone's shoes", "Select a resident and press [V]. The same key brings you back to the town."},
    {"Move", "Walk with [W] [A] [S] [D] and sprint with Shift. The mouse looks around."},
    {"Work", "Face the work and hold [E]. Hold [F] to gather for yourself."},
    {"Fight", "Click to strike, hold for a heavy blow. The right button guards. Archers hold to draw."},
    {"Doors", "[R] at a building opens the counter to eat, buy, store and borrow."},
    {"Hero mode", "Live as one person. Serve the town, or leave it with [L] from the journal and lead a band."}};
constexpr Advice together[]{
    {"Host a match", "Choose Host on LAN and pass on the address. Up to four towns share one map."},
    {"Join a match", "Enter the address of the host. Everyone needs the same version of the game."},
    {"Sides", "The host sets teams. Towns on one side share what they see and win together."},
    {"Talk", "Enter writes a line. Tab switches between everyone and your allies."},
    {"Shared time", "The host sets the pace. 0 asks for normal speed, Y agrees and N declines."},
    {"Go on another day", "The host saves the match. Everyone returns under the same name and gets their town back."},
    {"Someone has to leave", "The council of that town takes over, and the match goes on."}};
constexpr Topic topics[]{{"First day", Mark::Castle, "Found a town", day},
                         {"People", Mark::Person, "Look after your people", people},
                         {"Trade", Mark::Coin, "Build and trade", trade},
                         {"Defence", Mark::Shield, "Defend and attack", war},
                         {"Rivals", Mark::Swords, "Know your neighbours", rivals},
                         {"On foot", Mark::Eye, "See it through their eyes", eyes},
                         {"Together", Mark::Flag, "Play with others", together}};
}  // namespace

// An introduction for the first evening, with the keys this player chose.
void Council::guidePage() {
  constexpr float wide = 1040, high = 672, menu = 228;
  const Box area = sheet(wide, high, Mark::Info, "How to play");
  guideTopic = std::clamp(guideTopic, 0, int(std::size(topics)) - 1);
  for (int i = 0; i < int(std::size(topics)); ++i) {
    const Box tab{area.x + 24, area.y + 102 + float(i) * 50, menu - 24, 44};
    const bool active = guideTopic == i;
    if (active || tab.has(mouse))
      g.rect(tab, active ? gold : blue, active ? .98f : .7f);
    if (active)
      g.fade(tab, 0xb18142, .32f, true);
    g.mark(topics[i].symbol, {tab.x + 24, tab.centre().z}, 21, active ? dark : brass);
    g.text(tab.x + 48, tab.centre().z, topics[i].name, active ? dark : cream, Font::Button);
    hit(tab, [this, i] { guideTopic = i; });
    hits.back().label = topics[i].name;
  }
  g.rect({area.x + menu + 14, area.y + 102, 1, high - 180}, line, .4f);
  const auto& topic = topics[guideTopic];
  const float left = area.x + menu + 40, room = wide - menu - 74;
  g.text(left, area.y + 118, topic.heading, gold, Font::Heading);
  float y = area.y + 160;
  for (const auto& advice : topic.list) {
    g.text(left, y, advice.title, cream, Font::Button);
    g.text(left, y + 24, fit(spelt(advice.text), room, Font::Body), muted);
    y += 60;
  }
  const float low = area.y + high - 58;
  g.rect({area.x + 24, low - 16, wide - 48, 1}, line, .6f);
  button({left - 10, low, 210, 38}, "All keys", [this] {
    openOverlay(Overlay::Preferences);
    chooser.chapter = Chapter::Keys;
  }, false, "See and change every key");
  button({area.x + wide - 194, low, 170, 38}, "Close", [this] { closeOverlay(); }, true);
}
}  // namespace battle::rts
