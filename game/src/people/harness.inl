// Construction of the linked armour. Coordinates are metres in the frame of the
// associated bone. Open plates overlap the mail below, including at bent joints.
bool fine() const { return n>24; }
bool middle() const { return n>12; }

template<class F> void sheet(int across,int rows,F point, Paint finish) {
  for(int j=0;j<=rows;j++)for(int i=0;i<=across;i++){
    const float x=float(i)/across,y=float(j)/rows;
    const auto du=point(std::min(x+.002f,1.f),y)-point(std::max(x-.002f,0.f),y);
    const auto dv=point(x,std::min(y+.002f,1.f))-point(x,std::max(y-.002f,0.f));
    auto k=vertex(point(x,y),du.cross(dv).unit(),finish);
    if(i && j)quad(k-across-2,k-across-1,k,k-1);
  }
}
void pin(V p,float r=.0055f,Paint mat=brass){
  if(!middle())return;
  turn({{-r*.83f,.001f,.001f},{0,r,r},{r*.87f,.001f,.001f}},mat,shift(p),6);
}
void tube(V a,V b,float radius,Paint mat,int count=6){
  V d=b-a,y=d.unit();
  V x=(std::abs(y.y)>.92f?V{0,0,1}:V{0,1,0}).cross(y).unit();
  turn({{0,radius,radius},{std::sqrt(d.dot(d)),radius,radius}},mat,{x,y,x.cross(y),a},count);
}
template<class F> void piping(int steps,F curve,float r,Paint mat){
  for(int i=0;i<steps;i++)tube(curve(float(i)/steps),curve(float(i+1)/steps),r,mat);
}
void helm(int style){
  joint=std::array{2u,18u,19u}[style];
  bool point=style==1, brim=style==2;
  Paint ironCap=brim?iron:point?blueSteel:steel;
  // The dark lining is visible through the sight and the punched breathing holes.
  turn({{-.139f,.084f,.094f},{-.088f,.098f,.118f},{.061f,.102f,.121f},{.112f,.012f,.012f}}, black);
  const auto skull=[&](float u,float b){
    float a=2*pi*u, x=std::sin(a), z=std::cos(a);
    const float angle=b*1.558f;
    float t=std::sin(angle);
    float w=std::cos(angle)*(point?1-.29f*t:1);
    float crest=(point?.060f:.025f)*std::pow(std::abs(z),14.f)*t;
    return V{x*.112f*w,.034f+t*(point?.117f:.126f)+crest,
      .141f*w*z-.013f-.021f*t-.017f*std::max(0.f,-z)*(1-t)};
  };
  sheet(n, fine()?14:7,skull,ironCap);
  const auto tail=[&](float u,float t){
    float a=1.03f+u*(2*pi-2.06f);
    float front=std::cos(a),side=std::sin(a);
    float rear=std::max(0.f,-front);
    float reach=point?.025f:brim?.027f:.107f;
    return V{side*(.112f+.008f*t*t),.045f-t*(.146f+.026f*rear*rear),
       -.014f+.154f*front-rear*reach*t*t};
  };
  sheet(n,4,tail,ironCap);
  if(middle()){
    piping(n/2,[&](float x){return tail(x,1);},.0035f,edge);
    for(int i=0;i<=8;i++)pin(tail(i/8.f,.19f),.0041f);
    // Raised comb, tapering toward the brow and nape.
    for(int side:{-1,1})sheet(2,n/2,[&](float u,float t){
      auto a=skull(t<.5f?0.f:.5f,1.f-std::abs(2*t-1));
      return a+V{side*.011f*(1-u),(.004f+.011f*u)*std::sin(t*pi),0};
    },blueSteel);
  }
  // Rolled visor with a vertical central ridge above the nose.
  auto visor=[&](float u,float v){
    float a=(u-.5f)*3.37f;
    float f=std::max(0.f,std::cos(a)),side=std::sin(a);
    return V{side*(.119f-.018f*v*v),
        .009f-v*(.132f-.037f*f)-.014f*std::abs(side),
        -.008f+(.149f-.025f*v)*f+std::pow(f,8.f)*((point?.074f:.023f)*std::sin(v*pi)+.017f)};
  };
  if(!brim){
    sheet(n,7,visor,point?steel:blueSteel);
    if(middle()){
      for(float h:{.005f,.973f})piping(n/2,[&](float v){return visor(v,h);},.0032f,edge);
      for(int side:{-1,1}){
        pin({.117f*side,.024f,-.005f},.014f,iron);
        pin({.124f*side,.025f,-.005f},.009f,brass);
        if(fine())for(int k=0;k<6;k++){
          float a=.5f+side*(.048f+.033f*k);
          for(int j=0;j<3;j++)pin(visor(a,.29f+.19f*j),.0046f,black);
        }
      }
    }
  }else{
    turn({{-.144f,.095f,.123f},{-.10f,.103f,.138f},{-.032f,.111f,.138f}},mail);
    turn({{-.02f,.18f,.208f,-.009f},{-.01f,.179f,.211f,-.009f},{.068f,.104f,.132f,-.012f}},steel);
    turn({{-.022f,.18f,.21f,-.009f},{-.014f,.181f,.212f,-.009f}},edge);
    band(-.016f,.116f,.146f,.046f,black);
  }
  if(!brim){
    const auto brow=[&](float u,float v){
      float a=2*pi*u,f=std::cos(a);
      return V{(.119f-.011f*v)*std::sin(a),.026f+.045f*v-.018f*std::abs(std::sin(a)),
         (.17f-.029f*v)*f-.009f};
    };
    sheet(n,3,brow,ironCap);
    if(middle())piping(n,[&](float u){return brow(u,0);},.0025f,edge);
    if(point)tube({0,.036f,.157f},{0,-.037f,.214f},.007f,steel);
  }
  // Fitted lower jaw guard whose tip projects beyond the mail collar.
  turn({{-.16f,.1f,.11f},{-.121f,.113f,.127f,.011f},{-.072f,.119f,.145f,.017f},
        {-.059f,.109f,.144f,.018f}},brim?mail:steel);
}
void torso(){
  joint=0;
  // The hem is shorter above the thighs so it clears each lifted knee.
  sheet(n*2,6,[&](float u,float v){
    float a=u*2*pi;
    float k=.009f*std::sin(16*a+v)*v+.004f*std::cos(33*a);
    return V{(.164f+.052f*v+k)*std::sin(a),.066f-v*(.227f+.041f*std::pow(std::sin(a),2.f))+.011f*std::cos(6*a)*v,
             (.131f+.045f*v+k)*std::cos(a)};
  },mail);
  if(middle()){
    // Floating cuisses hang from the waist.
    for(float side:{-1.f,1.f})for(int j=0;j<3;j++){
      const auto flap=[&](float u,float t){
        float h=(j+.89f-t)*.051f;
        float a=.11f+1.22f*u;
        return V{side*(.203f+h*.22f)*std::sin(a),-.018f-h-.017f*std::sin(u*pi),
                 (.17f+.24f*h+.014f*(1-t))*std::cos(a)};
      };
      sheet(n/3,3,flap,blueSteel);
      for(float x:{.12f,.87f})pin(flap(x,.29f),.004f);
    }
  }
  joint=1;
  turn({{-.076f,.175f,.137f},{.19f,.157f,.121f},{.37f,.2f,.137f,.021f},
        {.457f,.188f,.106f},{.541f,.094f,.098f}},dark);
  for(int i=0;i<4;i++){
    float a=i*.038f-.028f,w=.199f-.010f*i,d=.162f-.011f*i;
    turn({{a,w,d},{a+.007f,w+.001f,d+.003f},{a+.055f,w-.015f,d-.015f}},i==0?iron:blueSteel);
    if(middle())for(float k:{-.74f,.74f})pin({std::sin(k)*w,a+.016f,std::cos(k)*d});
  }
  // A narrow waist, a swept ridge over the sternum and a rounded upper chest.
  auto shell=[](float u,float v){
    float a=2*pi*u,c=std::cos(a),s=std::sin(a);
    float breast=std::pow(std::max(0.f,std::sin(pi*v)),.74f);
    float upper=std::sin(pi*v*.79f);
    float ridge=std::pow(std::abs(c),31.f);
    float end=ease((v-.78f)/.22f);
    float crease=.0022f*std::cos(24*a)*breast;
    return V{(.154f+.057f*upper*upper-.051f*end+crease)*s,
        .101f+v*.395f+.022f*end*c*c,
        (.123f+.039f*breast+.013f*ridge+crease-.019f*end)*c+.028f*breast};
  };
  sheet(n*2,14,shell,steel);
  if(middle()){
    for(int k:{-1,1}){
      for(float v:{.17f,.48f,.83f})pin(shell(k*.164f,v),.004f);
      // Shoulder leathers running over the plate.
      sheet(3,11,[&](float u,float v){
        const float a=v*pi;
        return V{k*(.121f+u*.034f),.37f+.133f*std::sin(a),.011f+.137f*std::cos(a)};
      },boots);
      for(float z:{-.118f,.144f})pin({k*.141f,.406f,z},.006f);
    }
    sheet(n,4,[&](float u,float t){
      float v=.016f+t*(.176f+.172f*std::pow(std::abs(std::cos(2*pi*u)),9.f));
      return shell(u,v)+V{std::sin(2*pi*u),0,std::cos(2*pi*u)}*(.004f+t*.009f);
    },blueSteel);
    for(int i=0;i<10;i++)pin({.169f*std::sin(i*pi*.2f),.122f,.142f*std::cos(i*pi*.2f)},.004f);
  }
  turn({{.069f,.184f,.144f},{.105f,.177f,.14f}},boots);
  if(middle()){
    box({0,.086f,.148f},{.062f,.041f,.009f},brass);
    box({0,.086f,.154f},{.051f,.03f,.007f},belt);
    tube({-.027f,.086f,.159f},{.013f,.086f,.158f},.003f,brass);
    box({-.168f,.048f,-.075f},{.105f,.105f,.093f},belt,yaw(-.53f));
    tube({.13f,.09f,.108f},{.175f,-.132f,.146f},.012f,boots);
  }
  turn({{.425f,.174f,.155f},{.511f,.152f,.141f},{.592f,.1f,.109f},{.652f,.088f,.101f}},mail);
  // A folded wool scarf is a small identification mark on close shots.
  sheet(n*2,8,[](float u,float h){
    float a=2*pi*u,r=.162f-.033f*h+.007f*std::sin(17*h+5*a);
    return V{r*std::sin(a),.472f+.072f*h+.024f*std::sin(a)-.064f*std::pow(std::abs(std::cos(a)),8.f)*(1-h),r*std::cos(a)};
  },wool);
}
void limbs(int k){
  float s=k?-1.f:1.f;
  joint=3+3*k;
  turn({{-.458f,.066f,.063f},{-.335f,.084f,.088f},{-.15f,.095f,.106f},{.025f,.086f,.086f}},mail);
  turn({{-.389f,.078f,.092f,.009f},{-.286f,.092f,.101f},{-.176f,.101f,.114f}},blueSteel);
  if(middle()){
    band(-.316f,.094f,.105f,.02f,belt);
    pin({s*.094f,-.305f,.02f});
  }
  joint++;
  turn({{-.434f,.046f,.052f},{-.35f,.051f,.058f},{-.177f,.069f,.083f,-.009f},
        {-.09f,.072f,.078f},{.028f,.065f,.068f}},boots);
  // Calf and shin have different profiles. The front ridge is raised enough
  // to catch a single sharp lengthwise highlight on the greave.
  sheet(n,10,[](float u,float t){
    float a=2*pi*u,f=std::cos(a);
    float swell=.024f*std::sin(t*pi*.76f);
    return V{(.053f+swell)*std::sin(a),-.394f+.333f*t,
      (.062f+swell+.008f*std::pow(std::max(f,0.f),10.f))*f-.01f*t};
  },steel);
  turn({{-.095f,.061f,.068f},{-.064f,.079f,.083f},{-.022f,.089f,.103f,.009f},{.021f,.087f,.108f,.011f},
        {.064f,.072f,.091f},{.083f,.063f,.077f}},blueSteel);
  if(middle()){
    for(int j=0;j<2;j++)band(-.349f+.177f*j,.064f+.016f*j,.075f+.017f*j,.017f,belt);
    pin({s*.089f,.002f,.044f},.009f);
    band(-.092f,.084f,.09f,.016f,iron);
    turn({{-.072f,.002f,.002f},{-.016f,.023f,.061f},{.052f,.008f,.027f}},iron,shift({s*.08f,0,-.02f}));
  }
  joint++;
  turn({{-.097f,.055f,.132f,.066f},{-.078f,.064f,.146f,.068f},{-.048f,.059f,.141f,.065f},
        {.018f,.054f,.081f,.008f},{.074f,.053f,.061f}},belt);
  int scales=fine()?7:3;
  for(int i=0;i<scales;i++){
    float from=float(i)/scales,to=(i+1.15f)/scales;
    sheet(n/2,3,[&](float u,float t){
      float a=u*pi,f=from+(to-from)*t;
      float w=.069f-.026f*f*f*f;
      return V{w*std::cos(a),-.076f+(.033f+.09f*(1-f)*(1-f)) *std::sin(a)+.006f*t,
             -.017f+.24f*f-.008f*std::sin(a)};
    },i==0?iron:blueSteel);
  }
  joint=9+2*k;
  turn({{-.345f,.054f,.058f},{-.224f,.071f,.077f},{-.122f,.081f,.082f},{.046f,.078f,.091f}},mail);
  turn({{-.283f,.066f,.065f},{-.195f,.08f,.083f},{-.12f,.081f,.086f}},iron);
  band(-.207f,.082f,.086f,.042f,wool);
  turn({{-.064f,.104f,.118f},{.035f,.104f,.123f},{.085f,.073f,.086f},{.106f,.005f,.007f}},steel);
  for(int j=0;j<3;j++){
    float y=-.157f+.047f*j,w=.089f+.009f*j;
    turn({{y,w,.11f+.007f*j},{y+.008f,w+.001f,.112f+.007f*j},{y+.07f,w-.011f,.093f+.007f*j}},j==0?iron:steel);
    for(float angle:{-.8f,.81f})pin({s*w*std::cos(angle),y+.023f,(.103f+.007f*j)*std::sin(angle)},.005f);
  }
  if(middle()){
    band(-.048f,.112f,.125f,.008f,edge);
    band(-.154f,.091f,.113f,.009f,brass);
    pin({s*.092f,-.241f,0},.007f);
  }
  joint++;
  turn({{-.357f,.036f,.04f},{-.255f,.047f,.046f},{-.112f,.059f,.062f},{.046f,.052f,.052f}},boots);
  turn({{-.072f,.063f,.063f},{-.031f,.074f,.082f},{.006f,.074f,.088f},{.062f,.053f,.052f}},iron);
  turn({{-.254f,.046f,.051f},{-.106f,.065f,.067f},{-.067f,.066f,.066f}},steel);
  if(middle()){
    band(-.139f,.064f,.07f,.016f,belt);
    pin({s*.067f,-.021f,0},.009f);
    band(-.238f,.066f,.068f,.011f,edge);
  }
  turn({{-.313f,.043f,.046f},{-.239f,.064f,.065f}},blueSteel);
  // A lined hand under the sliding plates. The shaft crosses the palm at
  // y=-.34 along the local z axis. Close both ends even at the coarsest detail.
  turn({{-.365f,0,0},{-.357f,.027f,.041f},{-.333f,.034f,.049f},
        {-.305f,.037f,.046f},{-.277f,.04f,.042f}},belt,shift({s*.01f,0,0}));
  auto link=[&](V a,V b,float r,Paint mat){
    V axis=b-a,y=axis.unit();
    V x=V{0,0,1}.cross(y).unit();
    float h=std::sqrt(axis.dot(axis));
    turn({{-.64f*r,0,0},{-.35f*r,.86f*r,.86f*r},{0,r,r},{h,r,r},
          {h+.35f*r,.89f*r,.89f*r},{h+.68f*r,0,0}},mat,
          {x,y,x.cross(y),a},fine()?12:7);
  };
  for(int j=0;j<4;j++){
    float z=.0345f-.023f*j,r=j==3?.0105f:.0118f;
    V knuckle{s*.039f,-.346f,z},bend{s*.023f,-.372f,z};
    link({s*.039f,-.314f,z},knuckle,r,blueSteel);
    link(knuckle,bend,r,steel);
    link(bend,{-s*.007f,-.376f,z},r*.94f,iron);
    link({-s*.007f,-.376f,z},{-s*.027f,-.354f,z},r*.91f,boots);
    if(fine())pin({s*.047f,-.349f,z},.0041f,edge);
  }
  link({-s*.022f,-.30f,.026f},{-s*.038f,-.332f,.036f},.018f,iron);
  link({-s*.038f,-.332f,.036f},{-s*.038f,-.359f,.008f},.014f,blueSteel);
  for(int j=0;j<3;j++){
    float y=-.291f-.014f*j;
    link({s*.041f,y,-.033f},{s*.041f,y+.003f,.033f},.009f,steel);
  }
}
void shield(){
  joint=13;
  // A convex heater. Paint follows the dished surface, with a rawhide binding,
  // handgrip and riveted straps on the back.
  const auto board=[](float u,float t){
    float x=u*2-1;
    float width=.291f*(.075f+.925f*std::sin(std::min(1.f,t*1.33f)*pi*.5f));
    float a=x*width;
    return V{a,-.43f+.75f*t-.021f*t*x*x,.113f-.92f*a*a};
  };
  int strips=fine()?32:16;
  for(int i=0;i<strips;i++){
    float u=float(i)/strips;
    // The painted chevron is cut into the same skin.
    for(int j=0;j<16;j++){
      float v=j/16.f;
      bool stripe=std::abs(v+.44f*std::abs(u+.5f/strips-.5f)-.64f)<.066f;
      sheet(1,1,[&](float a,float b){return board(u+a/strips,v+b/16);}, stripe?chalk:paint);
    }
  }
  sheet(n,13,[&](float u,float t){return board(u,t)-V{0,0,.029f};},wood);
  for(int j=0;j<4;j++){
    const auto border=[&](float f){
      return j<2?board(float(j),f):board(f,float(j-2));
    };
    sheet(n,2,[&](float f,float w){return border(f)-V{0,0,w*.03f};},belt);
    piping(n/2,border,.011f,iron);
    if(middle()){
      piping(n/2,[&](float t){return border(t)-V{0,0,.028f};},.009f,belt);
      for(int k=0;k<9;k++)pin(border((k+.5f)/9.f),.009f,steel);
    }
  }
  for(float side:{-1.f,1.f}){
    tube({-.163f,.079f*side,.05f},{.164f,.079f*side,.05f},.023f,boots);
    tube({0,.083f*side,.075f},{0,.048f*side,0},.015f,belt);
    for(float xx:{-.16f,.16f})pin({xx,.079f*side,.091f},.011f,blueSteel);
  }
  tube({0,-.06f,0},{0,.06f,0},.016f,belt);
  joint=20;
  const auto axis=shift({0,0,.045f})*pitch(pi/2);
  turn({{-.027f,fine()?.073f:.002f,fine()?.073f:.002f},{-.029f,.286f,.286f}},wood,axis);
  turn({{0,.285f,.285f},{.014f,.169f,.169f},{.026f,.042f,.042f}},paint,axis);
  turn({{-.038f,.286f,.286f},{-.012f,.298f,.298f},{.012f,.29f,.29f},{.014f,.267f,.267f}},iron,axis);
  turn({{.01f,.119f,.119f},{.028f,.11f,.11f},{.033f,.088f,.088f},{.096f,.068f,.068f},{.122f,.008f,.008f},{.1225f,0,0}},steel,axis);
  if(middle())for(int k=0;k<16;k++){
    float a=k*pi/8;
    for(float r:{.104f,.279f})pin({r*std::sin(a),r*std::cos(a),r>.2f?.059f:.075f},.006f,edge);
  }
  // Recess the grip into the boss. An actual opening leaves space for
  // the fingers. Bind the back boards and turn the iron rim onto them.
  if(fine()){
    for(float sign:{-1.f,1.f}){
      for(int i=0;i<2;i++){
        float y=sign*(i?.188f:.108f),half=i?.198f:.255f;
        box({0,y,.012f},{half*2,.032f,.009f},boots);
        for(float x:{half-.02f,-half+.02f})pin({x,y,.004f},.007f,brass);
      }
      box({0,.112f*sign,.002f},{.038f,.057f,.026f},iron);
      pin({0,.122f*sign,-.014f},.006f,brass);
    }
    turn({{-.038f,.271f,.271f},{-.039f,.281f,.281f},{-.038f,.286f,.286f}},iron,axis);
    turn({{-.031f,.073f,.073f},{-.037f,.101f,.101f},{-.03f,.111f,.111f}},blueSteel,axis);
  }
  turn({{-.14f,.003f,.003f},{-.136f,.017f,.017f},{.136f,.017f,.017f},{.14f,.003f,.003f}},belt,{},fine()?20:8);
}
void weapons(){
  joint=14;
  for(float side:{-1.f,1.f})for(float sign:{-1.f,1.f}){
    for(float u:{0.f,.28f,.71f}){
      float to=u==0?.28f:u<.5f?.71f:1;
      sheet(1,6,[&](float x,float y){
        float t=u+(to-u)*x;
        float w=.029f*(1-.42f*y-.565f*std::pow(y,5.f));
        float bevel=t<=.28f?.005f+.007f*t:.0094f*(1-t);
        return V{side*w*t,.079f+.861f*y,sign*bevel*(1-.82f*y)};
      },u==0?blueSteel:u>.5f?edge:steel);
    }
  }
  turn({{-.118f,.017f,.016f},{-.036f,.021f,.017f},{.079f,.016f,.017f}},belt);
  for(int k=0;k<2;k++){
    float sign=k?1.f:-1.f;
    tube({0,.076f,0},{sign*.116f,.061f,0},.012f,edge,fine()?16:6);
    // A solid, flared quillon. Its rolled lip and end are visible from
    // the wrist, even when looking straight up the blade.
    V a={sign*.111f,.061f,0},y=V{sign*.025f,.012f,0}.unit(),x={0,0,1};
    turn({{-.003f,.009f,.009f},{.002f,.013f,.013f},{.022f,.014f,.014f},
          {.027f,.016f,.016f},{.03f,.015f,.015f},{.032f,.009f,.009f},
          {.033f,0,0}},iron,{x,y,x.cross(y),a},fine()?16:7);
    if(fine())turn({{.023f,.0146f,.0146f},{.026f,.016f,.016f}},brass,{x,y,x.cross(y),a},16);
  }
  turn({{-.174f,0,0},{-.172f,.015f,.013f},{-.155f,.035f,.029f},{-.15f,.036f,.03f},
        {-.13f,.035f,.029f},{-.126f,.034f,.028f},{-.11f,.018f,.02f}},steel,{},fine()?22:10);
  if(fine()){
    band(-.157f,.0356f,.0296f,.004f,brass);
    band(-.112f,.022f,.021f,.009f,brass);
    for(int i=0;i<12;++i){
      const float h=-.102f+i*.0128f;
      float r=.0216f-.052f*std::abs(h+.036f);
      turn({{h,r,.0176f},{h+.0018f,r+.0007f,.0182f},{h+.0033f,r,.0176f}},boots,{},16);
    }
  }
  band(.054f,.025f,.024f,.012f,brass);
  // Plain leather scabbard with a metal chape, hanging behind the hip.
  joint=22;
  turn({{-.892f,.011f,.01f},{-.756f,.022f,.012f},{.01f,.037f,.017f}},boots,{},8);
  turn({{-.91f,.007f,.006f},{-.87f,.021f,.014f},{-.82f,.023f,.014f}},iron,{},8);
  band(-.027f,.039f,.022f,.04f,brass);
  band(-.138f,.037f,.021f,.022f,iron);
  // Short axe on a dark ash haft for a proportion of the front line.
  joint=23;
  turn({{-.208f,0,0},{-.206f,.017f,.018f},{0,.016f,.017f},{.594f,.019f,.021f},
        {.745f,.017f,.024f},{.748f,0,0}},wood,{},fine()?24:10);
  turn({{.562f,.023f,.025f},{.595f,.032f,.04f},{.69f,.031f,.04f},{.725f,.023f,.026f}},iron,{},9);
  for(float d:{1.f,-1.f})for(float x:{0.f,.8f}){
    sheet(4,10,[&](float i,float j){
      float f=x+i*(x==0?.8f:.2f);
      return V{.017f+f*(.129f+.042f*std::sin(j*pi)),.60f+.087f*j+f*f*(.18f*j-.117f),d*.024f*(1.01f-f)};
    },x==0?blueSteel:edge);
  }
  box({-.047f,.642f,0},{.069f,.066f,.052f},iron);
}
void mantle(){
  // A small wool mantle. Pleats spread from two pinned points at the collar.
  joint=21;
  for(int i=0;i<2;i++){
    sheet(n*2, i==0?15:2,[&](float u,float v){
      float t=i==0?.962f*v:.962f+.038f*v;
      float a=u*2-1;
      float y=-t*(.845f-.155f*a*a+.024f*std::sin(27*a))+.012f*std::sin(u*82)*t*t;
      float fold=.021f*std::sin(u*43+t*3)+.011f*std::cos(71*u-t*5);
      return V{a*(.17f+.133f*t),y,-.026f-.085f*t-.18f*t*t+fold*(.65f+t)+.063f*a*a};
    },i==1?dark:wool);
  }
}
void harness(){
  torso();
  for(int j=0;j<3;j++)helm(j);
  limbs(0);limbs(1);
  shield(); weapons(); mantle();
}
