#include "stride.hpp"

namespace battle {
void Stride::advance(float metres,float seconds,float size){
  // Fixed simulation steps provide the two endpoints. Normalise distance
  // once for leg length, even on a slope or behind someone in a queue.
  const float distance=metres/size;
  const float pace=distance/seconds;
  const auto easeTo=[seconds](float x,float y,float rate){
    return x+std::clamp(y-x,-seconds*rate,seconds*rate);
  };
  amount=easeTo(amount,ease((pace-.06f)/.56f),5.f);
  run=easeTo(run,ease((pace-1.86f)/1.66f),4.2f);
  // Shorter steps under load and during pickup. Both the foot curve
  // and the clock use the same stride length, including mid-transition.
  const float walkSpan=std::clamp(.74f+.18f*pace,.70f,1.055f);
  const float runSpan=std::clamp(.57f+.094f*pace,.75f,1.06f);
  reach=easeTo(reach,std::lerp(walkSpan,runSpan,run),1.5f);
  const float length=std::lerp(people::walkLength,people::runLength,run)*reach;
  phase+=distance/length;
  phase-=std::floor(phase);
}
Stride Stride::between(const Stride& next,float a)const{
  float delta=next.phase-phase;
  delta-=std::round(delta);
  float p=phase+a*delta;
  return {p-std::floor(p),std::lerp(amount,next.amount,a),std::lerp(run,next.run,a),
          std::lerp(reach,next.reach,a)};
}

namespace people {
namespace {
using Key=std::array<int16_t,17>;
#include "stride_keys.inc"
using Sample=std::array<float,17>;
template<size_t N>
Sample sample(const Key (&clip)[N],float phase){
  const float f=(phase-std::floor(phase))*N;
  const size_t i=size_t(f)%N;
  const auto& a=clip[i];
  const auto& b=clip[(i+1)%N];
  Sample result;
  for(size_t j=0;j<result.size();++j)
    result[j]=std::lerp(float(a[j]),float(b[j]),f-std::floor(f))*.0001f;
  return result;
}
Sample read(bool female,float phase,float blend){
  if(blend>=1)return sample(female?runFemaleKeys:runKeys,phase);
  auto pose=sample(female?walkFemaleKeys:walkKeys,phase);
  if(blend>0){
    auto dash=sample(female?runFemaleKeys:runKeys,phase);
    for(size_t j=0;j<pose.size();++j)pose[j]=std::lerp(pose[j],dash[j],blend);
  }
  return pose;
}
}
StridePose stridePose(const Stride& state,bool female){
  StridePose pose;
  for(int k=0;k<2;k++){
    const float s=k?-1.f:1.f;
    const auto row=read(female,state.phase+.5f*k,state.run);
    if(k==0){
      pose.shift=row[0];pose.lift=row[1];pose.pelvis=row[2];pose.rock=row[3];
      pose.twist=row[4];pose.lean=row[5];pose.bank=row[6];
    }
    // The fighter has a higher ankle and one stiff boot instead of
    // independent toe joints. Roll about its heel and toe, never the ankle.
    float angle=row[10];
    pose.pitch[k]=angle;
    const float pivot=angle>0?.187f:-.072f;
    const float floor=.099f*std::cos(angle)+pivot*std::sin(angle);
    pose.ankle[k]={row[7]*s,std::max(row[8]+.008f,floor),
                   row[9]*state.reach+(.187f-.134f)*(1-std::cos(std::max(0.f,angle)))};
    // Grip joints are below the source wrists, along their forearms.
    const V wrist{s*row[11],row[12]-.042f,row[13]};
    pose.elbow[k]={s*row[14],row[15]-.042f,row[16]};
    pose.hand[k]=wrist+(wrist-pose.elbow[k])*.26f;
  }
  return pose;
}
} // namespace people
} // namespace battle
