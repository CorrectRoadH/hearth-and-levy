#include "canvas.hpp"
#include "platform/system.hpp"
#include <fstream>
#include <stdexcept>

namespace battle::rts {
namespace {
// Icons are drawn on a square of 96 units and rendered at the exact size in
// which they appear.
void draw(Mark mark,Coverage picture,Box at){
  const float unit=at.w/96;
  bool cut=false;
  Outline shape;
  auto fill=[&](bool on){cut=!on;};
  auto finish=[&]{
    shape.transform(unit,{});
    shape.paint(picture,int(at.x),int(at.y),int(at.w),int(at.h),cut);
    shape.clear();
  };
  auto poly=[&](std::initializer_list<Point> points){shape.polygon(points);finish();};
  auto box=[&](float l,float t,float r,float b){shape.rectangle(l,t,r,b);finish();};
  auto oval=[&](float l,float t,float r,float b){shape.ellipse(l,t,r,b);finish();};
  auto blade=[&](){
    poly({{13,76},{27,62},{17,51},{20,47},{32,54},{72,13},{85,9},{81,23},{41,64},
          {49,76},{44,79},{33,68},{18,82},{21,89},{10,88},{8,78}});
    fill(false);poly({{33,59},{79,16},{39,62}});fill(true);
  };
  switch(mark){
    case Mark::Castle:
      poly({{8,31},{15,31},{15,39},{23,39},{23,31},{30,31},{30,52},{26,55},{26,78},{9,78},{12,55},{8,52}});
      poly({{88,31},{81,31},{81,39},{73,39},{73,31},{66,31},{66,52},{70,55},{70,78},{87,78},{84,55},{88,52}});
      poly({{32,15},{39,15},{39,22},{45,22},{45,15},{51,15},{51,22},{57,22},{57,15},{64,15},{64,34},{60,38},
          {60,51},{65,51},{65,78},{31,78},{31,51},{36,51},{36,38},{32,34}});
      fill(false);oval(41,55,55,72);box(41,62,55,81);box(45,34,51,45);fill(true);box(6,81,90,84);break;
    case Mark::Eagle:
      for(float s:{-1.f,1.f}){
        for(float i=0;i<5;i++)
          poly({{48+s*8,39+i*5},{48+s*(45-i*4),12+i*13},{48+s*(38-i*4),29+i*11},{48+s*5,53+i*3}});
      }
      poly({{35,37},{44,33},{43,25},{39,19},{41,14},{55,14},{62,23},{54,21},{52,31},{61,38},{52,63},{65,79},
            {50,75},{48,88},{44,75},{31,80},{44,62}});
      fill(false);poly({{41,41},{55,41},{49,59},{46,59}});break;
    case Mark::Helmet:
      poly({{9,38},{14,20},{38,8},{68,12},{86,26},{77,35},{59,25},{31,24},{22,39},{19,57}});
      oval(25,27,77,71);
      poly({{26,46},{74,46},{75,68},{68,89},{56,70},{53,87},{39,76},{33,61},{23,63}});
      fill(false);poly({{19,51},{48,52},{52,57},{33,59},{29,82},{17,69}});poly({{60,56},{68,48},{73,48},{62,67}});
      break;
    case Mark::Swords:
      poly({{12,9},{25,14},{68,56},{77,48},{81,54},{71,64},{88,80},{87,89},{77,88},{62,70},{52,80},{48,76},{56,64},{16,26}});
      fill(false);poly({{24,53},{54,23},{71,39},{40,70}});fill(true);blade();break;
    case Mark::Down:poly({{9,28},{48,60},{87,28},{92,36},{48,76},{4,36}});break;
    case Mark::Up:poly({{9,68},{48,36},{87,68},{92,60},{48,20},{4,60}});break;
    case Mark::Left:poly({{64,7},{28,48},{64,89},{56,92},{15,48},{56,4}});break;
    case Mark::Right:poly({{32,7},{68,48},{32,89},{40,92},{81,48},{40,4}});break;
    case Mark::Check:poly({{7,55},{16,46},{37,63},{84,13},{91,21},{37,84}});break;
    case Mark::Plus:box(8,42,88,54);box(42,8,54,88);break;
    case Mark::Cross:
      poly({{19,10},{86,77},{77,86},{10,19}});poly({{77,10},{86,19},{19,86},{10,77}});break;
    case Mark::Play:poly({{23,12},{84,48},{23,84}});break;
    case Mark::Pause:box(21,13,41,83);box(55,13,75,83);break;
    case Mark::Shield:poly({{12,15},{48,8},{84,15},{82,56},{71,75},{48,91},{25,75},{14,56}});
      fill(false);poly({{21,24},{48,18},{75,24},{73,53},{64,69},{48,81},{32,69},{23,53}});
      fill(true);poly({{48,24},{69,29},{68,52},{60,65},{48,74}});break;
    case Mark::Cog:
      for(float i=0;i<8;i++){
        float a=i*pi*.25f,u=48+32*std::sin(a),v=48+32*std::cos(a);oval(u-10,v-10,u+10,v+10);
      }
      oval(14,14,82,82);fill(false);oval(33,33,63,63);break;
    case Mark::Flag:box(16,9,23,89);poly({{23,17},{44,9},{63,18},{86,12},{86,54},{62,64},{41,52},{23,57}});break;
    case Mark::Move:
      for(float i=0;i<4;i++){
        float u=i==0?-1.f:i==1?1.f:0,v=i==2?-1.f:i==3?1.f:0;
        poly({{48+u*45,48+v*45},{48+u*18+v*17,48+v*18+u*17},{48+u*18-v*17,48+v*18-u*17}});
      }
      box(18,44,78,52);box(44,18,52,78);break;
    case Mark::Aim:
      oval(14,14,82,82);fill(false);oval(21,21,75,75);fill(true);box(2,45,94,51);box(45,2,51,94);break;
    case Mark::Stop:box(20,20,76,76);break;
    case Mark::House:poly({{4,46},{48,9},{92,46},{81,46},{81,84},{55,84},{55,56},{39,56},{39,84},{14,84},{14,46}});break;
    case Mark::Triangle:poly({{48,12},{88,82},{8,82}});break;
    case Mark::Diamond:poly({{48,1},{95,48},{48,95},{1,48}});break;
    case Mark::Person:oval(28,7,68,49);poly({{11,87},{17,63},{38,49},{58,49},{79,63},{85,87}});break;
    case Mark::Chat:box(10,16,86,70);poly({{22,66},{22,88},{48,66}});fill(false);box(23,29,73,35);box(23,45,64,51);break;
    case Mark::Coin:oval(7,7,89,89);fill(false);oval(14,14,82,82);fill(true);oval(21,21,75,75);break;
    case Mark::Eye:poly({{1,48},{23,26},{48,17},{73,26},{95,48},{73,70},{48,79},{23,70}});fill(false);
      oval(22,22,74,74);fill(true);oval(31,31,65,65);break;
    case Mark::Arrow:poly({{6,42},{63,42},{40,19},{49,11},{91,48},{49,85},{40,77},{63,54},{6,54}});break;
    case Mark::Laurel:
      for(float s:{-1.f,1.f})for(float i=0;i<8;i++){
        float a=.19f+i*.29f;
        float u=48+s*34*std::sin(a),v=46+37*std::cos(a);
        float dx=s*11*std::cos(a),dy=-11*std::sin(a);
        poly({{u,v},{u+s*4+dx,v+dy},{u+dx*2+s*4,v+dy*2},{u+dx,v+dy}});
        poly({{u,v},{u-s*8+dx,v+dy},{u+dx-s*9,v+dy-5},{u-s*2,v-6}});
      }
      break;
    case Mark::Screen:box(6,14,90,70);box(36,70,60,80);box(26,80,70,87);fill(false);box(14,22,82,62);break;
    case Mark::Mouse:oval(22,6,74,58);box(22,32,74,62);oval(22,36,74,90);fill(false);box(45,8,51,40);box(22,40,74,45);
      break;
    case Mark::Keyboard:box(4,24,92,74);fill(false);
      for(float row=0;row<2;++row)for(float i=0;i<6;++i)box(12+i*12.4f,32+row*13.f,20+i*12.4f,40+row*13.f);
      box(24,59,72,66);break;
    case Mark::Save:poly({{10,10},{72,10},{86,24},{86,86},{10,86}});fill(false);box(28,16,64,36);box(22,50,74,80);
      fill(true);box(51,19,59,33);box(30,57,66,62);box(30,68,66,73);break;
    case Mark::Info:oval(6,6,90,90);fill(false);oval(14,14,82,82);fill(true);oval(41,22,55,36);box(42,42,54,74);break;
    default:break;
  }
}
char32_t next(std::string_view& text){
  const auto lead=static_cast<unsigned char>(text.front());
  const int extra=lead<0x80?0:lead>>5==6?1:lead>>4==14?2:lead>>3==30?3:-1;
  if(extra<0||text.size()<=size_t(extra)){text.remove_prefix(1);return '?';}
  char32_t c=extra?lead&(0x3f>>extra):lead;
  for(int i=1;i<=extra;++i){
    const auto more=static_cast<unsigned char>(text[size_t(i)]);
    if(more>>6!=2){text.remove_prefix(size_t(i));return '?';}
    c=c<<6|(more&0x3f);
  }
  text.remove_prefix(size_t(extra)+1);
  return c<32?'?':c;
}
// Where the scripts of East Asia begin. Their characters fill a square that
// reaches .12 of its side below the line.
constexpr char32_t firstWide=0x2e80;
constexpr float wideCentre=.38f;
}

Canvas::Canvas(bool portraits){
  const auto art=platform::installDirectory()/"art";
  body=std::make_unique<Typeface>(art/"fonts"/"SourceSansPro-Regular.ttf");
  strong=std::make_unique<Typeface>(art/"fonts"/"SourceSansPro-SemiBold.ttf");
  serif=std::make_unique<Typeface>(art/"fonts"/"NotoSerif-Regular.ttf");
  if(portraits){
    sheet.resize(size_t(sheetWidth)*sheetHeight*4);
    auto load=[&](const char* name,char* target,size_t bytes){
      std::ifstream in(art/name,std::ios::binary);
      if(!in.read(target,std::streamsize(bytes))||in.peek()!=std::char_traits<char>::eof())
        throw std::runtime_error("Missing or incomplete picture "+(art/name).string());
    };
    load("inventory.rgba",reinterpret_cast<char*>(sheet.data()),size_t(sheetWidth)*itemHeight*4);
    std::vector<char> crest(size_t(crestSize)*crestSize*4);
    load("crest.rgba",crest.data(),crest.size());
    for(int row=0;row<crestSize;++row)
      std::copy_n(crest.begin()+ptrdiff_t(row)*crestSize*4,crestSize*4,
                  sheet.begin()+ptrdiff_t(itemHeight+row)*sheetWidth*4);
  }
  reset();
}
// The renderer keeps an atlas by its number, so no two canvases may share one.
void Canvas::changed(){
  static uint32_t last=0;
  revision=++last;
}
// Rows at the top hold the fog, which changes with the camera. Everything
// below is kept until the interface changes its size.
void Canvas::reset(){
  stamps.clear();
  atlas.assign(size_t(atlasWidth)*1024,0);
  shelfX=2;shelfY=firstRow;shelfHeight=0;
  drawnScale=scale;changed();
  for(int j=0;j<2;j++)for(int k=0;k<2;k++){
    Box box=place(j?8:256,j?256:8);
    for(int a=0;a<int(box.h);a++)for(int b=0;b<int(box.w);b++){
      int t=j?a:b;
      atlas[size_t(a+int(box.y))*atlasWidth+size_t(b+int(box.x))]=uint8_t(k?t:255-t);
    }
    gradient[j][k]=box.inset(.5f);
  }
  constexpr int side=160;
  circle=place(side,side);blur=place(side,side);oval=place(side,side);
  for(int j=0;j<side;j++)for(int i=0;i<side;i++){
    const float x=(i-79.5f)/80,z=(j-79.5f)/80,r=std::sqrt(x*x+z*z);
    auto put=[&](Box b,float value){
      atlas[size_t(int(b.y)+j)*atlasWidth+size_t(int(b.x)+i)]=uint8_t(255*value);
    };
    put(circle,ease((.997f-r)*64));
    put(blur,1-ease(r));
    put(oval,ease((.034f-std::abs(.966f-r))*88));
  }
}
Box Canvas::place(int w,int h){
  if(shelfX+w+2>atlasWidth){shelfY+=shelfHeight+2;shelfX=2;shelfHeight=0;}
  while(size_t(shelfY+h+2)*atlasWidth>atlas.size()){
    if(shelfY+h+2>tallest)throw std::runtime_error("The interface needs too many symbols.");
    atlas.resize(atlas.size()+size_t(atlasWidth)*512);
  }
  const Box result{float(shelfX),float(shelfY),float(w),float(h)};
  shelfX+=w+2;shelfHeight=std::max(shelfHeight,h);
  changed();
  return result;
}
Canvas::Face Canvas::face(Font f)const{
  switch(f){
    case Font::Tiny:return {body.get(),13.6f};
    case Font::Label:return {strong.get(),13.8f};
    case Font::Bold:return {strong.get(),16.4f};
    case Font::Button:return {serif.get(),18.2f};
    case Font::Heading:return {serif.get(),23.6f};
    case Font::Large:return {serif.get(),35.4f};
    case Font::Title:return {serif.get(),49.f};
    default:return {body.get(),16.6f};
  }
}
Canvas::Letter Canvas::letter(Font f,char32_t c)const{
  const auto* type=face(f).type;
  if(c>=firstWide){
    const size_t place=type==body.get()?0:type==strong.get()?1:2;
    if(!wide[place])
      wide[place]=std::make_unique<Typeface>(platform::installDirectory()/"art"/"fonts"/
        std::array{"NotoSansSC-Regular.ttf","NotoSansSC-SemiBold.ttf","NotoSerifSC-Medium.ttf"}[place]);
    if(const int id=wide[place]->glyph(c))return {wide[place].get(),id,true};
  }
  return {type,type->glyph(c),false};
}
const Canvas::Stamp& Canvas::glyph(Font font,char32_t c,int phase){
  const uint64_t key=uint64_t(c)<<16|uint64_t(font)<<8|uint64_t(phase);
  if(auto it=stamps.find(key);it!=stamps.end())return it->second;
  const auto shown=letter(font,c);
  Stamp result;
  auto shape=shown.type->outline(shown.id,face(font).size*scale);
  if(!shape.empty()){
    Point low,high;
    shape.transform(1,{float(phase)*.25f,0});
    shape.bounds(low,high);
    const float left=std::floor(low.x),top=std::floor(low.z);
    result.left=left;result.top=top;
    result.uv=place(int(std::ceil(high.x)-left),int(std::ceil(high.z)-top));
    shape.transform(1,{-left,-top});
    shape.paint({atlas.data(),atlasWidth,int(atlas.size()/atlasWidth)},int(result.uv.x),int(result.uv.y),
                int(result.uv.w),int(result.uv.h));
  }
  return stamps.emplace(key,result).first->second;
}
const Canvas::Stamp& Canvas::symbol(Mark mark,int pixels){
  const uint64_t key=1ull<<48|uint64_t(mark)<<16|uint64_t(pixels);
  if(auto it=stamps.find(key);it!=stamps.end())return it->second;
  Stamp result;
  result.uv=place(pixels,pixels);
  draw(mark,{atlas.data(),atlasWidth,int(atlas.size()/atlasWidth)},result.uv);
  return stamps.emplace(key,result).first->second;
}
void Canvas::begin(const Screen& s){
  sprites.clear();
  scale=std::min(s.w/designWidth,s.h/designHeight)*preferred;
  width=s.w/scale;height=s.h/scale;
  if(scale!=drawnScale||atlas.size()>size_t(atlasWidth)*4096)reset();
}
iso_overlay Canvas::finish(){
  return {sizeof(iso_overlay),sprites.data(),uint32_t(sprites.size()),atlas.data(),
          uint32_t(atlasWidth),uint32_t(atlas.size()/atlasWidth),sheet.empty()?nullptr:sheet.data(),
          uint32_t(sheetWidth),uint32_t(sheetHeight),1,revision,uint32_t(firstRow)};
}
void Canvas::stamp(Box r,Box uv,Colour c,float a){
  if(a<=0||r.w<=0||r.h<=0)return;
  sprites.push_back({{r.x*scale,r.y*scale,r.w*scale,r.h*scale},{uv.x,uv.y,uv.w,uv.h},
    {float((c>>16)&255)/255,float(c>>8&255)/255,float(c&255)/255,a}});
}
void Canvas::rect(Box b,Colour c,float alpha){stamp(b,{},c,alpha);}
void Canvas::border(Box r,Colour c,float a,float t){
  t=std::max(1/scale,t);
  rect({r.x,r.y,r.w,t},c,a);rect({r.x,r.y+r.h-t,r.w,t},c,a);
  rect({r.x,r.y+t,t,r.h-2*t},c,a);rect({r.x+r.w-t,r.y+t,t,r.h-2*t},c,a);
}
void Canvas::panel(Box r,bool raised,float opacity){
  rect({r.x+2,r.y+4,r.w,r.h},0,.28f);rect(r,raised?ink::blue:ink::dark,opacity);
  fade(r,raised?0x557574:0x324446,.31f,true);
  border(r,raised?ink::gold:ink::line,.92f);
  border(r.inset(3),ink::brass,raised?.39f:.13f);
}
void Canvas::line(Point a,Point b,Colour c,float alpha,float weight){
  Point v=b-a;
  float t=std::max(weight,1.f/scale);
  if(std::abs(v.x)<.025f||std::abs(v.z)<.025f){
    rect({std::min(a.x,b.x),std::min(a.z,b.z),std::max(t,std::abs(v.x)),std::max(t,std::abs(v.z))},c,alpha);return;
  }
  int n=1+int(std::max(std::abs(v.x),std::abs(v.z))/t);
  for(int j=0;j<=n;j++){Point p=a+v*(float(j)/n);rect({p.x,p.z,t,t},c,alpha);}
}
void Canvas::fade(Box r,Colour c,float a,bool vertical,bool reverse){stamp(r,gradient[vertical][reverse],c,a);}
void Canvas::disc(Point p,float r,Colour c,float a,bool soft){stamp({p.x-r,p.z-r,2*r,2*r},soft?blur:circle,c,a);}
void Canvas::ring(Point p,float rx,float ry,Colour c,float a){stamp({p.x-rx,p.z-ry,2*rx,2*ry},oval,c,a);}
void Canvas::mark(Mark m,Point p,float size,Colour c,float opacity){
  // Whole pixels keep straight edges sharp. Large or changing sizes share
  // a rendering to bound the atlas.
  const float exact=size*scale;
  const int coarse=exact<48?1:exact<96?4:16;
  const int pixels=std::clamp(int(std::ceil(exact/coarse))*coarse,4,512);
  const auto& picture=symbol(m,pixels);
  if(coarse==1){
    const float x=std::round(p.x*scale-pixels*.5f),y=std::round(p.z*scale-pixels*.5f);
    stamp({x/scale,y/scale,pixels/scale,pixels/scale},picture.uv,c,opacity);
  }else stamp({p.x-size/2,p.z-size/2,size,size},picture.uv,c,opacity);
}
void Canvas::crest(Point p,float size){
  if(sheet.empty())mark(Mark::Castle,p,size*.78f,ink::gold);
  else stamp({p.x-size/2,p.z-size/2,size,size},{0,itemHeight,-crestSize,crestSize},0xffffff,1);
}
void Canvas::portrait(int tile,Point p,float size,float alpha){
  if(sheet.empty()||tile<0||tile>=sheetColumns*sheetRows)return;
  stamp({p.x-size/2,p.z-size/2,size,size},{float(tile%sheetColumns*tileSize),float(tile/sheetColumns*tileSize),-tileSize,tileSize},0xffffff,alpha);
}
float Canvas::length(std::string_view s,Font f,float spacing)const{
  const auto [type,size]=face(f);
  float w=0;
  int previous=0,count=0;
  while(!s.empty()){
    const auto shown=letter(f,next(s));
    if(shown.wide)previous=0;
    w+=size*((shown.wide?0:type->kern(previous,shown.id))+shown.type->advance(shown.id));
    if(!shown.wide)previous=shown.id;
    ++count;
  }
  return count?w+spacing*(count-1):0;
}
void Canvas::text(float x,float y,std::string_view str,Colour c,Font f,Aln a,float spacing,float alpha){
  if(a!=Aln::Left)x-=length(str,f,spacing)*(a==Aln::Right?1:.5f);
  const auto [type,size]=face(f);
  // Capitals are centred on y, and so are the wide characters. The pen moves
  // in quarters of a pixel, for the many wide ones in whole pixels.
  const float base=std::round((y+type->capital()*size*.5f)*scale),wideBase=std::round((y+wideCentre*size)*scale);
  float pen=x*scale;
  int previous=0;
  while(!str.empty()){
    const char32_t character=next(str);
    const auto shown=letter(f,character);
    if(!shown.wide)pen+=size*scale*type->kern(previous,shown.id);
    const float quarter=shown.wide?std::floor(pen+.5f)*4:std::floor(pen*4+.5f);
    const int phase=int(quarter)&3;
    const auto& picture=glyph(f,character,phase);
    if(picture.uv.w>0)
      stamp({((quarter-phase)*.25f+picture.left)/scale,((shown.wide?wideBase:base)+picture.top)/scale,
             picture.uv.w/scale,picture.uv.h/scale},picture.uv,c,alpha);
    pen+=size*scale*shown.type->advance(shown.id)+spacing*scale;
    previous=shown.wide?0:shown.id;
  }
}
void Canvas::label(float x,float y,std::string_view str,Colour c,Aln a){text(x,y,str,c,Font::Label,a,1.65f);}

void Canvas::fog(const Screen& s,const uint8_t* pixels,int side){
  // Smooth just the visible boundary in world space before projection.
  // Camera motion has no effect on the authoritative visibility cells.
  const size_t count=size_t(side)*side;
  fogRows.resize(count);
  fogMask.resize(count);
  constexpr int shade[]{227,115,0};
  for(int y=0;y<side;++y){
    const auto row=pixels+y*side;
    for(int x=0;x<side;++x){
      auto before=x?shade[row[x-1]]:249;
      auto after=x+1<side?shade[row[x+1]]:249;
      fogRows[y*side+x]=uint8_t((before+2*shade[row[x]]+after+2)/4);
    }
  }
  for(int y=0;y<side;++y){
    int row=y*side;
    for(int x=0;x<side;++x){
      auto before=y?fogRows[row+x-side]:249;
      auto after=y+1<side?fogRows[row+x+side]:249;
      fogMask[row+x]=uint8_t((before+2*fogRows[row+x]+after+2)/4);
    }
  }
  constexpr int w=fogWidth,h=fogHeight;
  float a=s.cam.heading*pi*.25f,c=std::cos(a),t=std::sin(a);
  auto sample=[&](int x,int y){
    return x<0||y<0||x>=side||y>=side?249.f:float(fogMask[x+y*side]);
  };
  constexpr int row=1;
  for(int j=0;j<h;j++){
    float sy=(float(j)/(h-1)-.5f)*s.cam.view_height*1.73205f+float(s.cam.target[1])*1.4142f;
    for(int i=0;i<w;i++){
      float sx=(float(i)/(w-1)-.5f)*s.cam.view_height*s.w/s.h;
      float x=(float(s.cam.target[0])+sx*c+sy*t)*.5f+(side-1)*.5f;
      float z=(float(s.cam.target[2])+sy*c-sx*t)*.5f+(side-1)*.5f;
      int ix=int(std::floor(x)),iz=int(std::floor(z));
      auto filter=[&](int y){return std::lerp(sample(ix,y),sample(ix+1,y),x-ix);};
      atlas[(row+j)*atlasWidth+2+i]=uint8_t(std::lerp(filter(iz),filter(iz+1),z-iz));
    }
  }
  stamp({0,0,width,height},{2.5f,row+.5f,w-1.f,h-1.f},0x071217,1);
}
} // namespace battle::rts
