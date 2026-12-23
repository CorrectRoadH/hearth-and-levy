#pragma once

#include "counter.hpp"
#include "hand_prompt.hpp"
#include "preferences.hpp"
#include "rts/session.hpp"
#include "rts/hydrology.hpp"

namespace battle::rts::report {
using std::format;

// The game link reads only replicated player state. In particular these
// reports have no access to a host's Community or to another player's books.
inline std::string quote(std::string_view s){
  std::string result="\"";
  for(unsigned char ch:s){
    if(ch=='"'||ch=='\\')result+='\\';
    if(ch<32)result+=format("\\u{:04x}",ch);
    else result+=char(ch);
  }
  return result+'"';
}
inline std::string lobby(const Session& session){
  constexpr std::string_view modes[]={"local","host","connecting","guest"};
  auto& cfg=session.settings;
  auto out=format(R"({{"mode":{},"seed":{},"scenario":{},"population_limit":{},"slots":[)",
                  quote(modes[int(session.mode)]),cfg.seed,cfg.muster?quote("Muster"):quote(name(cfg.map)),cfg.limit);
  for(auto& p:cfg.slots){
    if(out.back()!='[')out+=',';
    out+=format(R"({{"seat":{},"name":{},"faction":{},"team":{},"ready":{},"hero":{}}})",
                int(p.seat),quote(p.name),int(p.faction),p.team,p.ready,p.hero);
  }
  return out+"]}";
}
inline std::string council(const World& w,const TownView& t,int player){
  auto& l=t.leader;auto& e=t.errand;auto& war=t.war;auto& office=t.market.office;
  auto out=format(R"({{"leader":{{"resident":{},"serial":{},"goal":{},"current":{},"style":{},"trust":{},"tax":{},"reward":{},"penalty":{},"progress":{},"target":{}}})",
                  l.resident,l.serial,int(l.goal),int(l.current),int(l.style),l.trust,l.rate(),l.reward,
                  int(l.penalty),l.progress,l.target);
  out+=format(R"(,"errand":{{"kind":{},"stage":{},"resident":{},"good":{},"serial":{},"goal":{},"progress":{},"reward":{},"until":{}}})",
              int(e.kind),int(e.stage),e.resident,int(e.good),e.serial,e.goal,e.progress,e.reward,e.until);
  const auto& food=war.demand[warIndex(Resource::Food)];
  int owed=0;
  for(const auto& r:t.adults)owed+=r.marchOwed;
  out+=format(R"(,"war":{{"policy":{},"stage":{},"serial":{},"rival":{},"reason":{},"approved":{},"block":{},"outcome":{},"ready":{},"reserve":{},"required":{},"away":{},"declared":{},"carried":{},"delivered":{},"march_owed":{},"incoming":[)",
              int(war.policy),int(war.stage),war.serial,war.rival,int(war.reason),war.approved,
              int(war.block),int(war.outcome),war.ready,war.reserve,war.minimum,war.away,war.declared(),
              war.carried,war.delivered,owed);
  for(int i=0;i<players;++i){
    const auto& notice=war.incoming[i];
    if(!notice.tick)continue;
    if(out.back()!='[')out+=',';
    out+=format(R"({{"slot":{},"serial":{},"good":{},"quantity":{},"seconds_left":{}}})",
                i,notice.tick,int(notice.good),notice.quantity,notice.secondsLeft(w.tick));
  }
  out+=R"(]})";
  out+=format(R"(,"food":{{"required":{},"available":{},"arriving":{},"shortage":{},"pressure":{},"votes":{},"families":{},"hungry_homes":{},"famine":{}}})",
              food.required,food.available,food.arriving,food.shortage(),food.pressure,food.support,t.families.size(),
              t.hungryHomes(),t.famine());
  out+=R"(,"borders":[)";
  for(int i=0;i<players;++i){
    if(i==player||!w.config.slots[i].active())continue;
    const auto& b=t.borders[i];
    if(out.back()!='[')out+=',';
    out+=format(R"({{"slot":{},"proposed":{},"invited":{},"free_trade":{},"travel":{},"visits":{},"meetings":{},"purchases":{},"departures":{},"arrivals":{}}})",
                i,b.proposed,b.invited,b.signedPact(),int(b.policy),b.visits,b.meetings,b.purchases,b.moved,b.arrivals);
  }
  out+=']';
  auto watch=t.watchReport(w,player);
  out+=format(R"(,"watch":{{"guards":{},"archers":{},"guard_target":{},"archer_target":{},"post":{},"alert":{},"emergency_drill":{}}})",
              watch.guards.serving,watch.archers.serving,watch.guards.target,watch.archers.target,
              t.watch.focus,t.watch.alert(w.tick),t.emergencyDrill(w,player));
  out+=format(R"(,"trader":{{"resident":{},"domestic":{},"foreign":{},"automatic":{}}},"charter":{},"plans":[)",
              office.resident,int(office.domestic),int(office.foreign),t.market.automatic,int(t.charter));
  for(auto& plan:t.plans){
    if(out.back()!='[')out+=',';
    out+=format(R"({{"kind":{},"site":[{:.3f},{:.3f}],"sections":{}}})",
                int(plan.kind),plan.site.x,plan.site.z,plan.sections);
  }
  out+=R"(],"research":[)";
  const auto& mine=w.sides[player];
  for(int i=0;i<techs;++i){
    if(i)out+=',';
    const auto what=Tech(i);
    int left=0;
    for(int id:w.structures)if(w.objects[id].owner==player)
      for(const auto& item:w.objects[id].queue)if(item.upgrade==what)left=item.remaining;
    const auto& cost=research(what).cost;
    out+=format(R"({{"id":{},"name":{},"known":{},"ticks_left":{},"site":{},"needs_charter":{},"wood":{},"stone":{},"gold":{}}})",
                i,quote(research(what).name),mine.has(what),left,int(research(what).site),needsCharter(what)&&!mine.has(Tech::Town),
                cost[1],cost[2],cost[3]);
  }
  out+=mine.rallied?format(R"(],"rally":[{:.3f},{:.3f}]}})",mine.rally.x,mine.rally.z):R"(],"rally":null})";
  return out;
}
inline std::string harbour(const World& w,int player){
  if(w.config.map!=Map::Estuary)return R"({"navigable":false,"landing":null,"wharves":[]})";
  auto landing=wharfSite(w,player,w.sides[player].capital,55.f);
  auto out=format(R"({{"navigable":true,"landing":{},"timber":{},"limit":{},"wharves":[)",
                  landing?format("[{:.3f},{:.3f}]",landing->x,landing->z):"null",Skiff::timber,Skiff::perTown);
  for(int id:w.structures){
    auto& dock=w.objects[id];
    if(dock.owner!=player||dock.kind!=Kind::Wharf||!dock.alive())continue;
    if(out.back()!='[')out+=',';
    out+=format(R"({{"id":{},"position":[{:.3f},{:.3f}],"complete":{},"boat":)",id,dock.p.x,dock.p.z,dock.complete());
    if(const auto* b=w.skiff(id)){
      out+=format(R"({{"stage":{},"crew":{},"position":[{:.3f},{:.3f}],"ground":[{:.3f},{:.3f}],"cargo":{},"capacity":{},"landed":{},"trips":{},"hold":{}}})",
                  int(b->stage),b->crew,b->p.x,b->p.z,b->ground.x,b->ground.z,b->cargo,Skiff::capacity,b->landed,b->trips,b->hold);
    }else out+="null";
    out+='}';
  }
  return out+"]}";
}
inline std::string market(const Realm& realm,const TownView& t){
  auto& m=t.market;
  auto out=format(R"({{"open":{},"goods":[)",m.open);
  for(int n=0;n<int(Resource::Count);++n){
    Resource g=Resource(n);
    if(n)out+=',';
    out+=format(R"({{"id":{},"name":{},"stock":{},"reserve":{},"wanted":{},"offered":{},"price":{},"import_price":{},"export_price":{}}})",
                n,quote(name(g)),t.balance(realm,g),m.goal[g],m.wanted[g],m.offered[g],m.price[g],m.postBuy[g],m.postSell[g]);
  }
  out+=R"(],"offers":[)";
  for(int i=0;i<players;++i){
    auto& o=m.listings[i];
    if(!o.quantity)continue;
    if(out.back()!='[')out+=',';
    out+=format(R"({{"slot":{},"good":{},"serial":{},"quantity":{},"price":{}}})",
                i,int(o.good),o.serial,o.quantity,o.price);
  }
  return out+"]}";
}
inline std::string family(const TownView& t,const Resident& actor,const Object& unit){
  auto& f=t.families.at(actor.family);
  auto* chest=t.chest(f.house);
  auto out=format(R"({{"family":{},"home":{},"purse":{},"pantry":{},"firewood":{},"hunger":{},"children":{},"meals":{},"fuel":{},"savings":{},"trade":{},"items":[)",
                  f.id,f.house,f.coins,f.pantry,f.firewood,f.hunger,f.children.size(),
                  f.policy.meals,f.policy.fuel,f.policy.savings,int(f.policy.trade));
  for(int n=0;n<int(Resource::Count);++n){
    Resource g=Resource(n);
    int personal=actor.possessions[g],stored=chest?chest->stock[g]:0;
    bool worn=actor.equipped.pieces.has(g);
    if(!personal&&!stored&&!worn)continue;
    if(out.back()!='[')out+=',';
    out+=format(R"({{"id":{},"name":{},"bag":{},"chest":{},"equipped":{},"in_hand":{},"on_loan":{}}})",n,quote(name(g)),personal,stored,worn,
                !worn?0:g==Resource::Pebble?int(unit.stones):1,worn&&actor.equipped.loan(g));
  }
  return out+"]}";
}
inline std::string interaction(const World& w,const TownView& t,const Object& u,
                               float yaw,float pitch,int site,int selection,const Preferences& prefs){
  auto out=format(R"({{"resident":{},"inside":{},"yaw":{:.3f},"pitch":{:.3f},"stamina":{},"counter":{})",
                  u.id,u.inside,yaw*180/pi,pitch*180/pi,t.control.stamina,site);
  if(site&&w.valid(site)){
    const auto card=counterPage(w,t,u,site,selection);
    out+=format(R"(,"title":{},"detail":{},"page":{},"pages":{},"actions":[)",
                quote(card.title),quote(card.detail),card.index,card.count);
    for(auto& a:card.actions)if(a.key){
      if(out.back()!='[')out+=',';
      out+=format(R"({{"key":"{}","label":{},"next":{}}})",a.key,quote(a.label),a.next);
    }
    out+=']';
  }else if(u.inside){
    out+=R"(,"actions":[{"key":"E","label":"Step outside"},{"key":"V","label":"Town view"}])";
  }else if(u.active()){
    auto hit=focusAt(w,u,yaw,pitch,3.f);
    if(w.valid(hit.site)&&(w.objects[hit.site].owner==u.owner||w.sight[u.owner].at(w.objects[hit.site].p)==2)){
      auto prompt=handPrompt(w,t,u,hit);
      out+=format(R"(,"site":{},"in_reach":{},"gap":{:.3f},"reach":{:.3f},"caption":{},"hint":{},"progress":{:.3f})",
                  hit.site,hit.ready(),hit.gap,hit.reach,quote(prefs.spell(prompt.caption,InPerson)),quote(prefs.spell(prompt.hint,InPerson)),
                  prompt.progress);
    }
  }
  return out+"}";
}
} // namespace battle::rts::report
