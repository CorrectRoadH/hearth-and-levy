#include "canvas.hpp"
#include <windows.h>
#include <fstream>
#include <stdexcept>

namespace battle::rts {
namespace {
void symbol(HDC dc,Mark mark,int x,int y){
  SetViewportOrgEx(dc,x,y,nullptr);
  auto white=GetStockObject(WHITE_BRUSH),black=GetStockObject(BLACK_BRUSH);
  auto fill=[&](bool on){SelectObject(dc,on?white:black);};
  SelectObject(dc,GetStockObject(NULL_PEN));fill(true);
  auto poly=[&](std::initializer_list<POINT> pts){Polygon(dc,pts.begin(),int(pts.size()));};
  auto box=[&](int l,int t,int r,int b){Rectangle(dc,l,t,r,b);};
  auto oval=[&](int l,int t,int r,int b){Ellipse(dc,l,t,r,b);};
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
      for(int s:{-1,1}){
        for(int i=0;i<5;i++)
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
      for(int i=0;i<8;i++){
        float a=i*pi*.25f;int u=48+int(32*std::sin(a)),v=48+int(32*std::cos(a));oval(u-10,v-10,u+10,v+10);
      }
      oval(14,14,82,82);fill(false);oval(33,33,63,63);break;
    case Mark::Flag:box(16,9,23,89);poly({{23,17},{44,9},{63,18},{86,12},{86,54},{62,64},{41,52},{23,57}});break;
    case Mark::Move:
      for(int i=0;i<4;i++){
        int u=i==0?-1:i==1?1:0,v=i==2?-1:i==3?1:0;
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
      for(int s:{-1,1})for(int i=0;i<8;i++){
        float a=.19f+i*.29f;
        int u=48+s*int(34*std::sin(a)),v=46+int(37*std::cos(a));
        int dx=s*int(11*std::cos(a)),dy=-int(11*std::sin(a));
        poly({{u,v},{u+s*4+dx,v+dy},{u+dx*2+s*4,v+dy*2},{u+dx,v+dy}});
        poly({{u,v},{u-s*8+dx,v+dy},{u+dx-s*9,v+dy-5},{u-s*2,v-6}});
      }
      break;
    default:break;
  }
  SetViewportOrgEx(dc,0,0,nullptr);
}
}


Canvas::Canvas(const std::filesystem::path& file):atlas(atlasWidth*atlasHeight){
  if(!file.empty()){
    sheet.resize(sheetWidth*sheetHeight*4);
    std::ifstream in(file,std::ios::binary);
    if(!in.read(reinterpret_cast<char*>(sheet.data()),std::streamsize(sheet.size()))||in.peek()!=std::char_traits<char>::eof())
      throw std::runtime_error("Missing or incomplete sprite sheet "+file.string());
  }
  masks();
}
void Canvas::masks(){
  HDC dc=CreateCompatibleDC(nullptr);
  BITMAPINFO info{};
  info.bmiHeader={sizeof(BITMAPINFOHEADER),atlasWidth,-atlasHeight,1,32,BI_RGB};
  void* buf=nullptr;
  auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&buf,nullptr,0);
  if(!bitmap)throw std::runtime_error("Could not create the interface atlas.");
  auto prev=SelectObject(dc,bitmap);
  std::memset(buf,0,atlas.size()*4);
  if(!sheet.empty()){
    // Use the same embedded Blender render in the taskbar and lobby.
    // Windows draws premultiplied BGRA. The item sheet uses straight RGBA.
    constexpr int size=64;
    auto icon=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),
                                          IMAGE_ICON,size,size,LR_DEFAULTCOLOR));
    if(icon){
      hasCrest=DrawIconEx(dc,0,0,icon,size,size,0,nullptr,DI_NORMAL)!=0;
      GdiFlush();
      constexpr int left=(crestTile%sheetColumns)*tileSize+(tileSize-size)/2;
      constexpr int top=(crestTile/sheetColumns)*tileSize+(tileSize-size)/2;
      for(int j=0;j<size;++j)for(int i=0;i<size;++i){
        auto* src=static_cast<uint8_t*>(buf)+4*(j*atlasWidth+i);
        auto* dst=sheet.data()+4*((top+j)*sheetWidth+left+i);
        dst[3]=src[3];
        for(int k=0;k<3;++k)dst[k]=src[3]?uint8_t(std::min(255,src[2-k]*255/src[3])):0;
      }
      DestroyIcon(icon);
      std::memset(buf,0,atlasWidth*size*4);
    }
  }
  SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
  int y=3,x=2;
  constexpr int sizes[]{13,14,16,16,20,26,39,54};
  for(int f=0;f<int(Font::Count);f++){
    int size=int(dpi*sizes[f]+.5f);
    int weight=f==1||f==3?FW_SEMIBOLD:FW_NORMAL;
    auto font=CreateFontW(-size,0,0,0,weight,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
      CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,f>=4?L"Georgia":L"Segoe UI");
    auto previous=SelectObject(dc,font);
    int h=0;
    for(int ch=32;ch<127;ch++){
      wchar_t letter=wchar_t(ch);
      SIZE s{};GetTextExtentPoint32W(dc,&letter,1,&s);
      if(x+s.cx+5>=atlasWidth){x=3;y+=h+6;h=0;}
      h=std::max(h,int(s.cy));
      glyphs[f][ch]={float(x),float(y),float(s.cx),float(s.cy)};
      TextOutW(dc,x,y,&letter,1);x+=s.cx+6;
    }
    x=3;y+=h+6;
    SelectObject(dc,previous);DeleteObject(font);
  }
  for(int i=0;i<int(Mark::Count);i++){
    if(x+103>=atlasWidth){x=3;y+=103;}
    marks[i]={float(x),float(y),96,96};
    symbol(dc,Mark(i),x,y);x+=103;
  }
  GdiFlush();
  auto* bytes=static_cast<uint8_t*>(buf);
  for(int i=0;i<int(atlas.size());i++)atlas[i]=bytes[i*4];
  SelectObject(dc,prev);DeleteObject(bitmap);DeleteDC(dc);
  y+=106;
  if(y+258>atlasHeight-304)throw std::runtime_error("Interface atlas overflow.");
  for(int j=0;j<2;j++)for(int k=0;k<2;k++){
    Box box{float(4+295*j+270*k),float(y),j?8.f:256.f,j?256.f:8.f};
    gradient[j][k]=box;
    for(int a=0;a<box.h;a++)for(int b=0;b<box.w;b++){
      int t=j?a:b;
      atlas[(a+y)*atlasWidth+b+int(box.x)]=uint8_t(k?t:255-t);
    }
    box.x+=.5f;box.y+=.5f;box.w-=1;box.h-=1;gradient[j][k]=box;
  }
  circle={645,float(y),160,160};
  blur={812,float(y),160,160};
  oval={980,float(y),160,160};
  for(int j=0;j<160;j++)for(int i=0;i<160;i++){
    float x0=(i-79.5f)/80,z0=(j-79.5f)/80;
    float r=std::sqrt(x0*x0+z0*z0);
    int start=(y+j)*atlasWidth+i;
    atlas[start+645]=uint8_t(255*ease((.997f-r)*64));
    atlas[start+812]=uint8_t(255*(1-ease(r)));
    atlas[start+980]=uint8_t(255*ease((.034f-std::abs(.966f-r))*88));
  }
}
void Canvas::begin(const Screen& s){
  sprites.clear();
  scale=std::min(s.w/1460.f,s.h/900.f);
  width=s.w/scale;height=s.h/scale;
}
iso_overlay Canvas::finish(){
  return {sizeof(iso_overlay),sprites.data(),uint32_t(sprites.size()),atlas.data(),
          atlasWidth,atlasHeight,sheet.empty()?nullptr:sheet.data(),sheetWidth,sheetHeight,1};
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
  stamp({p.x-size/2,p.z-size/2,size,size},marks[int(m)],c,opacity);
}
void Canvas::crest(Point centre,float size){
  if(hasCrest)portrait(crestTile,centre,size);
  else mark(Mark::Castle,centre,size*.78f,ink::gold);
}
void Canvas::portrait(int tile,Point p,float size,float alpha){
  if(sheet.empty()||tile<0||tile>=sheetColumns*sheetRows)return;
  stamp({p.x-size/2,p.z-size/2,size,size},{float(tile%sheetColumns*tileSize),float(tile/sheetColumns*tileSize),-tileSize,tileSize},0xffffff,alpha);
}
float Canvas::length(std::string_view s,Font f,float spacing)const{
  float w=0;
  for(unsigned char ch:s)w+=glyphs[int(f)][ch<32||ch>126?'?':ch].w/dpi+spacing;
  return s.empty()?0:w-spacing;
}
void Canvas::text(float x,float y,std::string_view str,Colour c,Font f,Aln a,float spacing,float alpha){
  if(a!=Aln::Left)x-=length(str,f,spacing)*(a==Aln::Right?1:.5f);
  for(unsigned char ch:str){
    auto g=glyphs[int(f)][ch<32||ch>126?'?':ch];
    float w=g.w/dpi,h=g.h/dpi;
    if(ch!=' ')stamp({x,y-h*.5f,w,h},g,c,alpha);
    x+=w+spacing;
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
  constexpr int w=488,h=272;
  float a=s.cam.heading*pi*.25f,c=std::cos(a),t=std::sin(a);
  auto sample=[&](int x,int y){
    return x<0||y<0||x>=side||y>=side?249.f:float(fogMask[x+y*side]);
  };
  constexpr int row=atlasHeight-h-3;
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
