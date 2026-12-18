#pragma once
#include "model.hpp"
#include "attachments.hpp"
#include "assets.hpp"

namespace battle::people {
enum class Headwear : uint8_t { None, Straw, Cap, Helm, Sallet, Visor };
enum class Shirt : uint8_t { Linen, Russet };
enum class Gloves : uint8_t { None, Leather, Gauntlets };
enum class Coat : uint8_t { None, Apron, Plate };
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
  Fit fit[2];
  uint32_t straw, cap, glove[2][2], gaiter, shoe;
};
} // namespace battle::people
