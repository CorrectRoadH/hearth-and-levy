#include "community.hpp"
#include "layout.hpp"
#include "perimeter.hpp"

namespace battle::rts {
using enum Kind;

namespace {
// Frontier starts with four living quarters, three trading places and
// two farm frontages. The line of a road determines both the building
// entrance and the strip of terrain laid when its first parcel opens.
constexpr Point westLane[]{
    {-5.66f,3.79f},{-8.15f,3.42f},{-13.41f,3.87f},{-18.72f,4.06f},
    {-24.04f,3.61f},{-29.4f,2.73f}};
constexpr Point eastLane[]{
    {11,0},{12.25f,-2.73f},{12.63f,-7.19f},{13.55f,-11.71f},
    {15.34f,-14.69f},{15.68f,-18.07f},{15.72f,-21.36f},{13.55f,-22.11f},
    {9.94f,-21.63f}};
constexpr Point northFarmLane[]{
    {5.74f,0.52f},{5.54f,-2.32f},{3.87f,-4.82f},{2.61f,-6.82f},
    {2.57f,-10.02f},{2.42f,-13.63f},{3.01f,-17.16f},{2.33f,-20.06f},
    {-2.14f,-20.61f},{-7.72f,-20.16f},{-13.86f,-19.41f},{-20.5f,-19.46f}};
constexpr Point southLane[]{
    {11,0},{12.23f,3.06f},{12.54f,7.03f},{12.36f,11.83f},
    {11.72f,15.99f},{14.75f,16.55f},{20.75f,15.75f}};
constexpr Point southWestLane[]{
    {-5.66f,3.79f},{-4.31f,6.91f},{-4.44f,10.65f},{-8.01f,10.21f},
    {-12.06f,10.4f},{-16.29f,11.05f},{-18.32f,13.92f},{-19.11f,16.79f},
    {-14.22f,17.02f},{-8.32f,17.09f}};
constexpr Point craftLane[]{
    {-5.38f,-2.43f},{-6.19f,-4.76f},{-10.31f,-4.99f},{-16.83f,-4.87f},
    {-22.01f,-4.06f}};
constexpr Point farfieldLane[]{
    {-2.14f,-20.61f},{-7.72f,-20.16f},{-10.44f,-19.76f},{-10.58f,-23.46f},
    {-10.07f,-27.32f},{-6.44f,-27.53f},{-0.33f,-27.44f},{7.04f,-27.57f}};
constexpr Point nearfieldLane[]{
    {5.74f,0.52f},{5.54f,-2.32f},{3.87f,-4.82f},{2.61f,-6.82f},
    {2.57f,-10.02f},{2.42f,-13.63f},{3.01f,-17.16f},{2.33f,-20.06f},
    {6.24f,-20.84f},{10.46f,-21.63f}};
constexpr Point southHeathLane[]{
    {11,0},{12.23f,3.06f},{12.54f,7.03f},{12.36f,11.83f},
    {11.72f,15.99f},{8.46f,18.36f},{2.8f,18.81f},{-4.11f,18.22f},
    {-8.64f,17.03f}};
struct Holding {
  Kind kind;
  Point centre;
  std::span<const Point> road;
};
constexpr Holding holdings[]{
  // The common and the two smaller neighbourhood markets.
  {Market,{-10.64f,-0.51f},westLane},
  {Market,{8.78f,-11.48f},eastLane},
  {Market,{8.08f,11.51f},southLane},
  // Fields face the headlands on each side of the working track.
  {Farm,{-6.8f,-23.87f},northFarmLane},
  {Farm,{0,-24.14f},northFarmLane},
  {Farm,{6.5f,-24.14f},nearfieldLane},
  {Farm,{-6.11f,-31.18f},farfieldLane},
  {Farm,{0.44f,-31.22f},farfieldLane},
  {Farm,{7.11f,-30.95f},farfieldLane},
  // The market street continues into two runs of small cottages.
  {House,{-8.2f,6.98f},westLane},
  {House,{-13.44f,7.29f},westLane},
  {House,{-16.3f,0.45f},westLane},
  {House,{-19.19f,7.52f},westLane},
  {House,{-21.28f,0.29f},westLane},
  {House,{-24.8f,6.95f},westLane},
  {House,{-26.88f,-0.36f},westLane},
  // Farmhouses grouped along the upper lane.
  {House,{-17.1f,-15.77f},northFarmLane},
  {House,{-11.59f,-15.26f},northFarmLane},
  {House,{-6.27f,-15.11f},northFarmLane},
  {Hall,{-0.72f,-16.49f},northFarmLane},
  {House,{6.6f,-16.96f},northFarmLane},
  {House,{-13.66f,-22.93f},northFarmLane},
  {House,{-18.89f,-23.2f},northFarmLane},
  // The ore district beyond the far bend of the gate road.
  {House,{11.85f,-18.57f},eastLane},
  {House,{19.65f,-18.52f},eastLane},
  {Hall,{13.28f,-25.92f},eastLane},
  {House,{18.93f,-25.09f},eastLane},
  {House,{19.67f,-12.11f},eastLane},
  // Two rows separated by the glade at the coppice edge.
  {House,{15.56f,12.77f},southLane},
  {House,{20.f,12.15f},southLane},
  {House,{14.28f,20.24f},southLane},
  {House,{19.44f,19.46f},southLane},
  {House,{2.31f,15.31f},southHeathLane},
  {House,{-3.77f,14.69f},southHeathLane},
  {House,{-9.49f,13.78f},southWestLane},
  {House,{-14.51f,13.84f},southWestLane},
  {Hall,{-11.41f,20.89f},southWestLane},
  {House,{-16.91f,20.87f},southWestLane},
  // The short row facing the rear of the market.
  {Hall,{-10.18f,-8.82f},craftLane},
  {House,{-15.78f,-8.46f},craftLane},
  {House,{-21.69f,-7.65f},craftLane},
};
}

Parcel frontierAddress(Point p,Kind k){
  for(const auto& lot:holdings){
    if(k!=lot.kind||(lot.centre-p).sq()>sq(.24f))continue;
    float nearest=1000;
    Point toward{};
    for(size_t i=1;i<lot.road.size();++i){
      Lane street{lot.road[i-1],lot.road[i],1};
      Point to=street.closest(p)-p;
      if(to.sq()<nearest){toward=to;nearest=to.sq();}
    }
    return {p,toward.unit(),lot.road};
  }
  return {};
}

// An optional established settlement. Every building and deposit is an
// ordinary world object. Residents enter as civilians with a household, not
// combat units. The watch still has to contract, train, equip and pay them.
void World::frontier(int player) {
  auto &side = sides[player];
  Point centre = side.capital;
  const District district(centre);
  Point forward=district.forward, across=district.side;
  auto at = [&](float x, float z) { return centre + forward * x + across * z; };
  auto face = [&](Kind k, float x, float z, Point door) {
    auto &site = objects[spawn(k, player, at(x, z))];
    site.angle = site.lastAngle = steady::atan2(door.x, door.z);
    return site.id;
  };
  // Alternate the forest and mining regions by seat, rotating the first
  // specialty with the map seed. Both sides depend on the other industry.
  const bool woodland = ((centre.z > 0) + (centre.x < 0) + config.seed) % 2 == 0;
  side.stock = {220, woodland ? 260 : 126, 90, 420};
  side.ore = woodland ? 12 : 48;
  side.base = face(Town,0,0,forward);
  face(Barracks,.86f,9.14f,across*-1.f+forward*.17f);
  face(Range,-1.41f,-10.23f,across+forward*.21f);
  uint32_t state=hash(config.seed+player*997u);
  auto jitter=[&](float extent){return extent*(2*random(++state)-1);};
  std::vector<int> homes;
  for(const auto& lot:holdings){
    const Point p=lot.centre+Point{jitter(.109f),jitter(.109f)};
    const auto normal=frontierAddress(p,lot.kind).front;
    int id=face(lot.kind,p.x,p.z,forward*normal.x+across*normal.z);
    if(residence(lot.kind))homes.push_back(id);
  }
  face(Forge,8.32f,4.88f,forward*-1.f-across*.19f);
  face(Depot,16.84f,-4.06f,forward+across*.14f);

  for(float sign:{-1.f,1.f}){
    objects[spawn(Ore,-1,at(21.59f,sign*3.21f))].amount=woodland?10:310;
    objects[spawn(Rock,-1,at(29.42f,sign*10.9f))].amount=190;
    spawn(Berries,-1,at(28.35f,sign*5.7f));
  }
  // Split off a pair of pollards in the farm lane. The southern households
  // can reach fuel on foot without having to cross the entire town. Both
  // stems come from the original timber budget.
  int trees=woodland?30:5;
  auto plant=[&](Point p,float gap){
    if(!perimeter(config).clear(district.local(p),spec(Tree).radius+.72f))return false;
    for(int id=side.base;id<int(objects.size());++id){
      const auto& other=objects[id];
      if((other.p-p).sq()<sq(other.radius()+spec(Tree).radius+gap))return false;
    }
    objects[spawn(Tree,-1,p)].amount=woodland?115:14;
    --trees;
    return true;
  };
  for(Point verge:{Point{-6.08f,-10.67f},Point{4.61f,-8.7f}}){
    float x=verge.x+jitter(.086f),z=verge.z+jitter(.086f);
    plant(at(x,z),.21f);
  }
  // A sheltered sloping stand along the northern lane, in four staggered
  // drifts. All thirty stems or the five poor ones are real timber.
  for(int row=0;row<4&&trees;row++){
    for(int n=0;n<6+row&&trees;n++){
      float a=(63.5f+40.f*n/(5+row)+jitter(.43f))*pi/180;
      float r=21.77f+3.15f*row+jitter(.4f);
      plant(at(r*steady::cos(a),r*steady::sin(a)),.12f);
    }
  }
  // A deep gable or an unusually close neighbour can occupy one of the
  // inner spots. Move the remaining stems uphill, preserving the yield.
  for(int n=0;n<24&&trees;++n){
    float a=(58.f+5.4f*(n%12)+jitter(.54f))*pi/180;
    float r=34.34f+2.91f*(n/12)+jitter(.32f);
    plant(at(r*steady::cos(a),r*steady::sin(a)),.27f);
  }

  // Occupy the nearest clear landing for each partner; the opposite
  // frontage can be nearer than it appears on the angled outer streets.
  for(int k=side.base;k<int(objects.size());++k){
    const auto& o=objects[k];
    nav.obstacle(o.p,o.kind==Tree?.39f:o.radius());
  }
  for(int id:homes){
    const auto& home=objects[id];
    Point front{steady::sin(home.angle),steady::cos(home.angle)};
    for(int partner=0;partner<2;partner++){
      Point p{};
      for(int n=0;n<128;++n){
        float turn=(partner?1.f:-1.f)*(n%2?1.f:-1.f)*((n/2)%16)*.19635f;
        Point d=front*steady::cos(turn)+right(front)*steady::sin(turn);
        p=home.p+d*(home.radius()+.99f+.44f*(n/32))+right(d)*(partner?-.66f:.66f);
        if(!nav.clear(p))continue;
        int key=side.base;
        for(;key<int(objects.size());++key){
          const auto& other=objects[key];
          if((other.p-p).sq()<sq(other.radius()+.41f))break;
        }
        if(key==int(objects.size()))break;
      }
      auto& adult=objects[spawn(Worker,player,p)];
      adult.angle=adult.lastAngle=home.angle+(partner?.84f:-.84f)+jitter(.24f);
      while(int(people::bodyFor(adult.appearance))!=partner)
        adult.appearance=hash(adult.appearance+0x9e3779b9u);
      for(auto& item:adult.outfit.worn)item.fit=people::bodyFor(adult.appearance);
    }
  }
}
// A cut stand can yield a smaller second crop. No material enters an
// inventory until somebody contracts, fells and delivers the new timber.
void Community::growTimber() {
  std::erase_if(coppice, [&](const Stool &root) {
    const int id = root.tree;
    auto &tree = w.objects[id];
    if (tree.alive() || tree.kind != Tree)
      return true;
    // A foundation ends the rotation, even if demolished before maturity.
    for (int key : w.structures) {
      const auto &b = w.objects[key];
      if (b.alive() && Stool::overlaps(tree, b.p, b.radius()))
        return true;
    }
    if (w.tick < root.mature)
      return false;
    for (int key : w.actors) {
      const auto &u = w.objects[key];
      if (u.active() && Stool::overlaps(tree, u.p, u.radius()))
        return false;
    }
    tree.hp = tree.maxHp;
    tree.killed = -1;
    tree.amount = 24;
    w.sources.insert(std::ranges::lower_bound(w.sources, id), id);
    w.changed = true;
    return true;
  });
}
} // namespace battle::rts
