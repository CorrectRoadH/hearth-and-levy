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
  for(int i=0;i<players;++i)if(ledBands[i])put(bandVictory(i));
  for(auto n:rates)put(n);
  for(auto& s:sides){
    for(auto r:s.stock)put(r);
    put(s.automated);put(s.nextWave);put(s.base);put(s.defeated);put(s.upgrades);put(s.pending);
    put(s.population);put(s.capacity);put(s.reserved);put(s.formation);
    put(s.rallied);point(s.rally);
  }
  for(const auto& u:objects){
    if(!u.alive())continue;
    put(u.id);put(u.owner);put(u.kind);put(u.hp);put(u.built);put(u.amount);put(u.inside);
    if(u.kind==Kind::Gate)put(u.gate);
    if(!u.arms.empty()){put(u.arms.weapon);put(u.arms.coat);put(u.arms.shield);}
    if(u.levy||u.recon){put(u.levy);put(u.recon);}
    if(!u.street.empty()){
      put(u.street.size());put(u.traffic);
      for(Point p:u.street)point(p);
    }
    point(u.p);point(u.velocity);put(std::bit_cast<uint32_t>(u.angle));
    put(u.source);put(u.order.task);put(u.order.target);point(u.order.p);
    put(u.enemy);put(u.delay);put(u.swing);put(u.stones);put(u.loosedStone);put(u.arms.weapon);put(u.arms.coat);put(u.arms.shield);put(u.levy);put(u.load);put(u.work);
    put(u.hasRally);point(u.rally);put(u.rallyId);
    for(auto& c:u.pending){put(c.target);put(c.task);point(c.p);}
    for(auto& q:u.queue){put(q.unit);put(q.upgrade);put(q.remaining);}
  }
  for(auto& boat:boats){
    put(boat.port);put(boat.owner);put(boat.stage);put(boat.crew);put(boat.cargo);
    put(boat.rest);put(boat.next);put(boat.hold);put(boat.remaining);
    point(boat.p);point(boat.ground);put(std::bit_cast<uint32_t>(boat.heading));
    put(boat.pending);put(boat.target);point(boat.destination);
    for(auto p:boat.course)point(p);
  }
  for(auto& stock:shoals){put(stock.sector);put(stock.caught);put(stock.since);}
  for(auto& a:missiles){put(a.from);put(a.target);put(a.damage);put(a.arrive);put(a.stone);point(a.b);}
  return value;
}
} // namespace battle::rts
