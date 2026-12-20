#pragma once
#include "platform/platform.hpp"
#include "hud.hpp"
#include <vector>
namespace battle {
extern std::vector<Input> events;
extern bool open;
Window* windowFor(Screen& screen, bool hidden);
void pump();
namespace rts {
int playTown(int argc, char** argv);
int inspectCharacters(int argc, char** argv);
}
}  // namespace battle
