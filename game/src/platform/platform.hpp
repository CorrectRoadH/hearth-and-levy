#pragma once
#include "people/motion.hpp"
#include <cstdint>
#include <filesystem>

namespace battle {

// Opaque handle to a native OS window.
struct Window;

enum class InputEvent : uint8_t {
  KeyDown,
  KeyUp,
  AltKeyDown,
  AltKeyUp,
  Char,
  MouseMove,
  LeftDown,
  LeftUp,
  RightDown,
  RightUp,
  MiddleDown,
  MiddleUp,
  Wheel,
  RawMouse,
  FocusLost,
};

// Platform-neutral key codes (0..255). Printable ASCII letters ('A'..'Z') and
// digits ('0'..'9') use their ASCII code points directly.
enum Key : int {
  KeyNone = 0,
  KeyLeftButton = 0x01,
  KeyRightButton = 0x02,
  KeyBack = 0x08,
  KeyTab = 0x09,
  KeyReturn = 0x0D,
  KeyShift = 0x10,
  KeyControl = 0x11,
  KeyEscape = 0x1B,
  KeySpace = 0x20,
  KeyHome = 0x24,
  KeyLeft = 0x25,
  KeyUp = 0x26,
  KeyRight = 0x27,
  KeyDown = 0x28,
  KeyNumpad0 = 0x60,
  KeyAdd = 0x6B,
  KeySubtract = 0x6D,
  KeyF1 = 0x70,
  KeyF2 = 0x71,
  KeyF3 = 0x72,
  KeyF4 = 0x73,
  KeyF5 = 0x74,
  KeyF6 = 0x75,
  KeyF11 = 0x7A,
  KeyPlus = 0xBB,
  KeyMinus = 0xBD,
};

// Modifier bitmask carried in Input::value for mouse events.
namespace Mod {
constexpr int LeftButton = 1 << 0;
constexpr int Shift = 1 << 1;
constexpr int Control = 1 << 2;
}  // namespace Mod

constexpr int WheelNotch = 120;

struct Input {
  InputEvent event = InputEvent::FocusLost;
  int value = 0;  // Key code, ASCII char, Mod mask, or wheel delta (WheelNotch per click)
  Point at{};     // Client pixel coordinates, or relative (dx, dy) for RawMouse
};

namespace platform {

void* nativeVulkanSurface(Window* window);
void setWindowTitle(Window* window, const char* title);
bool windowClientSize(Window* window, int& w, int& h);
bool windowMinimized(Window* window);
bool windowForeground(Window* window);
bool keyDown(int key);
void setWindowFullscreen(Window* window, bool fullscreen);
void resizeWindow(Window* window, int w, int h);
void postInput(Window* window, Input input);
bool setRelativeMouse(Window* window, bool enabled);
void sleepMs(int ms);
std::filesystem::path executableDir();
std::filesystem::path userDataDir();
std::string systemLocale();
uint64_t processId();
uint64_t tickCountMs();
void setStdoutBinary();

}  // namespace platform
}  // namespace battle
