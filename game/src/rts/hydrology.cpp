#include "hydrology.hpp"
#include "world.hpp"
#include "terrain.hpp"
#include <climits>
#include <queue>

namespace battle::rts {
namespace {
// Tidewater. As in the RPG's Course, a cubic through surveyed stations
// carries the changing width of the river. The channel is monotone in
// z so the host can precompute the cross sections once per metre.
struct Station { float x,z,span; };
constexpr Station course[]{
  {-6,-318,7},{-23,-280,9},{-34,-252,14},{-13,-218,11},{14,-199,12},
  {29,-169,16},{9,-141,11},{0,-113,13},{0,-100,14},{-5,-81,18},
  {-21,-62,14},{-14,-43,11},{0,-24,13},{0,-9,13},{6,8,16},
  {16,24,16},{7,41,18},{0,59,17},{0,73,17},{-5,93,23},
  {-8,113,30},{4,130,45},{9,152,79},{0,195,160},{0,310,245}
};
// Three independent crossings prevent a garrison or a queue of carts
// monopolising the entire valley. Banks are outside the railings.
constexpr Bridge spans[]{
  {{-24,-106},{24,-106},6.f},
  {{-24,-16},{24,-16},6.f},
  {{-30,66},{30,66},6.f}
};
constexpr float blend(float a,float b,float t){return a+(b-a)*t;}
float cubic(float a,float b,float c,float d,float t){
  return b+.5f*t*(c-a+t*(2*a-5*b+4*c-d+t*(3*(b-c)+d-a)));
}
Station section(float z){
  size_t i=1;
  while(i+3<std::size(course)&&z>course[i+1].z)++i;
  const auto &a=course[i-1],&b=course[i],&c=course[i+1],&d=course[i+2];
  const float t=std::clamp((z-b.z)/(c.z-b.z),0.f,1.f);
  return {cubic(a.x,b.x,c.x,d.x,t),z,cubic(a.span,b.span,c.span,d.span,t)};
}
float smoothMin(float a,float b,float k){
  const auto f=std::max(k-std::abs(a-b),0.f);
  return std::min(a,b)-.25f*f*f/k;
}
// The immutable signed shoreline is shared across simultaneously running
// worlds and guests. Bilinear samples keep navigation, banks and beaches
// in agreement, including where a tidal creek meets the open sea.
struct Coast {
  static constexpr int extent=int(edge)+34, stride=2*extent+1;
  std::vector<float> shore;
  std::array<std::vector<float>,stride> dry;
  Coast():shore(stride*stride){
    for(int j=-extent;j<=extent;++j){
      const float z=float(j);
      const auto river=section(z);
      const float reach=std::sqrt(1+sq(.5f*(section(z+1).x-section(z-1).x)));
      for(int i=-extent;i<=extent;++i){
        const float x=float(i);
        const float tide=1.46f*steady::sin(.18f*z+.092f*x)+.67f*steady::sin(.47f*z-.22f*x)+
                         .29f*steady::cos(.63f*x+.81f*z);
        float riverbank=(std::abs(x-river.x)-river.span)/reach+tide;
        float coast=167.f+12*steady::sin(.039f*x)+5*steady::cos(.113f*x)+tide-z;
        // Two sheltered inlets in the ocean-facing headlands.
        for(auto c:{Point{-141,162},Point{112,167}}){
          const auto a=(x-c.x)*.83f,b=(z-c.z)*1.09f;
          coast=smoothMin(coast,std::sqrt(a*a+b*b)-26.f+tide,9.f);
        }
        const auto d=smoothMin(coast,riverbank,16.f);
        shore[size_t(j+extent)*stride+i+extent]=d;
        // Sparse public bank index. No players, obstacles or discoveries
        // are stored here. A town looking for its first landing need only
        // consider the handful of dry sites within gangway reach.
        if(d<=12.f&&d>=bankWidth({x,z})+spec(Kind::Wharf).radius)
          dry[j+extent].push_back(x);
      }
    }
  }
  float sample(Point p)const{
    const float x=std::clamp(p.x+extent,0.f,float(stride-1));
    const float z=std::clamp(p.z+extent,0.f,float(stride-1));
    const int i=std::min(int(x),stride-2), j=std::min(int(z),stride-2);
    const float* bank=&shore[size_t(j)*stride+i];
    return blend(blend(bank[0],bank[1],x-i),blend(bank[stride],bank[stride+1],x-i),z-j);
  }
  // Intersect the exact bilinear coast as the boat crosses each metre
  // cell. Its signed distance along a straight line is quadratic, so
  // endpoints plus a possible interior maximum cover the entire span.
  bool clear(Point a,Point b,float limit)const{
    const auto d=b-a;
    auto first=[](float p,float v){
      return v<0?int(std::ceil(p))-1:int(std::floor(p));
    };
    int col=first(a.x,d.x),row=first(a.z,d.z);
    auto crossAt=[](int cell,float origin,float delta){
      return delta==0?2.f:(cell+(delta>0)-origin)/delta;
    };
    float t=0,h=sample(a);
    while(t<1.f){
      const float tx=crossAt(col,a.x,d.x),tz=crossAt(row,a.z,d.z);
      const float end=std::min(1.f,std::min(tx,tz));
      const auto* v=&shore[size_t(row+extent)*stride+col+extent];
      const Point p=a+d*end;
      const float last=blend(blend(v[0],v[1],p.x-col),
                             blend(v[stride],v[stride+1],p.x-col),p.z-row);
      if(last>limit)return false;
      const float curve=(v[0]+v[stride+1]-v[1]-v[stride])*d.x*d.z*sq(end-t);
      if(curve<0&&std::abs(last-h)<-curve){
        const float u=.5f-.5f*(last-h)/curve;
        if(blend(h,last,u)-curve*u*(1-u)>limit)return false;
      }
      if(tx<=end)col+=d.x>0?1:-1;
      if(tz<=end)row+=d.z>0?1:-1;
      t=end;
      h=last;
    }
    return true;
  }
};
const Coast& coastline(){
  static const Coast map;
  return map;
}
bool overDeck(Point p,float room){
  for(auto& span:spans)
    if(std::abs(p.z-span.a.z)<=span.width*.5f-room&&p.x>=span.a.x&&p.x<=span.b.x)
      return true;
  return false;
}
}
float bankDistance(const Settings& s,Point p){
  if(s.map!=Map::Estuary||!std::isfinite(p.x)||!std::isfinite(p.z))return 1000.f;
  return coastline().sample(p);
}
float bankWidth(Point p){
  // The swift reaches are narrow and steep. Below the last crossing
  // a wider beach slopes gently into the sheltered inlets.
  const float windward=.5f+.5f*steady::cos(.092f*p.x+.067f*p.z);
  const float shore=std::clamp((p.z-94.f)/45.f,0.f,1.f);
  return 4.f+1.35f*windward+(3.4f+3.6f*windward)*shore;
}
float waterDepth(const Settings& s,Point p){
  if(s.map!=Map::Estuary)return -1000.f;
  const float d=bankDistance(s,p);
  if(d<0)return std::min(-d*.4f,6.2f+std::min(9.f,.06f*std::max(p.z-95.f,0.f)));
  const float t=std::min(1.f,d/bankWidth(p));
  return (waterLevel-heightAt(p.x,p.z))*(t*(.69f+t*(1.62f-1.31f*t)));
}
bool onBridge(const Settings& s,Point p){
  return s.map==Map::Estuary&&overDeck(p,0);
}
std::span<const Bridge> bridges(const Settings& s){
  if(s.map==Map::Estuary)return spans;
  return {};
}
bool landPassage(const Settings& s,Point p,float radius){
  if(!std::isfinite(p.x)||!std::isfinite(p.z)||!std::isfinite(radius)||radius<0)return false;
  if(s.map!=Map::Estuary)return true;
  return bankDistance(s,p)>=bankWidth(p)+radius||overDeck(p,radius);
}
bool navigableWater(const Settings& s,Point p,float radius){
  if(s.map!=Map::Estuary||!std::isfinite(radius)||radius<0||
     std::max(std::abs(p.x),std::abs(p.z))>edge-radius-1.f||
     bankDistance(s,p)>-1.1f-radius)return false;
  // Boats pass under the spans. The only obstacles below the decks
  // are the piers at either side of each twelve-metre sailing channel.
  for(auto& span:spans){
    if(std::abs(p.z-span.a.z)>3.7f+radius)continue;
    const float x=std::abs(p.x);
    if(std::abs(x-6.f)<.96f+radius||std::abs(x-18.f)<.96f+radius)return false;
  }
  return true;
}
std::optional<Berth> berth(const Settings& s,Point shore,float reach){
  if(s.map!=Map::Estuary||!std::isfinite(reach)||reach<7.f||reach>edge||
     !landPassage(s,shore)||onBridge(s,shore)||bankDistance(s,shore)>reach)
    return {};
  // Aim for the deepest clear berth. Looking only for a boat centre
  // leaves the 4 x 2.2 metre pontoon standing high on the beach.
  static const auto bearings=[]{
    std::array<Point,64> options{};
    for(int i=0;i<int(options.size());++i){
      const float a=2*pi*i/options.size();
      options[i]={steady::sin(a),steady::cos(a)};
    }
    return options;
  }();
  std::optional<Berth> result;
  float best=1.e9f;
  for(auto dir:bearings){
    const Point boat=shore+dir*reach;
    if(!navigableWater(s,boat,1.f)||overDeck(boat,-3.6f))continue;
    const Point quay=boat-dir*3.4f,across=right(dir)*2.f;
    if(overDeck(quay,-3.2f)||overDeck((quay+shore)*.5f,-2.f))continue;
    float high=bankDistance(s,quay);
    for(float z:{-1.1f,1.1f})for(float x:{-1.f,1.f})
      high=std::max(high,bankDistance(s,quay+across*x+dir*z));
    if(high>.34f)continue;
    float score=high+.33f*bankDistance(s,boat)+.3f*bankDistance(s,quay);
    if(score>=best)continue;
    best=score;
    result=Berth{boat,quay,steady::atan2(dir.x,dir.z)};
  }
  return result;
}
std::optional<Point> mooring(const Settings& s,Point shore,float reach){
  if(auto landing=berth(s,shore,reach))return landing->boat;
  return {};
}
std::optional<Point> wharfSite(const World& w,int player,Point near,float radius){
  if(w.config.map!=Map::Estuary||player<0||player>=players||
     !std::isfinite(radius)||radius<0||radius>55.f||
     !std::isfinite(near.x)||!std::isfinite(near.z)||
     std::max(std::abs(near.x),std::abs(near.z))>edge)return {};
  const auto& vision=w.sight[player];
  const float size=spec(Kind::Wharf).radius;
  auto surveyed=[&](Point p){
    if(!w.config.fog)return true;
    // No inferred occupancy from an unseen neighbour at the edge of
    // vision. Check the cells that could contain a blocking structure
    // before asking the world's collision query.
    const float reach=size+spec(Kind::Town).radius+siteGap(Kind::Wharf,Kind::Town);
    const auto lo=Vision::cell(p-Point{reach,reach}),hi=Vision::cell(p+Point{reach,reach});
    for(int j=lo/Vision::side;j<=hi/Vision::side;++j){
      const float dz=std::max(0.f,std::abs(2*j+1-edge-p.z)-1);
      for(int i=lo%Vision::side;i<=hi%Vision::side;++i){
        if(vision.tiles[j*Vision::side+i]==2)continue;
        const float dx=std::max(0.f,std::abs(2*i+1-edge-p.x)-1);
        if(dx*dx+dz*dz<reach*reach)return false;
      }
    }
    return true;
  };
  auto legal=[&](Point p){
    return vision.at(p)==2&&bankDistance(w.config,p)<=12.f&&landPassage(w.config,p,size)&&
           !onBridge(w.config,p)&&surveyed(p)&&w.canPlace(player,Kind::Wharf,p);
  };
  if(legal(near))return near;
  struct Site {float distance2;Point ground;};
  std::vector<Site> sites;
  auto consider=[&](Point p){
    const float d=(near-p).sq();
    if(d>radius*radius||!d||vision.at(p)!=2)return;
    sites.push_back({d,p});
  };
  // A fine grid under the pointer. A wider survey uses the sparse
  // shoreline chart. Both are anchored in world space, eliminating
  // drift as the mouse or a distant scout moves.
  if(radius<=8.f){
    const auto start=std::ceil((near.z-radius)*2.f)*.5f;
    const auto left=std::ceil((near.x-radius)*2.f)*.5f;
    for(float z=start;z<=near.z+radius;z+=.5f)
      for(float x=left;x<=near.x+radius;x+=.5f)
        if(bankDistance(w.config,{x,z})<=12.f)consider({x,z});
  }else{
    const auto& chart=coastline();
    int start=std::max(-int(edge),int(std::ceil(near.z-radius)));
    int end=std::min(int(edge),int(std::floor(near.z+radius)));
    for(int z=start;z<=end;++z)
      for(float x:chart.dry[z+Coast::extent])consider({x,float(z)});
  }
  std::ranges::sort(sites,[](const Site& a,const Site& b){
    if(a.distance2!=b.distance2)return a.distance2<b.distance2;
    if(a.ground.z!=b.ground.z)return a.ground.z<b.ground.z;
    return a.ground.x<b.ground.x;
  });
  for(const auto& site:sites)if(legal(site.ground))return site.ground;
  return {};
}

std::vector<Point> waterRoute(const Settings& s,Point from,Point to,float radius){
  if(!navigableWater(s,from,radius)||!navigableWater(s,to,radius))return {};
  auto clear=[&](Point a,Point b){
    // Clip to each bridge's depth. Testing only spaced points can
    // miss a glancing contact with the corner of a masonry cutwater.
    if(a.z>b.z)std::swap(a,b);
    const auto d=b-a;
    for(const auto& span:spans){
      const float lo=span.a.z-3.7f-radius,hi=span.a.z+3.7f+radius;
      if(a.z>hi||b.z<lo)continue;
      float left=a.z>=lo?a.x:a.x+d.x*(lo-a.z)/d.z;
      float right=b.z<=hi?b.x:a.x+d.x*(hi-a.z)/d.z;
      if(left>right)std::swap(left,right);
      for(float pier:{-18.f,-6.f,6.f,18.f})
        if(left<pier+.96f+radius&&right>pier-.96f-radius)return false;
    }
    return coastline().clear(a,b,-1.1f-radius);
  };
  if(clear(from,to))return {to};
  // Ships cannot share the land grid. Search only when a new voyage
  // requires a turn, then remove unnecessary bends in open water.
  constexpr int stride=3, side=int(2*edge)/stride+1;
  auto centre=[](int key){return Point{float(key%side*stride)-edge,float(key/side*stride)-edge};};
  auto nearest=[&](Point p){
    int best=-1;
    float gap=sq(9.f);
    const int col=int((p.x+edge)/stride),row=int((p.z+edge)/stride);
    for(int j=std::max(0,row-2);j<=std::min(side-1,row+3);++j)
      for(int i=std::max(0,col-2);i<=std::min(side-1,col+3);++i){
        int key=i+side*j;
        Point q=centre(key);
        if((q-p).sq()>=gap||!navigableWater(s,q,radius)||!clear(p,q))continue;
        gap=(q-p).sq();best=key;
      }
    return best;
  };
  const int start=nearest(from),end=nearest(to);
  if(start<0||end<0)return {};
  struct Step {
    int key,paid,estimate;
    bool operator<(const Step& other)const{
      return estimate==other.estimate?key>other.key:estimate>other.estimate;
    }
  };
  std::priority_queue<Step> queue;
  std::vector<int> cost(side*side,INT_MAX),back(side*side,-1);
  queue.push({start,0,0});
  cost[start]=0;
  while(!queue.empty()){
    const auto [key,paid,estimate]=queue.top();
    queue.pop();
    if(key==end)break;
    if(paid>cost[key])continue;
    for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx){
      const int x=key%side+dx,z=key/side+dz;
      if(x<0||z<0||x>=side||z>=side)continue;
      const int next=x+z*side,bill=paid+(dx&&dz?14:10);
      if(cost[next]<=bill||!navigableWater(s,centre(next),radius)||!clear(centre(key),centre(next)))continue;
      cost[next]=bill;back[next]=key;
      const int u=std::abs(x-end%side),v=std::abs(z-end/side);
      queue.push({next,bill,bill+10*std::max(u,v)+4*std::min(u,v)});
    }
  }
  if(cost[end]==INT_MAX)return {};
  std::vector<Point> bends{to};
  for(int key=end;key!=-1;key=back[key])bends.push_back(centre(key));
  std::vector<Point> result;
  for(int n=int(bends.size())-1;n>=0;){
    while(n>0&&clear(from,bends[n-1]))--n;
    from=bends[n--];
    result.push_back(from);
  }
  return result;
}
} // namespace battle::rts
