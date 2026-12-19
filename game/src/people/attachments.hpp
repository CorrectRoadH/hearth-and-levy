#pragma once
#include "animation.hpp"
#include "body.hpp"
namespace battle::people {
// The solver always produces the same anatomical frames. Read them before
// hiding the covered panels of the original armour mesh in the output.
struct Attachments {
  const iso_crowd_instance& skeleton;
  iso_crowd_instance& visible;
  std::vector<iso_crowd_piece>& pieces;
  // The pose and the clothing share one grip decision per hand.
  bool relaxed[2]{};
  bool grasped[2]{};
  bool skinned[2]{};
  Basis at(Joint j)const{return readPose(skeleton.joints[unsigned(j)]);}
  void hide(Joint j)const{std::fill_n(visible.joints[unsigned(j)],12,0.f);}
  void mount(uint32_t model,Basis frame)const{
    // The eye-level rig leaves hidden joints empty, including headwear.
    if(frame.x.dot(frame.x)<1e-12f)return;
    auto& item=pieces.emplace_back();
    item.joint=model;
    std::copy_n(skeleton.tint,3,item.tint);
    writePose(item.transform,frame);
  }
  void mount(uint32_t model,Basis frame,V dye)const{
    const auto before=pieces.size();
    mount(model,frame);
    if(pieces.size()==before)return;
    auto& item=pieces.back();
    item.tint[0]=dye.x;item.tint[1]=dye.y;item.tint[2]=dye.z;
  }
  void mount(uint32_t model,Joint j)const{mount(model,at(j));}
  void route(Joint j,Joint variant)const{
    if(j==variant)return;
    std::copy_n(skeleton.joints[unsigned(j)],12,visible.joints[unsigned(variant)]);
    hide(j);
  }
};
} // namespace battle::people
