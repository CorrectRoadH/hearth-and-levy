#include "perimeter.hpp"

namespace battle::rts {
namespace {
using enum Kind;
constexpr float bay=Proposal::spacing;

// Lay full bays along the surveyed bank. Both sides share the same
// east-west span, so the two returns meet the rear gate exactly. Each
// shoulder turns gradually enough for adjacent palisades to overlap.
Perimeter survey(bool established){
  Perimeter plan;
  const float front=established?25.2f:18.4f;
  plan.entrance={Gate,{front,0},{0,-1}};
  constexpr float rearRoad=bay;
  constexpr int turns[]{15,28,39,51,62,75};
  auto run=[&](Point a,Point b,Kind kind){
    if(kind==Gate){
      auto p=(a+b)*.5f,across=right((b-a).unit())*5.1f;
      plan.approaches.push_back({p-across,p+across,1.48f});
    }
    auto width=spec(kind).radius;
    if(!plan.runs.empty()){
      auto& line=plan.runs.back();
      if(line.b==a&&line.width==width&&dot((b-a).unit(),(line.b-line.a).unit())>.99999f){
        line.b=b;
        return;
      }
    }
    plan.runs.push_back({a,b,width});
  };
  run({front,-bay},{front,bay},Gate);
  for(int flank:{0,1}){
    const float side=flank?1.f:-1.f;
    auto& pieces=plan.wing[flank];
    Point at{front,side*bay};
    auto lay=[&](Point direction,int count=1,Kind kind=Palisade){
      for(int i=0;i<count;++i){
        auto next=at+direction*(kind==Gate?2*bay:bay);
        pieces.push_back({kind,(at+next)*.5f,direction*-side});
        run(at,next,kind);
        at=next;
      }
    };
    auto round=[&](bool returning){
      for(int degrees:turns){
        const float a=degrees*pi/180;
        if(returning)lay({-steady::cos(a),-side*steady::sin(a)});
        else lay({-steady::sin(a),side*steady::cos(a)});
      }
    };
    const int straight=established?(flank?10:15):(flank?7:6);
    lay({0,side},straight);
    round(false);
    const float shoulder=front-at.x;
    if(flank)plan.south=at.z;else plan.north=at.z;
    // The curtain follows the edges of the crofts and the wood. Leave
    // a square crossing on each working road, between the shallow bows.
    auto bank=[&](int n){
      for(int j=0;j<n;++j){
        float slope=.154f*steady::sin(2*pi*(j+.5f)/n);
        lay({-std::sqrt(1-slope*slope),slope*side});
      }
    };
    // Clear the last southern hall. Its gable faces the residential
    // lane, so the way to the coppice starts two bays farther east.
    const int beforeGate=established?(flank?12:14):7;
    bank(beforeGate);
    lay({-1,0},1,Gate);
    bank((established?23:18)-beforeGate);
    round(true);
    plan.west=at.x;
    lay({0,-side},straight-int(side));
    if(flank)lay({0,-1},1,Gate);
    plan.core[flank]=pieces.size();

    // Later, wall the next residential ward separately. Its side walls
    // meet the existing rear curtain at the joints between its posts.
    // The old west gate stays in use between the two neighbourhoods.
    const int span=established?10:6;
    at={plan.west-.64f,rearRoad+side*(shoulder+bay*(span-3))};
    lay({-1,0},established?12:11);
    round(true);
    plan.outer=at.x;
    lay({0,-side},span-4);
    if(flank)lay({0,-1},1,Gate);
  }
  return plan;
}
}

const Perimeter& perimeter(const Settings& config){
  static const auto village=survey(false),city=survey(true);
  return config.map==Map::Frontier?city:village;
}

Proposal Perimeter::place(const District& d,const Proposal& p)const{
  Point normal=d.side*p.along.x-d.forward*p.along.z;
  return {p.kind,d.at(p.site.x,p.site.z),right(normal)};
}

bool Perimeter::clear(Point p,float radius,float setback)const{
  for(const auto& approach:approaches)
    if(approach.gap2(p)<sq(approach.width+radius))return false;
  for(const auto& line:runs)
    if(line.gap2(p)<sq(line.width+radius+setback))return false;
  return true;
}

bool extendBorough(const World& w,int player){
  const auto& side=w.sides[player];
  const auto& plan=perimeter(w.config);
  if(side.population>=(w.config.map==Map::Frontier?88:26))return true;
  const District d(side.capital);
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(b.owner==player&&b.alive()&&(residence(b.kind)||b.kind==Market||fortification(b.kind))&&
       d.local(b.p).x<plan.west-1.f)return true;
  }
  return false;
}

bool districtAllowed(const World& w,int player,Kind kind,Point where){
  if(player<0||player>=players)return false;
  const auto& plan=perimeter(w.config);
  const auto& side=w.sides[player];
  Point p=District(side.capital).local(where);
  const float radius=spec(kind).radius;
  const bool civic=residence(kind)||kind==Kind::Market;
  const bool field=kind==Kind::Farm||kind==Kind::Pasture;
  const float gap=civic?1.98f:.78f;
  if(p.x>4.f&&p.x<plan.entrance.site.x+5.f&&std::abs(p.z)<radius+1.65f)return false;
  if(!plan.clear(p,radius+(plan.borough(p)?0.f:gap),plan.borough(p)?gap:0.f))return false;
  if(!field&&kind!=Kind::Depot&&kind!=Kind::Wharf){
    if(p.x>plan.entrance.site.x-radius-gap||p.x<plan.outer+radius+gap)return false;
    if(plan.borough(p)){
      const float span=(w.config.map==Map::Frontier?11:7)*bay;
      if(std::abs(p.z-bay)>span-radius-gap||!extendBorough(w,player))return false;
    }else if(p.z<plan.north+radius+gap||p.z>plan.south-radius-gap)return false;
    if(civic&&p.x>(w.config.map==Map::Frontier?17.f:10.f))return false;
  }
  if(field&&p.z>plan.north&&p.z<plan.south&&plan.borough(p))return false;
  // A player can lay a different defensive line. Keep automatic homes
  // and shops off both the foot of that wall and the swing of its gates.
  if(civic)for(int id:w.structures){
    const auto& b=w.objects[id];
    if(!fortification(b.kind)||b.owner!=player||!b.alive())continue;
    if((where-b.p).sq()<sq(b.radius()+radius+gap))return false;
    if(b.kind==Kind::Gate){
      Point axis=Point{steady::sin(b.angle),steady::cos(b.angle)}*5.1f;
      if(Lane{b.p-axis,b.p+axis,1.48f}.gap2(where)<sq(radius+1.48f))return false;
    }
  }
  return true;
}

CurtainProgress curtainProgress(const World& w,int player){
  CurtainProgress result;
  if(player<0||player>=players||!w.sides[player].base)return result;
  const auto& plan=perimeter(w.config);
  const District d(w.sides[player].capital);
  result.extension=extendBorough(w,player);
  result.total=1;
  for(int flank:{0,1})
    result.total+=int(result.extension?plan.wing[flank].size():plan.core[flank]);
  bool found=false;
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(b.owner!=player||!fortification(b.kind)||!b.alive())continue;
    found=true;
    auto p=d.local(b.p);
    auto matches=[&](const Proposal& item){
      return (b.kind==Gate)==(item.kind==Gate)&&(item.site-p).sq()<sq(.13f);
    };
    if(!matches(plan.entrance)&&!std::ranges::any_of(plan.wing[0],matches)&&
       !std::ranges::any_of(plan.wing[1],matches))continue;
    ++result.funded;
    if(b.complete()){
      ++result.complete;
      result.gates+=b.kind==Gate;
    }
  }
  result.manual=found&&!result.funded;
  return result;
}
} // namespace battle::rts
