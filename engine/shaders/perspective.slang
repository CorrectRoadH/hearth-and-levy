// First-person pinhole path tracer. Primary, sun and secondary paths all
// visit both hardware acceleration structures in world coordinates.
#define ISO_PERSPECTIVE
[[vk::binding(11)]] Texture2DArray<float4> waves;
// A separate vertex stream lets a small flexible surface change shape
// without invalidating the acceleration structures of the static library.
[[vk::binding(41)]] StructuredBuffer<float> deformed;
[[vk::binding(42)]] StructuredBuffer<uint> deformedIndices;
float3 posedXYZ(uint i) { return float3(deformed[i],deformed[i+1],deformed[i+2]); }
#include "paths.slang"
#include "swell.slang"

float3 skyRadiance(float3 d){
  let sunCosine=saturate(dot(d,view.sunDirection));
  let glow=pow(sunCosine,490.);
  let disc=smoothstep(cos(view.sunRadius*1.25),cos(view.sunRadius*.76),sunCosine);
  var light=sky(d)+view.sunColour*(.058*glow+disc*16.);
  // High cirrus on the sky dome. Fade into the horizon before the grazing
  // footprint can exceed the size of a cloud wisp.
  if(d.y>.025){
    let uv=d.xz/(d.y+.07)*float2(.82,1.32);
    let p=float3(uv,7.1);
    let mass=.53*noise3(p)+.26*noise3(2.2*p)+.14*noise3(4.9*p)+.07*noise3(10.6*p);
    let haze=.66*smoothstep(.47,.8,mass)*smoothstep(.025,.32,d.y);
    light=lerp(light,view.horizon*(1.22+.55*mass)+view.sunColour*(.053+.082*glow),haze);
  }
  return light;
}

bool closestSurface(float3 eye,float3 dir,out Surface surface){
  let movingHit=figure(eye,dir,FAR,surface,1u);
  let hit=traceRay(eye,dir,movingHit?distance(eye,surface.p):FAR,false);
  if(hit.distance<=0.)return movingHit;
  let p=eye+dir*hit.distance;
  surface.p=p;
  surface.metal=0.;
  surface.glass=false;
  surface.lightingMask=2u;
  if(hit.source==GROUND_HIT){
    let bed=groundNormal(p.xz);
    let footprint=view.pixelsPerMetre*sqrt(max(.05,abs(dot(dir,bed))))/max(.03,hit.distance);
    float3 albedo,normal;
    terrainMaterial(p.xz,footprint,albedo,normal,surface.roughness);
    surface.colour=albedo;
    surface.n=normal;
    surface.baseNormal=bed;
  }else{
    let m=matterAt(hit,p);
    let leaf=dot(m.normal,m.normal)<.1;
    let n=leaf?normalize(float3(0.,1.,0.)-.36*dir):m.normal;
    surface.n=select(dot(n,dir)>0.,-n,n);
    surface.baseNormal=surface.n;
    surface.colour=m.albedo;
    surface.roughness=leaf?.68:.79;
  }
  return true;
}

// A foreground shield, a boat, or a bridge deck can win the primary ray.
// The water itself is evaluated in world space, so a reflection can see
// buildings and trees which are entirely outside the camera frustum.
bool meetsWater(float3 eye,float3 dir,float limit,out float3 point,out float depth){
  point=0.;depth=0.;
  if(view.water==WATER_NONE||dir.y>=-.0001)return false;
  let anchor=clamp(eye.xz+dir.xz*limit,world.corner+.5,world.corner+WINDOW-.5);
  let level=waterLevel(anchor);
  let distance=(level-eye.y)/dir.y;
  if(distance<=0.||distance>limit)return false;
  point=eye+distance*dir;
  let atlas=clamp(point.xz,world.corner+.5,world.corner+WINDOW-.5);
  depth=waterLevel(atlas)-groundHeight(atlas);
  return depth>0.;
}

float3 waterRay(float3 p,float3 direction,float3 light,float limit,out float travel){
  Surface b;
  let moving=figure(p,direction,limit,b,2u);
  let ray=traceRay(p,direction,moving?distance(p,b.p):limit,false);
  if(ray.distance>0.){
    travel=ray.distance;
    let place=p+travel*direction;
    let material=matterAt(ray,place);
    let n=select(dot(material.normal,material.normal)<.1,float3(0.,1.,0.),material.normal);
    let origin=place+n*.016;
    let direct=blocked(origin,light,24.,2u)?0.:saturate(dot(n,light))*visibility(origin,light,40.);
    return material.albedo*(.34*view.horizon+direct*view.sunColour/PI);
  }
  if(!moving){
    travel=limit;
    return direction.y>0.?skyRadiance(direction):float3(0.);
  }
  travel=distance(p,b.p);
  float visible;
  let sun=sunResponse(b,-direction,light,visible);
  return sun*visible+lampResponse(b,-direction)+b.colour*view.horizon*.24;
}

float3 surfaceLight(float3 p,float3 dir,float depth,float3 l,out float3 n){
  let footprint=distance(view.focus,p)/max(1.,view.pixelsPerMetre*sqrt(max(.02,-dir.y)));
  let sea=swellAt(p.xz,depth,world.ripple*windAt(p.xz),footprint,float2(0.));
  n=normalize(float3(-sea.slope.x,1.,-sea.slope.y));
  var mirror=reflect(dir,n);
  // At a grazing angle a wave can hide its own back face.
  mirror.y=abs(mirror.y);
  float reach;
  let reflected=waterRay(p+float3(0,.015,0),mirror,l,110.,reach);
  let fresnel=.0204+.9796*pow(1.-saturate(dot(-dir,n)),5.);
  let distanceFalloff=1.-exp(-.0045*reach);
  let gloss=lerp(reflected,sky(mirror),distanceFalloff*(reach<110.?1.:0.));
  let below=refract(dir,n,1./REFRACTION);
  float path;
  let bottom=waterRay(p-float3(0,.015,0),below,l,18.,path);
  // groundMatter already includes the light lost over a vertical path.
  // Add the extra optical length of an oblique path below the surface.
  let filter=exp(-world.waterAbsorption*max(0.,path-depth));
  let haze=world.waterTint*(view.horizon+view.sunColour*saturate(l.y));
  let transmitted=bottom*filter+haze*(1.-exp(-world.waterAbsorption*path));
  return min(float3(9.),lerp(transmitted,gloss,fresnel));
}

// entry: perspectivePaths compute
[shader("compute")]
[numthreads(8,8,1)]
void perspectivePaths(uint3 id:SV_DispatchThreadID){
  if(any(id.xy>=settings.xy))return;
  let i=int2(id.xy);
  let count=settings.z;
  let offset=float2(i)+.5-.5*float2(settings.xy);
  let eye=view.focus;
  seed=scramble(id.x*9161u+id.y*39133u);
  let tile=(id.x>>1u)*3119u+(id.y>>1u)*239177u;
  let quadrant=(id.x&1u)+2u*(id.y&1u);
  let turn=(quadrant>>1u)|((quadrant&1u)<<1u);
  let rotation=random2();
  let scatterTurn=stratified(quadrant^(quadrant>>1u),tile);
  let sunTurn=float2(stratified(quadrant,tile+7),stratified(turn,tile+13));
  let bounceTurn=float2(stratified(quadrant,tile+23),stratified(turn,tile+39));
  float3 sun=0,indirect=0,colour=0,normal=0,air=0;
  float lit=0,depth=0,hits=0,metal=0;
  for(uint k=0;k<count;k++){
    let t=float(k)/float(count);
    var jitter=frac(rotation+float2(t,float(k)*.61803399))-.5;
    if(count==1)jitter=float2(0.);
    if(count==2)jitter=float2(rotation.x>.5?.25:-.25,.25)*(k==0?1.:-1.);
    let xy=offset+jitter;
    let d=normalize(-view.toEye*view.pixelsPerMetre+view.right*xy.x-view.up*xy.y);
    Surface h;
    let found=closestSurface(eye,d,h);
    let l=sunSample(frac(sunTurn+float2(t,count==2?t:float(k)*.41421356)));
    float3 surface;
    float water;
    if(meetsWater(eye,d,found?distance(eye,h.p):FAR,surface,water)){
      hits++;
      let z=dot(surface-eye,view.toEye);
      if(view.debugView==6u){
        sun+=float3(1./(1.-.17*z));
        continue;
      }
      float3 n;
      let light=surfaceLight(surface,d,water,l,n);
      sun+=light;
      lit+=luminance(light);
      depth+=z;
      normal+=n;
      metal+=.95;
      continue;
    }
    if(!found){
      air+=skyRadiance(d);
      continue;
    }
    hits++;
    let z=dot(h.p-eye,view.toEye);
    if(view.debugView==6u){
      sun+=float3(1./(1.-.17*z));
      continue;
    }
    float visible;
    let direct=min(float3(12),sunResponse(h,-d,l,visible));
    let lamps=lampResponse(h,-d);
    sun+=direct+lamps;
    lit+=luminance(direct)*visible+luminance(lamps);
    // Close smooth finishes benefit from more bounce directions per
    // primary hit. Coarse timber, terrain and cloth retain their own
    // detail without the extra rays. No history follows a fast swing.
    let rays=h.lightingMask==4u&&h.roughness<.665&&count<=4u?3u:1u;
    float3 material=0.,radiance=0.;
    [loop]
    for(uint r=0;r<rays;r++){
      let index=float(k+r*count);
      let phase=t+float(r)/float(count*rays);
      let direction=frac(bounceTurn+float2(phase,rays==1&&count==2?t:index*.61803399));
      let lobe=frac(scatterTurn+(count*rays>2?index*.75487766:phase));
      radiance+=scatter(h,-d,l,lobe,direction,material);
    }
    indirect+=radiance/float(rays)+h.colour*fireLight(h.p,h.n);
    colour+=material;
    depth+=z;
    normal+=h.baseNormal;
    metal+=h.metal;
  }
  if(view.debugView==6u){
    result[i]=float4(sun/count,1.);
    return;
  }
  if(hits==0){
    result[i]=float4(air/count,0.);
    response[i]=float4(0.);
    return;
  }
  let n=normal*rsqrt(max(dot(normal,normal),1e-10));
  let cameraNormal=float3(dot(n,view.right),-dot(n,view.up),dot(n,view.toEye));
  guide[i]=float4(cameraNormal*(1.+metal/hits),depth/hits);
  // Mixed sky/surface coverage is carried by the response rather than
  // alpha composited against a different camera's framebuffer.
  result[i]=float4(sun/count,hits/count);
  response[i]=float4(colour/count,0.);
  bounce[i]=float4(indirect/max(colour,float3(.0001)),lit/max(luminance(sun),.0001));
}
