#include "community.hpp"
#include "rts/field_rows.hpp"

namespace battle::rts {
using enum Kind;
void Community::work(Object& u){
  auto& adults=towns[u.owner].adults;
  auto it=std::ranges::lower_bound(adults,u.id,{},&Resident::id);
  if(it==adults.end()||it->id!=u.id||!it->agreement.active()){
    w.issue(u,{});
    return;
  }
  auto& r=*it;
  if(u.order.task==Task::Tend&&r.job==Job::Shepherd){shear(r,u);return;}
  if(u.order.task==Task::Deposit){deliver(r,u);return;}
  if(u.order.task==Task::Trade&&r.job==Job::Trade){trade(r,u);return;}
  if(u.order.target!=r.workplace||!w.valid(r.workplace)){cancel(r,u);return;}
  if(u.order.task==Task::Sow&&r.job==Job::Sow)sow(r,u);
  else if(u.order.task==Task::Gather&&harvest(r.job))gather(r,u);
  else if(u.order.task==Task::Build&&r.job==Job::Build)construct(r,u);
  else cancel(r,u);
}
void Community::construct(Resident& r,Object& u){
  auto& a=r.agreement;
  auto& site=w.objects[r.workplace];
  if(site.owner!=u.owner||a.personal()){cancel(r,u);return;}
  int before=site.built,hp=site.hp;
  bool repair=site.complete();
  bool crew=u.order.wallCrew;
  w.construct(u,r.skills.rate(r.job)-100);
  if(repair?hp<site.hp:before<site.built){
    a.progress+=repair?10:1;
    creditWork(r,u,repair,repair?site.hp-hp:1);
  }
  // A two-second bay is shorter than a carpenter's paid shift. Use any
  // remaining work on the nearest unstaffed neighbour of the same line.
  // The original due time, wage, timber bill and contract ID still stand.
  if(crew&&site.complete()&&!repair&&a.progress>0&&a.progress<a.quota&&w.tick<a.due){
    const auto& t=towns[u.owner];
    const auto& line=outworks[u.owner];
    const bool automatic=line.includes(site.id);
    float best=1.e6f;
    int next=0;
    for(int id:w.structures){
      const auto& b=w.objects[id];
      if(!b.alive()||b.owner!=u.owner||b.complete()||!fortification(b.kind)||
         (site.kind==Wall)!=(b.kind==Wall)||distance(b.p,site.p)>2.1f*Proposal::spacing||
         line.includes(id)!=automatic)continue;
      if(std::ranges::any_of(t.adults,[id](const Resident& v){return v.workplace==id;}))continue;
      float d=(b.p-u.p).sq();
      if(d<best){best=d;next=id;}
    }
    if(next){
      r.workplace=next;
      w.issue(u,{Task::Build,next,w.objects[next].p});
      u.order.wallCrew=true;
      return;
    }
  }
  if(u.order.task!=Task::Build||a.progress>=a.quota){
    if(a.progress>0)towns[u.owner].log(w.tick,r,repair?Entry::Repaired:Entry::Built,a.good,a.progress);
    settle(r,u,a.progress>0);
  }
}
void Community::gather(Resident& r,Object& u){
  auto& a=r.agreement;
  auto& node=w.objects[r.workplace];
  if(!node.amount||!resource(node.kind)||!node.complete()||(node.kind==Farm?node.field.planted:material(node.kind))!=a.good||
     (node.kind==Farm&&(node.owner!=u.owner||a.personal()))||
     (u.load&&u.cargo!=a.good)){
    cancel(r,u);return;
  }
  if(node.kind==Ore){
    int mine=w.nearest(u.owner,node.p,Depot);
    if(!mine||distance(w.objects[mine].p,node.p)>9){cancel(r,u);return;}
  }
  const float reach=node.kind==Tree?.394f:node.kind==Berries?.65f:1.18f;
  if(u.controlled()){
    // Direct work has already passed the host's reach and facing test.
  }else if(node.kind==Farm){
    int full=cropInfo(a.good).yield;
    const float cut=float(FieldRows::count)*(full-node.amount)/full;
    int row=std::min(FieldRows::count-1,int(cut));
    float along=cut-row;
    float x=(along-.5f)*(row%2?-2.83f:2.83f);
    if(u.id%2)x+=.29f;else x-=.29f;
    auto station=FieldRows(node).at(x,FieldRows::row(row)-.679f);
    if(distance(u.p,station)>.618f){w.walk(u,station,.201f);return;}
    u.angle=node.angle;
  }else if(!w.approach(u,node,reach))return;
  int rate=node.kind==Rock?81:node.kind==Ore?83:100;
  if(node.kind==Farm&&w.config.slots[u.owner].faction==Faction::Medieval)rate+=25;
  if(node.kind==Tree&&w.config.slots[u.owner].raiders())rate+=20;
  const auto& known=w.sides[u.owner];
  if((node.kind==Farm||node.kind==Berries)&&known.has(Tech::Harvest))rate+=40;
  if(node.kind==Tree&&known.has(Tech::Saw))rate+=40;
  u.work+=rate*r.skills.rate(r.job)/100;
  if(u.work<900)return;
  u.work-=900;
  u.cargo=a.good;
  ++u.load;
  ++a.progress;
  --node.amount;
  if(node.kind==Farm&&node.field.shareResident)paySower(node);
  if(!node.amount&&node.kind==Farm){
    auto& f=node.field;
    f.planted=Resource::Count;f.sown=f.ready=0;
    ++f.harvests;++towns[u.owner].harvests;
  }else if(!node.amount){
    node.hp=0;node.killed=w.tick;w.changed=true;
    if(node.kind==Tree){
      w.effect(Effect::Dust,node);
      // Only a stand that was actually cut can put out new growth.
      if(w.config.map==Map::Frontier)
        coppice.push_back({node.id,w.tick+3*day+int(hash(w.config.seed+node.id*57u)%day)});
    }
  }
  if(!node.amount||u.load>=a.quota)returnLoad(r,u);
}

void Community::HarvestClaims::record(const Resident& r,const Object& u,int sign){
  const auto& a=r.agreement;
  if(a.active()&&harvest(r.job)&&a.stage==Delivery::Work&&!crop(a.good))
    uncut[r.workplace]+=sign*std::max(0,a.quota-u.load);
}
int Community::wildSource(int player,Point from,Job job,int maxRange,const HarvestClaims* claims)const{
  // Public crews can revisit discovered sources, just like World::deposit.
  // Household foragers stay in sight and within their travel radius.
  float best=maxRange?float(maxRange*maxRange):1e9f;
  int result=0;
  for(int id:w.sources){
    const auto& o=w.objects[id];
    if(!o.alive()||o.owner!=-1||!resource(o.kind)||o.kind==Farm||!o.amount||
       gathering(material(o.kind))!=job||w.sight[player].at(o.p)<(maxRange?2:1)||
       (claims&&!claims->available(o)))continue;
    float d=(o.p-from).sq();
    if(d>=best)continue;
    if(o.kind==Ore){
      int mine=w.nearest(player,o.p,Depot);
      if(!mine||distance(w.objects[mine].p,o.p)>9)continue;
    }
    best=d;result=id;
  }
  return result;
}
bool Community::outing(Resident& r,Object& u,bool roam,HarvestClaims& claims){
  auto& t=towns[u.owner];
  auto& f=t.families[r.family];
  auto& side=w.sides[u.owner];
  const int seed=int(hash(r.id*117u+w.tick/day*314u+r.outings)%97);
  bool wary=f.memory>25||w.tick-side.warning<tickRate*18;
  auto explore=[&](){
    if(!roam||wary)return false;
    if(r.preference!=Job::Explore){
      const int h=hour(w.tick);
      if(h<6||h>11||f.hunger||f.pantry<2)return false;
      const auto scouts=std::ranges::count(t.adults,Job::Explore,&Resident::job);
      if(scouts>=1+int(t.adults.size())/16)return false;
    }
    for(int i=0;i<14;++i){
      float theta=2.399963f*(i+seed);
      Point p=clampToMap(side.capital+Point{steady::cos(theta),steady::sin(theta)}*
          (27.f+float((i*13+seed)%14)),2);
      if(!w.nav.clear(p)||w.sight[u.owner].at(p)==2||distance(p,u.p)>47)continue;
      if(!accept(r,u,Job::Explore,0,true))return false;
      r.agreement.due=w.tick+tickRate*(5+int(std::ceil(distance(u.p,p))));
      w.issue(u,{Task::Move,0,p});
      return true;
    }
    return false;
  };
  const Job interest=wary?Job::Auto:ambitions[u.owner].outing(w,t,r,u);
  if((r.preference==Job::Explore||interest==Job::Explore||
     (r.preference==Job::Auto&&interest==Job::Auto&&seed%3==0&&f.pantry>=2))&&explore())return true;
  int best=0,site=0;Job pick=Job::Auto;
  for(auto g:goods){
    if(crop(g))continue;
    Job j=gathering(g);
    if(!harvest(j)||(harvest(r.preference)&&r.preference!=j))continue;
    int id=wildSource(u.owner,u.p,j,wary?15:33,&claims);
    if(!id)continue;
    if(r.freeUntil<=w.tick&&f.house){
      float home=distance(w.objects[id].p,w.objects[f.house].p);
      float walk=distance(u.p,w.objects[id].p);
      if(home>30.f||home+walk+5.f>float(105-w.tick%day/tickRate))continue;
    }
    int value=6*t.market.price[g]+int(hash(r.id*5u+int(g)*13u+r.outings)%7)
              -r.possessions[g]*2-int(distance(w.objects[id].p,u.p)*.25f);
    if(g==Resource::Food)value+=f.hunger||f.pantry<3?42:9;
    if(g==Resource::Wood&&r.possessions[g]<2)value+=12;
    if(t.market.wanted[g])value+=8;
    if(r.preference==j)value+=40;
    else if(interest==j)value+=10;
    if(value>best){best=value;site=id;pick=j;}
  }
  if(site&&accept(r,u,pick,site,true,0,&claims)){
    claims.record(r,u);
    return true;
  }
  return explore();
}
} // namespace battle::rts
