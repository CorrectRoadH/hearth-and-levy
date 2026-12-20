#pragma once
#include "hud.hpp"
#include <filesystem>
#include <memory>
#include <string_view>
#include <unordered_map>

namespace battle::platform { class GrayCanvas; }

namespace battle::rts {
namespace ink {
constexpr uint32_t gold=0xf1ce88,brass=0xc7a56b,dark=0x0d1519,panel=0x17252b,blue=0x28414b,
   cream=0xfff3d6,white=0xf4efe3,muted=0xb5c1be,dim=0x899894,green=0x95d6ac,red=0xfc9779,
   line=0x806d4d,light=0x38606b;
}
using Colour=uint32_t;
struct Box{
  float x=0,y=0,w=0,h=0;
  Point centre() const{return {x+w*.5f,y+h*.5f};}
  bool has(Point p)const{return x<=p.x && p.x<x+w && y<=p.z && p.z<y+h;}
  Box inset(float v) const{return {x+v,y+v,w-2*v,h-2*v};}
};
enum class Font { Tiny, Label, Body, Bold, Button, Heading, Large, Title, Count };
enum class Aln { Left, Middle, Right };
enum class Mark { Castle,Eagle,Helmet,Swords,Down,Left,Right,Check,Plus,Cross,Play,Pause,Shield,
                  Cog,Flag,Move,Aim,Stop,House,Triangle,Diamond,Person,Chat,Coin,Eye,Arrow,Laurel,Count };

class Canvas {
 public:
  explicit Canvas(const std::filesystem::path& path={});
  ~Canvas();
  Canvas(const Canvas&)=delete;
  Canvas& operator=(const Canvas&)=delete;
  void begin(const Screen& screen);
  iso_overlay finish();
  void rect(Box r,Colour colour,float alpha=1);
  void border(Box r,Colour colour,float alpha=1,float width=1);
  void panel(Box r,bool raised=false,float alpha=.967f);
  void line(Point a,Point b,Colour colour,float alpha=1,float weight=1);
  void fade(Box r,Colour colour,float alpha=1,bool vertical=false,bool reverse=false);
  void disc(Point p,float r,Colour colour,float alpha=1,bool soft=true);
  void ring(Point p,float rx,float ry,Colour colour,float alpha=1);
  void mark(Mark,Point p,float size,Colour c=ink::gold,float opacity=1);
  void portrait(int tile,Point p,float size,float alpha=1);
  void crest(Point centre,float size);
  float lengthRaw(std::string_view text,Font f=Font::Body,float spacing=0)const;
  float length(std::string_view text,Font f=Font::Body,float spacing=0)const;
  void textRaw(float x,float y,std::string_view text,Colour colour=ink::white,Font f=Font::Body,
               Aln align=Aln::Left,float spacing=0,float alpha=1);
  void text(float x,float y,std::string_view text,Colour colour=ink::white,Font f=Font::Body,
            Aln align=Aln::Left,float spacing=0,float alpha=1);
  void label(float x,float y,std::string_view label,Colour c=ink::brass,Aln a=Aln::Left);
  Point ui(Point p)const{return p*(1/scale);}
  void fog(const Screen&,const uint8_t* pixels,int side);
  float width=0,height=0,scale=1;
 private:
  static constexpr int tileSize=72,sheetColumns=28,sheetRows=26;
  static constexpr int sheetWidth=tileSize*sheetColumns,sheetHeight=tileSize*sheetRows;
  static constexpr int atlasWidth=2048,atlasHeight=4096;
  static constexpr float dpi=1.45f;
  // Last tile before the first clothing row is reserved for the app icon.
  static constexpr int crestTile=2*sheetColumns-1;
  bool hasCrest=false;
  std::vector<uint8_t> atlas,sheet,fogRows,fogMask;
  std::vector<iso_sprite> sprites;
  Box glyphs[int(Font::Count)][128]{},marks[int(Mark::Count)]{};
  Box gradient[2][2]{},circle{},blur{},oval{};
  std::unique_ptr<platform::GrayCanvas> raster;
  mutable int dynStartY=0,dynX=3,dynY=0,dynRowH=0;
  mutable std::unordered_map<uint64_t,Box> unicodeGlyphs;
  Box glyphFor(Font f,uint32_t cp)const;
  void stamp(Box r,Box texture,Colour colour,float opacity);
  void masks();
};
} // namespace battle::rts
