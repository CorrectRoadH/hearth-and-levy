#pragma once
#include <windows.h>
#include "hud.hpp"
#include <vector>
namespace battle {
struct Input {
  UINT event;
  WPARAM key;
  Point at;
};
extern std::vector<Input> events;
extern bool open;
HWND windowFor(Screen& screen,bool hidden);
void pump();
namespace rts {
int playTown(int argc,char** argv);
int inspectCharacters(int argc,char** argv);
}
} // namespace battle
