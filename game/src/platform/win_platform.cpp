#include "rts/app.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>
#include <fcntl.h>
#include <io.h>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>

namespace battle {

struct Window {
  HWND hwnd = nullptr;
};

std::vector<Input> events;
bool open = true;

namespace {

int mouseMods(WPARAM w) {
  int m = 0;
  if (w & MK_LBUTTON) m |= Mod::LeftButton;
  if (w & MK_SHIFT) m |= Mod::Shift;
  if (w & MK_CONTROL) m |= Mod::Control;
  return m;
}

LRESULT CALLBACK onEvent(HWND window, UINT message, WPARAM w, LPARAM l) {
  Point m{float(GET_X_LPARAM(l)), float(GET_Y_LPARAM(l))};
  switch (message) {
    case WM_SETCURSOR:
      if (LOWORD(l) == HTCLIENT && GetPropW(window, L"iso.relative")) {
        SetCursor(nullptr);
        return TRUE;
      }
      break;
    case WM_INPUT: {
      RAWINPUT data{};
      UINT size = sizeof(data);
      if (GetPropW(window, L"iso.relative") &&
          GetRawInputData(reinterpret_cast<HRAWINPUT>(l), RID_INPUT, &data, &size, sizeof(RAWINPUTHEADER)) == size &&
          data.header.dwType == RIM_TYPEMOUSE && !(data.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
        const auto& raw = data.data.mouse;
        if (raw.lLastX || raw.lLastY) events.push_back({InputEvent::RawMouse, 0, {float(raw.lLastX), float(raw.lLastY)}});
      }
      break;
    }
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
    case WM_SYSCHAR:
      if (w >= '1' && w <= '4' && (l & (1 << 29))) {
        if (message == WM_SYSKEYDOWN && !(l & (1 << 30))) events.push_back({InputEvent::AltKeyDown, int(w), {}});
        if (message == WM_SYSKEYUP) events.push_back({InputEvent::AltKeyUp, int(w), {}});
        return 0;
      }
      break;
    case WM_KEYDOWN:
      if (!(l & (1 << 30))) events.push_back({InputEvent::KeyDown, int(w), {}});
      return 0;
    case WM_KEYUP:
      events.push_back({InputEvent::KeyUp, int(w), {}});
      return 0;
    case WM_CHAR:
      events.push_back({InputEvent::Char, int(w), {}});
      return 0;
    case WM_MOUSEWHEEL:
      events.push_back({InputEvent::Wheel, int(GET_WHEEL_DELTA_WPARAM(w)), {}});
      return 0;
    case WM_LBUTTONDOWN:
      SetCapture(window);
      events.push_back({InputEvent::LeftDown, mouseMods(w) | Mod::LeftButton, m});
      return 0;
    case WM_LBUTTONUP:
      ReleaseCapture();
      events.push_back({InputEvent::LeftUp, mouseMods(w), m});
      return 0;
    case WM_RBUTTONDOWN:
      events.push_back({InputEvent::RightDown, mouseMods(w), m});
      return 0;
    case WM_RBUTTONUP:
      events.push_back({InputEvent::RightUp, mouseMods(w), m});
      return 0;
    case WM_MBUTTONDOWN:
      events.push_back({InputEvent::MiddleDown, mouseMods(w), m});
      return 0;
    case WM_MBUTTONUP:
      events.push_back({InputEvent::MiddleUp, mouseMods(w), m});
      return 0;
    case WM_MOUSEMOVE:
      events.push_back({InputEvent::MouseMove, mouseMods(w), m});
      return 0;
    case WM_KILLFOCUS:
      if (GetPropW(window, L"iso.relative")) ClipCursor(nullptr);
      events.push_back({InputEvent::FocusLost, 0, {}});
      break;
    case WM_CLOSE:
    case WM_DESTROY:
      open = false;
      return 0;
  }
  return DefWindowProcW(window, message, w, l);
}

POINT g_savedMouse{};

}  // namespace

Window* windowFor(Screen& s, bool smoke) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  WNDCLASSW kind{};
  kind.lpfnWndProc = onEvent;
  kind.hInstance = GetModuleHandleW(nullptr);
  kind.hIcon = LoadIconW(kind.hInstance, MAKEINTRESOURCEW(101));
  kind.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
  kind.lpszClassName = L"HearthAndLevy";
  RegisterClassW(&kind);
  if (!smoke) {
    s.w = std::min(s.w, GetSystemMetrics(SM_CXSCREEN) - 60);
    s.h = std::min(s.h, GetSystemMetrics(SM_CYSCREEN) - 125);
  }
  RECT r{0, 0, s.w, s.h};
  const DWORD style = smoke ? WS_POPUP : WS_OVERLAPPEDWINDOW | WS_VISIBLE;
  AdjustWindowRect(&r, style, FALSE);
  const int position = smoke ? 0 : CW_USEDEFAULT;
  HWND hwnd = CreateWindowW(kind.lpszClassName, L"Hearth & Levy  |  Preparing the battlefield", style, position,
                            position, r.right - r.left, r.bottom - r.top, nullptr, nullptr, kind.hInstance, nullptr);
  if (!hwnd) throw std::runtime_error("Window creation failed");
  if (smoke && (!GetClientRect(hwnd, &r) || r.right != s.w || r.bottom != s.h))
    throw std::runtime_error("Hidden test window did not match the requested render size");
  return new Window{hwnd};
}

void pump() {
  for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) {
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
}

namespace platform {

void* nativeVulkanSurface(Window* window) { return window ? window->hwnd : nullptr; }

void setWindowTitle(Window* window, const char* title) {
  if (!window || !title) return;
  int len = MultiByteToWideChar(CP_UTF8, 0, title, -1, nullptr, 0);
  std::wstring wide(len > 0 ? len - 1 : 0, L'\0');
  if (len > 1) MultiByteToWideChar(CP_UTF8, 0, title, -1, wide.data(), len);
  SetWindowTextW(window->hwnd, wide.c_str());
}

bool windowClientSize(Window* window, int& w, int& h) {
  RECT r{};
  if (!window || !GetClientRect(window->hwnd, &r)) return false;
  w = r.right;
  h = r.bottom;
  return w > 0 && h > 0;
}

bool windowMinimized(Window* window) { return window && IsIconic(window->hwnd) != 0; }
bool windowForeground(Window* window) { return window && GetForegroundWindow() == window->hwnd; }
bool keyDown(int key) { return GetAsyncKeyState(key) < 0; }

void setWindowFullscreen(Window* window, bool fullscreen) {
  static WINDOWPLACEMENT saved{sizeof(WINDOWPLACEMENT)};
  if (!window) return;
  HWND hwnd = window->hwnd;
  if (fullscreen) {
    GetWindowPlacement(hwnd, &saved);
    MONITORINFO mi{sizeof(MONITORINFO)};
    GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
    const auto area = mi.rcMonitor;
    SetWindowLongPtrW(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowPos(hwnd, HWND_TOP, area.left, area.top, area.right - area.left, area.bottom - area.top,
                 SWP_FRAMECHANGED);
  } else {
    SetWindowLongPtrW(hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
    SetWindowPlacement(hwnd, &saved);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
  }
}

void resizeWindow(Window* window, int w, int h) {
  if (!window) return;
  SetWindowPos(window->hwnd, nullptr, 0, 0, w, h, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER);
}

void postInput(Window* window, Input input) {
  if (!window) {
    battle::events.push_back(input);
    return;
  }
  HWND hwnd = window->hwnd;
  auto packMods = [](int m) -> WPARAM {
    WPARAM w = 0;
    if (m & Mod::LeftButton) w |= MK_LBUTTON;
    if (m & Mod::Shift) w |= MK_SHIFT;
    if (m & Mod::Control) w |= MK_CONTROL;
    return w;
  };
  LPARAM pos = MAKELPARAM(int(input.at.x), int(input.at.z));
  switch (input.event) {
    case InputEvent::KeyDown: SendMessageW(hwnd, WM_KEYDOWN, WPARAM(input.value), 0); break;
    case InputEvent::KeyUp: SendMessageW(hwnd, WM_KEYUP, WPARAM(input.value), 0); break;
    case InputEvent::AltKeyDown: SendMessageW(hwnd, WM_SYSKEYDOWN, WPARAM(input.value), 1 << 29); break;
    case InputEvent::AltKeyUp: SendMessageW(hwnd, WM_SYSKEYUP, WPARAM(input.value), 1 << 29); break;
    case InputEvent::Char: SendMessageW(hwnd, WM_CHAR, WPARAM(input.value), 0); break;
    case InputEvent::MouseMove: SendMessageW(hwnd, WM_MOUSEMOVE, packMods(input.value), pos); break;
    case InputEvent::LeftDown: SendMessageW(hwnd, WM_LBUTTONDOWN, packMods(input.value), pos); break;
    case InputEvent::LeftUp: SendMessageW(hwnd, WM_LBUTTONUP, packMods(input.value), pos); break;
    case InputEvent::RightDown: SendMessageW(hwnd, WM_RBUTTONDOWN, packMods(input.value), pos); break;
    case InputEvent::RightUp: SendMessageW(hwnd, WM_RBUTTONUP, packMods(input.value), pos); break;
    case InputEvent::MiddleDown: SendMessageW(hwnd, WM_MBUTTONDOWN, packMods(input.value), pos); break;
    case InputEvent::MiddleUp: SendMessageW(hwnd, WM_MBUTTONUP, packMods(input.value), pos); break;
    case InputEvent::Wheel: SendMessageW(hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, uint16_t(int16_t(input.value))), pos); break;
    case InputEvent::FocusLost: SendMessageW(hwnd, WM_KILLFOCUS, 0, 0); break;
    case InputEvent::RawMouse: battle::events.push_back(input); break;
  }
}

bool setRelativeMouse(Window* window, bool enabled) {
  if (!window) return false;
  HWND hwnd = window->hwnd;
  if (enabled) {
    if (GetForegroundWindow() != hwnd) return false;
    if (!GetPropW(hwnd, L"iso.relative")) {
      RAWINPUTDEVICE mouse{1, 2, 0, hwnd};
      if (!RegisterRawInputDevices(&mouse, 1, sizeof(mouse))) return false;
      GetCursorPos(&g_savedMouse);
      SetPropW(hwnd, L"iso.relative", hwnd);
      SetCursor(nullptr);
    }
    RECT rect{};
    if (GetClientRect(hwnd, &rect) && rect.right > 0 && rect.bottom > 0) {
      MapWindowPoints(hwnd, nullptr, reinterpret_cast<POINT*>(&rect), 2);
      ClipCursor(&rect);
    }
    return true;
  }
  RAWINPUTDEVICE mouse{1, 2, RIDEV_REMOVE, nullptr};
  RegisterRawInputDevices(&mouse, 1, sizeof(mouse));
  RemovePropW(hwnd, L"iso.relative");
  ClipCursor(nullptr);
  if (GetForegroundWindow() == hwnd) SetCursorPos(g_savedMouse.x, g_savedMouse.y);
  SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
  return true;
}

void sleepMs(int ms) { Sleep(DWORD(ms)); }

std::filesystem::path executableDir() {
  wchar_t path[32768]{};
  GetModuleFileNameW(nullptr, path, 32768);
  return std::filesystem::path(path).parent_path();
}

std::filesystem::path userDataDir() {
  wchar_t* value = nullptr;
  size_t chars = 0;
  if (_wdupenv_s(&value, &chars, L"LOCALAPPDATA") || !value) return {};
  const std::unique_ptr<wchar_t, decltype(&std::free)> root(value, &std::free);
  return chars >= 2 ? std::filesystem::path(root.get()) : std::filesystem::path{};
}

std::string systemLocale() {
  wchar_t name[LOCALE_NAME_MAX_LENGTH]{};
  if (GetUserDefaultLocaleName(name, LOCALE_NAME_MAX_LENGTH) <= 0) return "en";
  int len = WideCharToMultiByte(CP_UTF8, 0, name, -1, nullptr, 0, nullptr, nullptr);
  if (len <= 1) return "en";
  std::string result(size_t(len - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, name, -1, result.data(), len, nullptr, nullptr);
  return result;
}

uint64_t processId() { return uint64_t(GetCurrentProcessId()); }
uint64_t tickCountMs() { return uint64_t(GetTickCount64()); }
void setStdoutBinary() { _setmode(_fileno(stdout), _O_BINARY); }

}  // namespace platform
}  // namespace battle
