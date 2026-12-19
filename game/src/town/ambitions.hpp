#pragma once
#include "ledger.hpp"

namespace battle::rts {
// An ambition belongs to one host-side resident. A guest can see the
// resulting work and purchases, never a goal, its progress or the next one.
class Ambitions {
public:
  enum class Wish { Study, Provision, Savings, Home, Watch, Explore };
  struct Goal {
    int resident = 0, family = 0;
    Wish wish = Wish::Study;
    Job job = Job::Auto;
    int began = 0, progress = 0, target = 0, baseline = 0, completed = -1;
    int lastTicket = 0;
    bool done() const { return completed >= 0; }
    bool operator==(const Goal &) const = default;
  };

  void refresh(const World &, const TownView &, int player, bool urgent);
  int influence(const World &, const TownView &, const Resident &, const Object &, Job, int site) const;
  Job outing(const World &, const TownView &, const Resident &, const Object &) const;
  void settled(const World &, const TownView &, const Resident &, const Object &, int previousIncome);
  const Goal *find(int resident) const;

private:
  std::vector<Goal> goals;
  std::vector<int> mealBalance;
  bool suspended = true;
  const Goal *voluntary(const World &, const TownView &, const Resident &, const Object &) const;
};

// Safe on the owner and on a decoded guest ledger. This reads only facts
// already shown in the resident, skill and household views.
std::string ambitionClue(const TownView &, const Resident &);
} // namespace battle::rts
