// Copy the live game's geometry and joint transforms into a temporary BlenderCLI
// reference. No model for the portrait sheet is maintained separately.
#include "people/body.hpp"
#include "people/armour.hpp"
#include "people/animation.hpp"
#include "field.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
#include "rts/loadouts.hpp"

namespace {
using namespace battle;
using namespace battle::people;
using namespace battle::rts;
// The review file records the actual C++ visibility choices and socket transforms.
void writeFittings(const std::filesystem::path& dir,const std::filesystem::path& assets){
  Assets source(assets,{"company","equipment"});
  Characters characters(source);
  std::ofstream file(dir/"fittings.tsv");
  file.exceptions(std::ios::badbit|std::ios::failbit);
  file<<std::setprecision(9);
  for(int i=0;i<2;++i){
    Person person=i?Person{Body::Female,Hair::Tied,Beard::None,.51f,.947f}:
                    Person{Body::Male,Hair::Cropped,Beard::Short,.51f,1};
    for(Kind kind:{Kind::Worker,Kind::Guard,Kind::Spear,Kind::Bowman,Kind::Trader}){
      Motion motion;
      person.fit(motion);
      stepFeet(motion,true,kind==Kind::Worker||kind==Kind::Trader);
      auto set=loadout(kind,Faction::Medieval,3,kind==Kind::Worker?Kind::Tree:Kind::Count);
      iso_crowd_instance pose{};
      std::vector<iso_crowd_piece> pieces;
      characters.compose(person,set,motion,{},1.f,.251f,3,{1,1,1},pose,pieces);
      auto row=[&](std::string_view key,const float* m){
        if(m[0]==0 && m[4]==0 && m[8]==0)return;
        file<<i<<'\t'<<int(kind)<<'\t'<<key;
        for(int k=0;k<12;k++)file<<'\t'<<(k==7?m[k]-heightAt(0,0):m[k]);
        file<<'\n';
      };
      for(int k=0;k<ISO_CROWD_JOINTS;k++)row("joint"+std::to_string(k),pose.joints[k]);
      for(auto& item:pieces)row(source.name(item.joint),item.transform);
    }
  }
}
} // namespace

int main(int argc,char** argv) {
  using namespace battle;
  if(argc<2||argc>3)return 1;
  if(argc==3)writeFittings(std::filesystem::path(argv[1]).parent_path(),argv[2]);
  std::ofstream file(argv[1],std::ios::binary);
  if(!file)return 2;
  auto mesh=armourMesh(44);
  auto write=[&](auto* ptr, size_t count) {
    file.write(reinterpret_cast<const char*>(ptr),std::streamsize(count*sizeof(*ptr)));
  };
  static_assert(sizeof(iso_crowd_vertex)==52);
  const uint32_t counts[]{uint32_t(mesh.vertices.size()),uint32_t(mesh.indices.size()),ISO_CROWD_JOINTS};
  write(counts,3);
  write(mesh.vertices.data(),mesh.vertices.size());
  write(mesh.indices.data(),mesh.indices.size());
  for(auto grip:{Grip::Tool,Grip::Sword,Grip::Spear,Grip::Bow,Grip::Cart}){
    Motion u;
    u.seed=.53f;
    stepFeet(u,true,grip==Grip::Tool||grip==Grip::Cart);
    iso_crowd_instance p{};
    animate(u,p,1.f,.251f,3,grip);
    std::fill_n(p.joints[15],12,0.f);
    if(random(421)>=.37f)std::fill_n(p.joints[21],12,0.f);
    for(auto& j:p.joints){
      if(j[0]!=0||j[4]!=0||j[8]!=0)j[7]-=heightAt(0,0);
      write(j,12);
    }
  }
  std::cout<<mesh.indices.size()/3<<" source triangles, five poses\n";
  return file?0:3;
}
