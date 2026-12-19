#include "world.hpp"
#include <bit>
namespace battle::rts {
// Hash explicit state rather than object bytes (padding, addresses and allocator
// choices differ between peers). The check is off the normal draw path.
uint64_t World::digest() const{
  uint64_t value=14695981039346656037ull;
  auto put=[&](auto n){value=(value^uint64_t(n))*1099511628211ull;};
  auto point=[&](Point p){put(std::bit_cast<uint32_t>(p.x));put(std::bit_cast<uint32_t>(p.z));};
  put(tick);put(winner);put(objects.size());
  for(auto n:rates)put(n);
  for(auto& s:sides){
    for(auto r:s.stock)put(r);
    put(s.automated);put(s.nextWave);put(s.base);put(s.defeated);put(s.upgrades);put(s.pending);
    put(s.population);put(s.capacity);put(s.reserved);put(s.formation);
  }
  for(const auto& u:objects){
    if(!u.alive())continue;
    put(u.id);put(u.owner);put(u.kind);put(u.hp);put(u.built);put(u.amount);put(u.inside);
    if(u.kind==Kind::Gate)put(u.gate);
    if(!u.street.empty()){
      put(u.street.size());put(u.traffic);
      for(Point p:u.street)point(p);
    }
    point(u.p);point(u.velocity);put(std::bit_cast<uint32_t>(u.angle));
    put(u.source);put(u.order.task);put(u.order.target);point(u.order.p);
    put(u.enemy);put(u.delay);put(u.swing);put(u.load);put(u.work);
    put(u.hasRally);point(u.rally);put(u.rallyId);
    for(auto& c:u.pending){put(c.target);put(c.task);point(c.p);}
    for(auto& q:u.queue){put(q.unit);put(q.upgrade);put(q.remaining);}
  }
  for(auto& a:missiles){put(a.from);put(a.target);put(a.damage);put(a.arrive);point(a.b);}
  return value;
}
} // namespace battle::rts
