#include "council.hpp"
#include "counter.hpp"
#include "hand_prompt.hpp"
#include "rts/homes.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;

void Council::eyeHud() {
  const auto &w = world();
  const auto &state = town().control;
  const auto &u = w.objects[screen.subject];
  const auto &lens = screen.lens;
  const auto &r = *town().find(u.id);
  float tick = w.tick - 1 + session.alpha;
  const float mid = g.width * .5f, y = g.height * .5f, low = g.height - 59;
  const bool bow = u.bow();
  const bool stone = u.throwing();
  const bool ranged = bow || stone;
  const bool soldier = military(u.kind) || u.levy || u.arms.weapon != Resource::Count;
  auto title = [&](float x, float at, std::string_view text, Colour c, Font font = Font::Bold,
                   float opacity = 1) {
    g.text(x + 1, at + 2, text, 0x050607, font, Aln::Middle, 0, opacity * .92f);
    g.text(x, at, text, c, font, Aln::Middle, 0, opacity);
  };
  auto bar = [&](float x, float at, float width, float fill, Colour darkTone, Colour shine,
                 bool left = false) {
    fill = std::clamp(fill, 0.f, 1.f);
    g.rect({x - 3, at - 3, width + 6, 13}, 0x0b1013, .81f);
    g.border({x - 3, at - 3, width + 6, 13}, brass, .81f);
    float length = width * fill;
    g.rect({left ? x + width - length : x, at, length, 7}, darkTone);
    g.fade({left ? x + width - length : x, at, length, 6}, shine, .89f, true, true);
  };

  if (u.inside && w.valid(u.inside)) {
    const auto &b = w.objects[u.inside];
    const bool home = residence(b.kind);
    // Keep the street visible through the entrance. The normal combat
    // reticle, hands and prompts are suspended while the actor is inside.
    g.fade({0, 0, g.width, 111}, 0x070d12, .62f, true, false);
    g.fade({0, g.height - 192, g.width, 192}, 0x03090e, .82f, true, true);
    g.mark(home ? Mark::House : Mark::Castle, {mid, 39}, 25, gold);
    title(mid, 72, home ? std::string(i18n::tr("Resting at home")) : i18n::trf("Sheltered in {}", objectName(b.kind)), cream);
    bar(mid - 232, low - 26, 206, float(u.hp) / u.maxHp, 0x842e27, 0xe67751, true);
    bar(mid + 26, low - 26, 206, float(state.stamina) / drive::full, 0x326952, 0x86cd99);
    title(mid, low - 48, residentName(u.id), cream, Font::Bold);
    title(mid, low + 11, session.paused ? "Town paused" : "E   Step outside         V   Town view", gold,
          Font::Button);
    return;
  }
  const float hurt = wave(tick - u.hurt, -1, 1, 9);
  if (hurt > 0) {
    for (bool right : {false, true})
      g.fade({right ? g.width - 235 : 0, 0, 235, g.height}, 0x961e0c, .42f * hurt, false, right);
  }
  g.fade({0, 0, g.width, 131}, 0x070d12, .44f, true, false);
  // The sight line and route markers turn continuously with the lens.
  const float compass = 204;
  g.fade({mid - compass, 46, compass, 1.5f}, gold, .84f, false, true);
  g.fade({mid, 46, compass, 1.5f}, gold, .84f);
  const auto bearing = [&](float angle) { return std::remainder(lens.yaw - angle, 2 * pi) * 155.f; };
  for (int n = 0; n < 32; ++n) {
    float dx = bearing(n * pi / 16.f);
    if (std::abs(dx) > compass)
      continue;
    const float fade = 1 - ease((std::abs(dx) - 144) / 60);
    g.rect({mid + dx - 1, 41, 1.5f, n % 4 ? 5.f : 11.f}, cream, .7f * fade);
    if (n % 4 == 0)
      title(mid + dx, 28, std::array{"S", "SE", "E", "NE", "N", "NW", "W", "SW"}[n / 4],
            n % 8 == 0 ? cream : muted, n % 8 == 0 ? Font::Button : Font::Tiny, fade);
  }
  g.mark(Mark::Diamond, {mid, 47}, 9, gold);
  if(!heroMode()||(!journalOpen&&!town().hero.outlaw))errandHud(r, u);
  const bool delivery = u.order.task == Task::Deposit || u.order.task == Task::Trade;
  const auto &errand = town().errand;
  const auto objective =
      !delivery && errand.active() && errand.resident == u.id ? errandTarget() : std::optional<Point>{};
  int destination = delivery ? u.order.target : objective ? 0 : side().base;
  if (w.valid(destination) || delivery || objective) {
    Point goal = delivery ? u.order.p : objective.value_or(side().capital);
    bool home = false;
    if (w.valid(destination)) {
      const auto &dest = w.objects[destination];
      home = residence(dest.kind);
      goal = home ? homeDoor(dest, w.config.slots[session.local].faction) : dest.p;
    }
    const Point to = goal - u.p;
    float dx = bearing(std::atan2(to.x, to.z));
    bool edgeMarker = std::abs(dx) > compass;
    if (!edgeMarker || delivery || objective) {
      float x = mid + std::clamp(dx, -compass, compass);
      g.mark(edgeMarker  ? (dx < 0 ? Mark::Left : Mark::Right)
             : objective ? Mark::Flag
             : home      ? Mark::House
                         : Mark::Castle,
             {x, 67}, 20, gold);
      title(x, 88, format("{} m", int(std::round(std::sqrt(to.sq())))), cream, Font::Tiny);
    }
  }
  const int enemy = aimedEnemy(w, u, lens.yaw, lens.pitch, ranged ? w.range(u) : 7.f, .043f);
  if (enemy) {
    auto &target = w.objects[enemy];
    title(mid, 124, objectName(target.kind), cream, Font::Button);
    bar(mid - 111, 143, 222, float(target.hp) / target.maxHp, 0x853229, 0xe47855);
  }
  // The white pip is always at the actual aiming direction. The brackets
  // close as the player anchors an arrow or commits to a heavy strike.
  const float strength = u.stance == Stance::WindUp ? exertion(u, tick) : 0;
  const bool recent = state.feedback >= 0 && tick - state.feedback < 14;
  const bool hitMarker = recent && (state.result == Result::Hit || state.result == Result::Kill);
  g.disc({mid, y}, 3.6f, 0, .89f, false);
  g.disc({mid, y}, 1.9f, enemy ? red : cream, 1, false);
  float radius = (ranged ? 14.f : 8.f) - strength * (ranged ? 9.f : 3.f);
  for (float dx : {-1.f, 1.f})
    for (float dz : {-1.f, 1.f}) {
      auto colour = hitMarker ? red : strength == 1 ? gold : cream;
      Point dir{dx, dz};
      Point from = Point{mid, y} + dir * radius;
      Point end = from + dir * (hitMarker ? 7.f : 3.f);
      g.line(from + Point{0, 1}, end + Point{0, 1}, 0, .86f, 2);
      g.line(from, end, colour, .95f, 1.5f);
    }
  HandPrompt prompt;
  const int counter = viewControl.counter();
  if (counter && w.valid(counter)) {
    const auto card = counterPage(w, town(), u, counter, viewControl.selection());
    float span = 0;
    for (const auto &a : card.actions)
      if (a.key)
        span += 42 + g.length(a.label, Font::Label);
    const float width = std::max({416.f, span + 16.f, g.length(card.title, Font::Button) + 96.f,
                                  g.length(card.detail, Font::Label) + 96.f});
    const float top = std::min(y + 42, g.height - 232.f), x = mid - width * .5f;
    g.panel({x, top, width, 116}, false, .92f);
    g.portrait(card.icon, {x + 40, top + 34}, 55);
    g.text(x + 75, top + 22, card.title, cream, Font::Button);
    g.text(x + 75, top + 45, card.detail, muted, Font::Label);
    g.fade({x + 14, top + 62, width - 28, 1}, brass, .75f);
    float left = mid - span * .5f + 10;
    for (const auto &a : card.actions) {
      if (!a.key)
        continue;
      g.text(left, top + 79, std::string_view(&a.key, 1), gold, Font::Bold);
      g.text(left + 18, top + 79, a.label, cream, Font::Label);
      left += 42 + g.length(a.label, Font::Label);
    }
    const auto help = card.count > 1 ? i18n::trf("Wheel   {} / {}       R   Close", card.index + 1, card.count)
                                     : std::string(i18n::tr("R   Close"));
    const bool moved = recent && state.result == Result::Exchanged;
    title(mid, top + 101, moved ? "Transferred" : help, moved ? green : muted, Font::Tiny);
  } else if (session.paused)
    prompt.caption = "Town paused";
  else if (recent && state.result == Result::Bullseye)
    prompt.caption = "Bullseye";
  else if (recent && state.result == Result::Target)
    prompt.caption = "Target hit";
  else if (recent && state.result == Result::Exhausted)
    prompt.caption = "Catch your breath";
  else if (recent && state.result == Result::Block)
    prompt.caption = "Blocked";
  else if (recent && state.result == Result::Dispatched)
    prompt.caption = "Cart loaded";
  else if (recent && state.result == Result::NoShipment)
    prompt = {"No shipment for this resident", "R   Market and freight"};
  else if (recent && state.result == Result::Parry)
    prompt.caption = u.arms.weapon == Resource::Sword && w.tick - u.parrying <= 7
                         ? "Parried    /    Q   Riposte" : "Parried";
  else if (recent && state.result == Result::Deflected)
    prompt.caption = "Deflected";
  else if (recent && state.result == Result::Delivered)
    prompt.caption = "Delivered";
  else if (recent && state.result == Result::Completed)
    prompt.caption = "Shift complete";
  else if (u.stance == Stance::WindUp && strength == 1)
    prompt.caption = bow ? "Release to shoot" : stone ? "Release to throw" : "Power strike";
  else if (!enemy || u.stance == Stance::Work) {
    const auto aimed = focusAt(w, u, lens.yaw, lens.pitch, 3.f);
    prompt = handPrompt(w, town(), u, aimed);
    if (!town().hero.outlaw && recent && state.result == Result::Unavailable && aimed.ready() &&
        (prompt.caption.starts_with("Hold E") || prompt.caption.starts_with(i18n::tr("Hold E"))))
      prompt.caption = "No funded work available here";
    if (recent && state.result == Result::Unavailable && !aimed.site)
      prompt.caption = "Move closer and face the work site";
  }
  if (!prompt.caption.empty()) {
    const float width =
        std::max(g.length(prompt.caption, Font::Bold), g.length(prompt.hint, Font::Label)) + 48;
    const float at = y + (strength == 1 ? std::min(142.f, g.height * .19f) : 61.f);
    const float height = prompt.hint.empty() ? 36.f : 58.f;
    g.fade({mid - width * .5f, at - 17, width * .5f, height}, dark, .85f, false, true);
    g.fade({mid, at - 17, width * .5f, height}, dark, .85f);
    title(mid, at, prompt.caption, cream);
    if (!prompt.hint.empty())
      title(mid, at + 22, prompt.hint, gold, Font::Label);
    if (prompt.progress >= 0)
      bar(mid - 80, at + 47, 160, prompt.progress, 0x775027, gold);
  }
  if (session.notice > 0 && !session.status.empty())
    title(mid, y - 46, session.status, gold, Font::Label);

  g.fade({0, g.height - 142, g.width, 142}, 0x03090e, .69f, true, true);
  bar(mid - 256, low, 222, float(u.hp) / u.maxHp, 0x842e27, 0xe67751, true);
  bar(mid + 34, low, 222, float(state.stamina) / drive::full, 0x326952, 0x86cd99);
  g.disc({mid, low + 3}, 24, 0x0d1317, .87f, false);
  g.ring({mid, low + 3}, 23, 23, brass);
  g.mark(ranged ? Mark::Aim : soldier ? Mark::Helmet : Mark::Person, {mid, low + 3}, 23, gold);
  title(mid - 144, low - 17, residentName(u.id), cream, Font::Bold);
  std::string equipment = u.levy && u.bare() ? std::string(i18n::tr("Bare hands")) : objectName(u.kind);
  if (u.arms.weapon != Resource::Count) {
    equipment = std::string(i18n::tr(name(u.arms.weapon)));
    if (stone)
      equipment += format("   x{}", int(u.stones));
    if (u.shield())
      equipment = i18n::trf("{} & shield", equipment);
    if (protective(u.arms.coat))
      equipment += format("  /  {}", i18n::tr(name(u.arms.coat)));
  }
  title(mid + 144, low - 17,
        u.load ? format("{} {}   /   {}", u.load, i18n::tr(name(u.cargo)), town().hero.outlaw?std::string(i18n::tr("Spoils")):goodsOwner(r)) : equipment,
        cream, Font::Bold);
  if (viewControl.elapsed() < 9.f) {
    std::string_view action = delivery ? "Follow the gold marker    /    E   Deliver"
                              : bow    ? "Hold to draw    /    Right click to lower"
                              : stone  ? "Click to throw    /    Hold for distance    /    Right click to lower"
                              : u.arms.weapon == Resource::Sword
                                  ? "Click   Cut    /    Hold   Power    /    Q   Thrust    /    Right click   Guard"
                              : soldier
                                  ? "Click to strike    /    Hold for power    /    Right click to block"
                                  : "E   Town work    /    F   Private    /    R   Inspect";
    title(mid, g.height - 18, i18n::trf("Shift   Run       {}       V   {}", i18n::tr(action), i18n::tr(heroMode()?"Map":"Town")), cream, Font::Tiny,
          1 - ease((viewControl.elapsed() - 7.f) / 2));
  }
}
} // namespace battle::rts
