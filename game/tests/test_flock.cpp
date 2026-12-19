#include "town_fixture.hpp"
#include "town/grazing.hpp"
#include "play/sheep.hpp"
#include <array>

using namespace town_test;
using battle::V;

namespace {
void motion(){
  // A stride should advance the pelvis exactly as far as the support leg
  // travels backwards. Check the real, terrain-conforming hoof transforms.
  for(float scale:{0.f,.4f,1.f}){
    Sheep a;
    a.id=3;
    a.moving=a.previousMoving=1;
    a.born=-int(Community::day*scale);
    std::array<V,4> plant{};
    std::array<bool,4> grounded{};
    int touchdowns=0;
    for(int i=0;i<=60;++i){
      float cycle=i/60.f;
      a.prev=a.p={2,Sheep::stride*a.size(scale)*cycle};
      a.gait=a.previousGait=2*battle::pi*cycle;
      SheepPose pose(a,0,1);
      for(int leg=0;leg<4;++leg){
        const auto& limb=pose.legs[leg];
        V hoof=limb.pastern.at({0,-.233f,0});
        V joint=limb.thigh.at({0,-.287f,leg%2?.006f:-.053f});
        auto seam=joint-limb.pastern.p;
        check(seam.dot(seam)<.000001f,"open knee or hock");
        float phase=cycle-leg*.25f;
        phase-=std::floor(phase);
        bool support=phase<=.62f;
        if(support&&grounded[leg]){
          const V d=hoof-plant[leg];
          check(d.x*d.x+d.z*d.z<.000001f,"sliding planted hoof");
        }
        if(support&&!grounded[leg]&&i>0)++touchdowns;
        plant[leg]=hoof;
        grounded[leg]=support;
      }
    }
    check(touchdowns==4,"a sheep must land all four feet in sequence");
  }
}

void gates(float angle,bool mirror){
  Game g;
  const auto id=g.spawn(Pasture,{0,10});
  g.w.objects[id].angle=angle;
  auto yard=grazing::Pen(g.w.objects[id]);
  std::array<bool,5> entering{};
  int arrivals=0;
  World guest(config(),[](World& w){w.managed=true;});
  TownView view;
  for(int i=0;i<tickRate*42;++i){
    g.step();
    if(mirror){
      auto packet=snapshot(g.w,g.t,0);
      wire::Reader reader(packet.data);
      receiveView(reader,guest,view,0);
      check(guest.sheep.size()==4,"flock leaked through fog");
    }
    arrivals=0;
    for(const auto& a:g.w.sheep){
      if(a.owner)continue;
      check(distance(a.prev,a.p)<=1.39f*tickSeconds,"sheep warped between patches");
      if(a.yard==Sheep::Yard::Enter){
        float z=dot(a.p-yard.origin,yard.forward);
        if(std::abs(z-2.37f)<.084f){
          check(std::abs(dot(a.p-yard.origin,yard.across)+.34f)<.19f,"crossed a rail");
          entering[a.id]=true;
        }
      }
      if(a.yard==Sheep::Yard::Graze){
        check(entering[a.id]&&yard.clear(a.p),"pasture shortcut or escape");
        ++arrivals;
      }else check(a.shearer==0,"reserved a sheep before it entered the pen");
      if(mirror&&i>0){
        auto& replica=guest.sheep[a.id-1];
        check(a.p==replica.p&&a.prev==replica.prev,"position interpolation diverged");
        for(float t:{0.f,.5f,1.f}){
          auto host=SheepPose(a,g.w.tick,t);
          auto copy=SheepPose(replica,guest.tick,t);
          V d=host.legs[0].pastern.p-copy.legs[0].pastern.p;
          check(d.dot(d)<.000004f,"guest hoof drift");
        }
      }
    }
  }
  check(arrivals==4,"a founder failed to enter the pasture");
}
}

int main(){
  motion();
  for(float angle:{0.f,.36f,1.4f,2.67f,3.14f,-1.1f})gates(angle,angle==0);
}
