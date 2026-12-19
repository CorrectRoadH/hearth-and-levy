#include "model.hpp"
#include "apparel.hpp"
namespace battle::people {
Person Person::generate(uint32_t seed) {
  Person p;
  p.body=bodyFor(seed);
  p.hair=random(seed+572)<(p.body==Body::Male?.23f:.87f)?Hair::Tied:Hair::Cropped;
  if(p.body==Body::Male){
    float length=random(seed+237);
    p.beard=length<.34f?Beard::None:length<.86f?Beard::Short:Beard::Full;
  }
  p.build=random(seed);
  p.stature=statureFor(p.body);
  return p;
}
void Person::fit(Motion& pose)const{
  pose.seed=build;
  pose.female=body==Body::Female;
  pose.stature=stature;
}
Models::Models(const Assets& library) {
  for(int i:{0,1}){
    auto fitted=[&](const char* part){return library.id(std::string(i?"f-":"m-")+part);};
    fit[i]={fitted("head"),fitted("neck"),fitted("upper-arm"),fitted("forearm")};
    const std::string style=i?"knot":"crop";
    hair[i][0]=library.id(style);hair[i][1]=library.id(style+"-under");
    beard[i]=library.id(i?"beard-full":"beard-short");
    hand[i][0]=library.id(i?"hand-r":"hand-l");
    hand[i][1]=library.id(i?"rest-r":"rest-l");
  }
}
void Models::draw(const Attachments& a,const Person& person,Coverage covered)const{
  using enum Joint;
  const auto& f=fit[unsigned(person.body)];
  if(!covered.face){
    a.mount(f.head,Head);
    a.mount(hair[unsigned(person.hair)][covered.crown],Head);
    if(person.beard!=Beard::None)a.mount(beard[person.beard==Beard::Full],Head);
  }
  if(!covered.neck)a.mount(f.neck,Torso);
  for(int i:{0,1}){
    Joint upper=i?RightArm:LeftArm,fore=i?RightForearm:LeftForearm;
    if(!covered.upperArms&&!a.skinned[i])a.mount(f.arm,upper);
    if(!covered.forearms&&!a.grasped[i])a.mount(f.forearm,fore);
    if(!covered.hands&&!a.grasped[i])a.mount(hand[i][a.relaxed[i]],fore);
  }
}
} // namespace battle::people
