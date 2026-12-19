#pragma once
#include "ledger.hpp"

namespace battle::rts {
// A crew remains on the household roll. Only that town receives the
// posting linking a person to a workshop or a deployed machine.
inline int siegePost(const World& w,const Resident& r){
  const int id=r.post.site;
  if(!r.directed||r.post.duty!=Duty::Field||!w.valid(id))return 0;
  const auto& post=w.objects[id];
  return post.kind==Kind::Ram||(post.kind==Kind::Armoury&&post.amount)?id:0;
}
inline bool siegeEligible(const World& w,const Resident& r){
  if(!w.valid(r.id)||r.equipping||r.agreement.active()||r.visit.active()||
     r.post.duty==Duty::Expedition||siegePost(w,r))return false;
  const auto& u=w.objects[r.id];
  return military(u.kind)&&u.kind!=Kind::Ram&&!u.controlled()&&!u.afloat&&!u.load;
}
} // namespace battle::rts
