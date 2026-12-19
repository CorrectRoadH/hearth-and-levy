#include "community.hpp"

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
  w.construct(u,r.skills.rate(r.job)-100);
  if(repair?hp<site.hp:before<site.built){
    a.progress+=repair?10:1;
    creditWork(r,u,repair,repair?site.hp-hp:1);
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
    int row=std::min(5,6*(full-node.amount)/full);
    float along=(6.f*(full-node.amount)/full-row);
    float x=(along-.5f)*(row%2?-2.83f:2.83f);
    if(u.id%2)x+=.29f;else x-=.29f;
    auto station=node.p+Point{x,.661f-row*.523f};
    if(distance(u.p,station)>.618f){w.walk(u,station,.201f);return;}
    u.angle=0;
  }else if(!w.approach(u,node,reach))return;
  int rate=node.kind==Rock?81:node.kind==Ore?83:100;
  if(node.kind==Farm&&w.config.slots[u.owner].faction==Faction::Medieval)rate+=25;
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
    for(int i=0;i<14;++i){
      float theta=2.399963f*(i+seed);
      Point p=clampToMap(side.capital+Point{std::cos(theta),std::sin(theta)}*
          (27.f+float((i*13+seed)%14)),2);
      if(!w.nav.clear(p)||w.sight[u.owner].at(p)==2||distance(p,u.p)>47)continue;
      if(!accept(r,u,Job::Explore,0,true))return false;
      w.issue(u,{Task::Move,0,p});
      return true;
    }
    return false;
  };
  if((r.preference==Job::Explore||(r.preference==Job::Auto&&seed%3==0&&f.pantry>=2))&&explore())return true;
  int best=0,site=0;Job pick=Job::Auto;
  for(auto g:goods){
    if(crop(g))continue;
    Job j=gathering(g);
    if(!harvest(j)||(harvest(r.preference)&&r.preference!=j))continue;
    int id=wildSource(u.owner,u.p,j,wary?15:33,&claims);
    if(!id)continue;
    int value=6*t.market.price[g]+int(hash(r.id*5u+int(g)*13u+r.outings)%7)
              -r.possessions[g]*2-int(distance(w.objects[id].p,u.p)*.25f);
    if(g==Resource::Food)value+=f.hunger||f.pantry<3?42:9;
    if(g==Resource::Wood&&r.possessions[g]<2)value+=12;
    if(t.market.wanted[g])value+=8;
    if(r.preference==j)value+=40;
    if(value>best){best=value;site=id;pick=j;}
  }
  if(site&&accept(r,u,pick,site,true,0,&claims)){
    claims.record(r,u);
    return true;
  }
  return explore();
}
} // namespace battle::rts
