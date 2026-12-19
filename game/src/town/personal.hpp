#pragma once
#include "ledger.hpp"

namespace battle::rts {
// A school visit is a private shift with a quoted tuition fee. It never
// reserves workshop inputs, takes a town wage, or equips the student.
inline bool isLesson(const Resident& r) {
  const auto& a = r.agreement;
  return a.personal() && a.stage == Delivery::Work && a.good == Resource::Gold && a.price > 0;
}
bool completeLesson(World&, TownView&, const Resident&, const Object&);

// Only the host knows the next opportunity. Completed travel, purchases
// and work remain visible through the ordinary household and skills ledger.
class PersonalTime {
public:
  enum class Activity : uint8_t { None, Provisions, Neighbour, Practice, Repair, Forage, Explore };
  struct Day {
    int resident = 0, family = 0, morning = 0, next = 0;
    int turns = 0, ticket = 0;
    Activity activity = Activity::None;
    bool operator==(const Day&) const = default;
  };

  void refresh(const World&, const TownView&, int player, bool urgent);
  uint64_t digest(uint64_t value) const;

private:
  friend class Community;
  std::vector<Day> days;
  // Scratch space rebuilt for each scheduling pass.
  std::vector<HouseholdStock> stores;
  std::vector<bool> busy;
  std::vector<int> schools;
  int openings = 0;
};
} // namespace battle::rts
