#pragma once
#include "model.hpp"
#include "attachments.hpp"
#include "assets.hpp"
#include "apparel.hpp"
#include <optional>

namespace battle::people {
enum class Headwear : uint8_t { None, Straw, Cap, Helm, Sallet, Visor };
enum class Shirt : uint8_t { Linen, Russet };
enum class Gloves : uint8_t { None, Leather, Gauntlets };
enum class Coat : uint8_t { None, Apron, Plate, Hide, Gambeson, Mail };
enum class Cloak : uint8_t { None, Cape, Mantle };
struct Clothing {
  Headwear head=Headwear::None;
  Shirt shirt=Shirt::Linen;
  Gloves gloves=Gloves::None;
  Coat coat=Coat::None;
  Cloak cloak=Cloak::None;
  bool belt=false;
  bool cuisses=false;
  bool greaves=false;
  bool sabatons=false;
  bool standard=false;
  std::optional<Outfit> outfit;
  static Clothing harness(int id);
  Coverage coverage()const;
};
class Wardrobe {
 public:
  explicit Wardrobe(const Assets&);
  void dress(const Attachments&, Body, const Clothing&)const;
 private:
  struct Fit {
    uint32_t tunic, doublet, belt, cape, bib, apronLeft,apronRight,hem, sleeve, hose;
  };
  struct Patterns {
    uint32_t shirt[4],yoke[3];
  };
  struct Garments {
    struct Defence {uint32_t torso=0,arm=0,cuff=0;};
    Defence hide,gambeson,mail;
    Patterns women;
    uint32_t workBraces,workSkirt,workSleeve;
    uint32_t coat[3][4],arm[3],cuff[2],waist,bycocket;
    uint32_t sleeve[4],hose[4],skirt[4],hatband[4],bootband[4],boot[3];
    uint32_t kerchief,stocking,turnshoe,puffs,breeches,pin,bonnet,trousers,wrap,strap,binding;
    explicit Garments(const Assets&);
  };
  std::optional<Garments> garments;
  Fit fit[2];
  uint32_t straw, cap, glove[2][2], gaiter, shoe;
};
} // namespace battle::people
