#pragma once
#include "people/motion.hpp"
#include <vector>

namespace battle {
// Window events in the form shared by every platform. Letters and digits
// use their uppercase ASCII codes. Mouse positions are client pixels.
enum class Signal : uint8_t {
  KeyDown, KeyUp, AltDown, AltUp, Text, Move, Look, Wheel,
  LeftDown, LeftUp, RightDown, RightUp, MiddleDown, MiddleUp, FocusLost
};
namespace Key {
enum Code : int {
  Backspace = 8, Tab = 9, Enter = 13, Shift = 16, Control = 17, Alt = 18, Escape = 27, Space = 32,
  PageUp = 33, PageDown = 34, End = 35, Home = 36, Left = 37, Up = 38, Right = 39, Down = 40,
  Insert = 45, Delete = 46, Pad0 = 96, PadAdd = 107, PadSubtract = 109, F1 = 112, F2, F3, F4, F5,
  F6, F7, F8, F9, F10, F11, F12, Semicolon = 186, Plus, Comma, Minus, Period, Slash, Grave,
  LeftBracket = 219, Backslash, RightBracket, Quote, Count = 256
};
}
// Held buttons and modifiers accompany mouse events.
namespace Held {
enum Bits : int { Left = 1, Right = 2, Shift = 4, Control = 8, Middle = 16 };
}
constexpr int wheelNotch = 120;
struct Input {
  Signal event;
  int key;  // a key, a character, held modifiers or the wheel travel
  Point at;
};
extern std::vector<Input> events;
extern bool open;
void pump();
}  // namespace battle
