#include "town_fixture.hpp"
#include "play/handoff.hpp"
#include "terrain.hpp"

using namespace town_test;
using battle::Screen;
using battle::heightAt;
using battle::pi;

int main(){
  Game g;
  Screen screen;
  screen.cam.view_height=23.f;
  auto& lens=screen.lens;
  const auto p=g.u.p;
  const float floor=heightAt(p.x,p.z);
  lens.eye[0]=p.x;lens.eye[1]=floor+eyeHeight(g.u);lens.eye[2]=p.z;
  lens.pitch=-.11f;lens.vertical_fov=1.058f;
  for(int h=0;h<8;++h)for(float hz:{30.f,60.f,144.f}){
    Handoff camera;
    screen.cam.heading=h;
    screen.cam.target[0]=p.x+4;
    screen.cam.target[1]=floor+1.4f;
    screen.cam.target[2]=p.z;
    screen.subject=g.id;
    lens.yaw=pi-.1f;
    float last=lens.yaw;
    bool boom=false,close=false;
    Screen picture;
    for(int i=0;i<int(hz);++i){
      lens.yaw=battle::wrap(lens.yaw+.29f/hz);
      picture=camera.frame(g.w,0,screen,.5f,1.f/hz);
      if(!picture.subject)continue;
      check(picture.subject==g.id&&picture.lens.eye[1]>floor+.9f,"wrong actor or ground collision");
      check(picture.lens.vertical_fov>=.3f&&picture.lens.vertical_fov<=1.1f,"lens out of range");
      if(boom)
        check(std::abs(battle::wrap(picture.lens.yaw-last))*hz<14.f,"yaw reversal");
      if(picture.external)boom=true;
      if(!picture.external&&picture.lowerHands>0)close=true;
      last=picture.lens.yaw;
    }
    check(!camera.moving()&&boom&&close&&picture.lens.eye[1]==lens.eye[1],"eye-level handoff");
    screen.subject=0;
    for(int i=0;i<int(hz*.65f);++i)picture=camera.frame(g.w,0,screen,.5f,1.f/hz);
    check(!picture.subject&&!camera.moving()&&picture.cam.view_height==23,"strategy view restored");
    screen.subject=g.id;
    for(int i=0;i<int(.35f*hz);++i)camera.frame(g.w,0,screen,.5f,1.f/hz);
    screen.subject=0;
    for(int i=0;i<int(.36f*hz);++i)picture=camera.frame(g.w,0,screen,.5f,1.f/hz);
    check(!picture.subject&&!camera.moving(),"reverse a transition");
  }
  std::puts("Handoff passed at eight headings and 30, 60 and 144 Hz.");
}
