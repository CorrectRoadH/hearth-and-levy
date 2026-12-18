#pragma once
#include "motion.hpp"
#include "attachments.hpp"
#include "assets.hpp"

namespace battle::people {
enum class Body : uint8_t { Male, Female };
enum class Hair : uint8_t { Cropped, Tied };
enum class Beard : uint8_t { None, Short, Full };

// A person's identity survives changes of job, clothing and weapons.
struct Person {
  Body body=Body::Male;
  Hair hair=Hair::Cropped;
  Beard beard=Beard::None;
  float build=.5f;
  float stature=1.f;
  static Person generate(uint32_t seed);
  void fit(Motion& pose) const;
  bool operator==(const Person&)const=default;
};
// Covered skin stays part of the identity. Skip only the regions which
// would be entirely hidden or clip through a closed garment.
struct Coverage {
  bool face=false,crown=false,neck=false,upperArms=false,forearms=false,hands=false;
};

class Models {
 public:
  explicit Models(const Assets&);
  void draw(const Attachments&,const Person&,Coverage)const;
 private:
  struct Anatomy {uint32_t head,neck,arm,forearm;};
  Anatomy fit[2];
  uint32_t hair[2][2],beard[2],hand[2][2];
};
} // namespace battle::people
