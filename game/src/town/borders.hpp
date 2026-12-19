#pragma once
#include "rts/rules.hpp"

namespace battle::rts {
enum class Travel : uint8_t { Stay, Visit, Settle, Count };
enum class Journey : uint8_t { Home, Outward, Meeting, Inward, Count };
// The guest sees agreed destinations and the history of exchanges with
// this seat. Neither party receives a foreign purse, roster or live stock.
struct Border {
  bool proposed=false,invited=false;
  Travel policy=Travel::Stay;
  int until=0,visits=0,meetings=0,purchases=0,moved=0,arrivals=0;
  bool signedPact()const{return proposed&&invited;}
  bool operator==(const Border&)const=default;
};
struct TravelPlan {
  Journey stage=Journey::Home;
  int partner=-1,site=0,until=0;
  bool active()const{return stage!=Journey::Home;}
  bool operator==(const TravelPlan&)const=default;
};
} // namespace battle::rts
