[[vk::binding(0)]] Texture2D<float4> traced;
[[vk::binding(1)]] Texture2D<float4> guide;

// Spatial filtering only. A history buffer leaves trails on fast-moving blades.
// Stop at silhouettes, normal discontinuities, material boundaries and cast shadows.
// entry: showPaths fragment
[shader("fragment")]
float4 showPaths(float4 pos:SV_Position):SV_Target {
  let p=int2(pos.xy);
  let base=traced[p];
  let g=guide[p];
  if(g.w<.01 || base.a<.65)return base;
  float3 sum=base.rgb;
  float weight=1;
  for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){
    let d=x*x+y*y;
    if(d>5 || d==0)continue;
    let q=p+int2(x,y);
    let v=traced[q];
    let surface=guide[q]-g;
    let diff=v.rgb-base.rgb;
    let w=exp2(-.37*d-16.0*dot(surface,surface)-10.0*dot(diff,diff));
    sum+=v.rgb*w;
    weight+=w;
  }
  return float4(sum/weight,base.a);
}
