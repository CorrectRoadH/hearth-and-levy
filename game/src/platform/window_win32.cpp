#include "window.hpp"
#include "wide.hpp"
#include <windowsx.h>
#include <stdexcept>

namespace battle {
std::vector<Input> events;
bool open = true;

namespace {
constexpr wchar_t className[] = L"HearthAndLevy";
constexpr DWORD framed = WS_OVERLAPPEDWINDOW, plain = WS_POPUP;
constexpr UINT_PTR heldTimer = 1;
constexpr int smallest[]{640, 360};

int modifiers(WPARAM w) {
  return (w & MK_LBUTTON ? Held::Left : 0) | (w & MK_RBUTTON ? Held::Right : 0) | (w & MK_SHIFT ? Held::Shift : 0) |
         (w & MK_CONTROL ? Held::Control : 0) | (w & MK_MBUTTON ? Held::Middle : 0);
}
bool sideKey(WPARAM w) { return (w >= '1' && w <= '4') || w == VK_RETURN; }
}  // namespace

struct Window::Native {
  HWND window = nullptr;
  bool hidden = false, full = false, captured = false, fenced = false;
  POINT pointer{};
  WINDOWPLACEMENT before{sizeof(WINDOWPLACEMENT)};
  std::function<void()> work;

  static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM w, LPARAM l) {
    auto* self = reinterpret_cast<Native*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return self ? self->handle(message, w, l) : DefWindowProcW(window, message, w, l);
  }
  LRESULT handle(UINT message, WPARAM w, LPARAM l);
  DWORD style() const { return (full || hidden ? plain : framed) | (hidden ? 0 : WS_VISIBLE); }
  void confine() const {
    RECT area{};
    if (GetClientRect(window, &area) && area.right > 0 && area.bottom > 0) {
      MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&area), 2);
      ClipCursor(&area);
    }
  }
};

LRESULT Window::Native::handle(UINT message, WPARAM w, LPARAM l) {
  const Point at{float(GET_X_LPARAM(l)), float(GET_Y_LPARAM(l))};
  const auto post = [&](Signal event, int key, Point p = {}) { events.push_back({event, key, p}); };
  switch (message) {
    case WM_SETCURSOR:
      if (LOWORD(l) == HTCLIENT && captured) {
        SetCursor(nullptr);
        return TRUE;
      }
      break;
    case WM_INPUT: {
      RAWINPUT data{};
      UINT size = sizeof(data);
      if (captured &&
          GetRawInputData(reinterpret_cast<HRAWINPUT>(l), RID_INPUT, &data, &size, sizeof(RAWINPUTHEADER)) == size &&
          data.header.dwType == RIM_TYPEMOUSE && !(data.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
        const auto& raw = data.data.mouse;
        if (raw.lLastX || raw.lLastY)
          post(Signal::Look, 0, {float(raw.lLastX), float(raw.lLastY)});
      }
      break;
    }
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
    case WM_SYSCHAR:
      // Only the town's Alt+number shortcuts and Alt+Enter. Other system
      // keys, including Alt+F4, still go to the default window procedure.
      if (sideKey(w) && (l & (1 << 29))) {
        if (message == WM_SYSKEYDOWN && !(l & (1 << 30)))
          post(Signal::AltDown, int(w));
        if (message == WM_SYSKEYUP)
          post(Signal::AltUp, int(w));
        return 0;
      }
      break;
    case WM_SYSCOMMAND:
      // Alt on its own would open the window menu and swallow the next key.
      if ((w & 0xfff0) == SC_KEYMENU && !l)
        return 0;
      break;
    case WM_KEYDOWN:
      if (!(l & (1 << 30)))
        post(Signal::KeyDown, int(w));
      return 0;
    case WM_KEYUP:
      post(Signal::KeyUp, int(w));
      return 0;
    case WM_CHAR:
      post(Signal::Text, int(w));
      return 0;
    case WM_MOUSEWHEEL:
      post(Signal::Wheel, GET_WHEEL_DELTA_WPARAM(w));
      return 0;
    case WM_MOUSEMOVE:
      post(Signal::Move, modifiers(w), at);
      return 0;
    case WM_LBUTTONDOWN:
      SetCapture(window);
      post(Signal::LeftDown, modifiers(w), at);
      return 0;
    case WM_LBUTTONUP:
      ReleaseCapture();
      post(Signal::LeftUp, modifiers(w), at);
      return 0;
    case WM_RBUTTONDOWN:
      post(Signal::RightDown, modifiers(w), at);
      return 0;
    case WM_RBUTTONUP:
      post(Signal::RightUp, modifiers(w), at);
      return 0;
    case WM_MBUTTONDOWN:
      post(Signal::MiddleDown, modifiers(w), at);
      return 0;
    case WM_MBUTTONUP:
      post(Signal::MiddleUp, modifiers(w), at);
      return 0;
    case WM_KILLFOCUS:
      if (captured || fenced)
        ClipCursor(nullptr);
      fenced = false;
      post(Signal::FocusLost, 0);
      break;
    case WM_GETMINMAXINFO:
      if (!hidden && !full) {
        RECT frame{0, 0, smallest[0], smallest[1]};
        AdjustWindowRectExForDpi(&frame, framed, FALSE, 0, GetDpiForWindow(window));
        reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize = {frame.right - frame.left, frame.bottom - frame.top};
        return 0;
      }
      break;
    case WM_DPICHANGED:
      if (!hidden && !full) {
        const auto& r = *reinterpret_cast<const RECT*>(l);
        SetWindowPos(window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
      }
      return 0;
    case WM_ENTERSIZEMOVE:
    case WM_ENTERMENULOOP:
      SetTimer(window, heldTimer, 15, nullptr);
      break;
    case WM_EXITSIZEMOVE:
    case WM_EXITMENULOOP:
      KillTimer(window, heldTimer);
      break;
    case WM_TIMER:
      if (w == heldTimer) {
        if (work)
          work();
        return 0;
      }
      break;
    case WM_CLOSE:
    case WM_DESTROY:
      open = false;
      return 0;
  }
  return DefWindowProcW(window, message, w, l);
}

Window::Window(const Options& options) : native(std::make_unique<Native>()) {
  auto& n = *native;
  n.hidden = options.hidden;
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  const HINSTANCE program = GetModuleHandleW(nullptr);
  WNDCLASSW kind{};
  kind.lpfnWndProc = Native::procedure;
  kind.hInstance = program;
  kind.hIcon = LoadIconW(program, MAKEINTRESOURCEW(101));
  kind.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
  kind.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
  kind.lpszClassName = className;
  RegisterClassW(&kind);
  // Hidden render checks must retain the requested pixel dimensions
  // even when the desktop is smaller than the test target.
  int w = options.w > 0 ? options.w : 1600, h = options.h > 0 ? options.h : 900;
  RECT desk{};
  const UINT dpi = GetDpiForSystem();
  const DWORD style = n.hidden ? plain : framed;
  RECT frame{};
  AdjustWindowRectExForDpi(&frame, style, FALSE, 0, dpi);
  const int extraWidth = frame.right - frame.left, extraHeight = frame.bottom - frame.top;
  int x = 0, y = 0;
  if (!n.hidden && SystemParametersInfoW(SPI_GETWORKAREA, 0, &desk, 0)) {
    const int spaceWidth = desk.right - desk.left, spaceHeight = desk.bottom - desk.top;
    if (options.w <= 0 || options.h <= 0) {
      w = MulDiv(w, int(dpi), 96);
      h = MulDiv(h, int(dpi), 96);
    }
    w = std::max(smallest[0], std::min(w, spaceWidth - extraWidth));
    h = std::max(smallest[1], std::min(h, spaceHeight - extraHeight));
    x = desk.left + std::max(0, (spaceWidth - w - extraWidth) / 2);
    y = desk.top + std::max(0, (spaceHeight - h - extraHeight) / 2);
  }
  n.window = CreateWindowW(className, L"Hearth & Levy", style, x, y, w + extraWidth, h + extraHeight, nullptr, nullptr,
                           program, nullptr);
  if (!n.window)
    throw std::runtime_error("Window creation failed");
  SetWindowLongPtrW(n.window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&n));
  if (n.hidden) {
    const auto actual = size();
    if (actual.w != w || actual.h != h)
      throw std::runtime_error("Hidden test window did not match the requested render size");
    return;
  }
  ShowWindow(n.window, options.maximised ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
  SetForegroundWindow(n.window);
  if (options.fullscreen)
    fullscreen(true);
}
Window::~Window() {
  look(false);
  confine(false);
  SetWindowLongPtrW(native->window, GWLP_USERDATA, 0);
  DestroyWindow(native->window);
}
void* Window::surface() const { return native->window; }
Window::Extent Window::size() const {
  RECT r{};
  return !IsIconic(native->window) && GetClientRect(native->window, &r) ? Extent{r.right, r.bottom} : Extent{};
}
Window::Extent Window::restored() const {
  const auto& n = *native;
  WINDOWPLACEMENT place{sizeof(WINDOWPLACEMENT)};
  if (n.full)
    place = n.before;
  else
    GetWindowPlacement(n.window, &place);
  RECT frame{};
  AdjustWindowRectExForDpi(&frame, n.hidden ? plain : framed, FALSE, 0, GetDpiForWindow(n.window));
  const RECT& r = place.rcNormalPosition;
  return {r.right - r.left - (frame.right - frame.left), r.bottom - r.top - (frame.bottom - frame.top)};
}
Window::Extent Window::display() const {
  MONITORINFO screen{sizeof(MONITORINFO)};
  GetMonitorInfoW(MonitorFromWindow(native->window, MONITOR_DEFAULTTONEAREST), &screen);
  const RECT& area = screen.rcMonitor;
  return {area.right - area.left, area.bottom - area.top};
}
bool Window::minimised() const { return IsIconic(native->window) != 0; }
bool Window::maximised() const {
  return native->full ? native->before.showCmd == SW_SHOWMAXIMIZED : IsZoomed(native->window) != 0;
}
bool Window::fullscreen() const { return native->full; }
bool Window::focused() const { return GetForegroundWindow() == native->window; }
void Window::fullscreen(bool on) {
  auto& n = *native;
  if (n.full == on)
    return;
  if (on) {
    GetWindowPlacement(n.window, &n.before);
    MONITORINFO screen{sizeof(MONITORINFO)};
    GetMonitorInfoW(MonitorFromWindow(n.window, MONITOR_DEFAULTTONEAREST), &screen);
    const RECT& area = screen.rcMonitor;
    n.full = true;
    SetWindowLongPtrW(n.window, GWL_STYLE, LONG_PTR(n.style()));
    SetWindowPos(n.window, HWND_TOP, area.left, area.top, area.right - area.left, area.bottom - area.top,
                 SWP_FRAMECHANGED | (n.hidden ? SWP_NOACTIVATE : 0));
  } else {
    n.full = false;
    SetWindowLongPtrW(n.window, GWL_STYLE, LONG_PTR(n.style()));
    if (n.hidden) {
      const RECT& r = n.before.rcNormalPosition;
      SetWindowPos(n.window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                   SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
    } else {
      SetWindowPlacement(n.window, &n.before);
      SetWindowPos(n.window, nullptr, 0, 0, 0, 0, SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
    }
  }
}
void Window::resize(int w, int h) {
  auto& n = *native;
  fullscreen(false);
  if (IsZoomed(n.window))
    ShowWindow(n.window, SW_RESTORE);
  RECT frame{0, 0, w, h};
  AdjustWindowRectExForDpi(&frame, n.hidden ? plain : framed, FALSE, 0, GetDpiForWindow(n.window));
  RECT now{};
  GetWindowRect(n.window, &now);
  int width = frame.right - frame.left, height = frame.bottom - frame.top, x = now.left, y = now.top;
  MONITORINFO screen{sizeof(MONITORINFO)};
  if (!n.hidden && GetMonitorInfoW(MonitorFromWindow(n.window, MONITOR_DEFAULTTONEAREST), &screen)) {
    // Keep the title bar and every edge within reach.
    const RECT& area = screen.rcWork;
    width = std::min(width, int(area.right - area.left));
    height = std::min(height, int(area.bottom - area.top));
    x = std::clamp(x, int(area.left), int(area.right) - width);
    y = std::clamp(y, int(area.top), int(area.bottom) - height);
  }
  SetWindowPos(n.window, nullptr, x, y, width, height, SWP_NOACTIVATE | SWP_NOZORDER);
}
void Window::title(std::string_view text) { SetWindowTextW(native->window, wide(text).c_str()); }
bool Window::look(bool on) {
  auto& n = *native;
  if (!on) {
    if (!n.captured)
      return true;
    RAWINPUTDEVICE mouse{1, 2, RIDEV_REMOVE, nullptr};
    RegisterRawInputDevices(&mouse, 1, sizeof(mouse));
    ClipCursor(nullptr);
    if (focused())
      SetCursorPos(n.pointer.x, n.pointer.y);
    SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
    n.captured = false;
    return true;
  }
  if (!focused())
    return true;
  if (!n.captured) {
    RAWINPUTDEVICE mouse{1, 2, 0, n.window};
    if (!RegisterRawInputDevices(&mouse, 1, sizeof(mouse)))
      return false;
    GetCursorPos(&n.pointer);
    SetCursor(nullptr);
    n.captured = true;
  }
  n.confine();
  return true;
}
std::optional<Point> Window::pointer() const {
  POINT p{};
  if (native->captured || !focused() || !GetCursorPos(&p) || WindowFromPoint(p) != native->window)
    return {};
  ScreenToClient(native->window, &p);
  const auto area = size();
  if (p.x < 0 || p.y < 0 || p.x >= area.w || p.y >= area.h)
    return {};
  return Point{float(p.x), float(p.y)};
}
void Window::confine(bool on) {
  auto& n = *native;
  on = on && focused() && !n.captured;
  if (on)
    n.confine();
  else if (n.fenced && !n.captured)
    ClipCursor(nullptr);
  n.fenced = on;
}
std::string Window::clipboard() const {
  std::string text;
  if (!OpenClipboard(native->window))
    return text;
  if (const HANDLE data = GetClipboardData(CF_UNICODETEXT))
    if (const auto* letters = static_cast<const wchar_t*>(GlobalLock(data))) {
      text = narrow({letters, wcsnlen(letters, GlobalSize(data) / sizeof(wchar_t))});
      GlobalUnlock(data);
    }
  CloseClipboard();
  return text;
}
void Window::clipboard(std::string_view text) {
  const auto letters = wide(text);
  const size_t bytes = (letters.size() + 1) * sizeof(wchar_t);
  const HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, bytes);
  if (!data)
    return;
  if (void* target = GlobalLock(data)) {
    memcpy(target, letters.c_str(), bytes);
    GlobalUnlock(data);
  }
  if (OpenClipboard(native->window)) {
    EmptyClipboard();
    const bool given = SetClipboardData(CF_UNICODETEXT, data) != nullptr;
    CloseClipboard();
    if (given)
      return;
  }
  GlobalFree(data);
}
void Window::whileHeld(std::function<void()> work) { native->work = std::move(work); }
void Window::send(Signal event, int key, Point at) {
  const LPARAM place = MAKELPARAM(int(at.x), int(at.z)), alt = 1 << 29;
  const auto post = [&](UINT message, WPARAM w, LPARAM l) { SendMessageW(native->window, message, w, l); };
  const WPARAM held = WPARAM((key & Held::Left ? MK_LBUTTON : 0) | (key & Held::Right ? MK_RBUTTON : 0) |
                             (key & Held::Shift ? MK_SHIFT : 0) | (key & Held::Control ? MK_CONTROL : 0) |
                             (key & Held::Middle ? MK_MBUTTON : 0));
  switch (event) {
    case Signal::KeyDown: return post(WM_KEYDOWN, WPARAM(key), 0);
    case Signal::KeyUp: return post(WM_KEYUP, WPARAM(key), 0);
    case Signal::AltDown: return post(WM_SYSKEYDOWN, WPARAM(key), alt);
    case Signal::AltUp: return post(WM_SYSKEYUP, WPARAM(key), alt);
    case Signal::Text: return post(WM_CHAR, WPARAM(key), 0);
    case Signal::Wheel: return post(WM_MOUSEWHEEL, MAKEWPARAM(0, key), 0);
    case Signal::Move: return post(WM_MOUSEMOVE, held, place);
    case Signal::LeftDown: return post(WM_LBUTTONDOWN, held, place);
    case Signal::LeftUp: return post(WM_LBUTTONUP, held, place);
    case Signal::RightDown: return post(WM_RBUTTONDOWN, held, place);
    case Signal::RightUp: return post(WM_RBUTTONUP, held, place);
    case Signal::MiddleDown: return post(WM_MBUTTONDOWN, held, place);
    case Signal::MiddleUp: return post(WM_MBUTTONUP, held, place);
    case Signal::FocusLost: return post(WM_KILLFOCUS, 0, 0);
    case Signal::Look: events.push_back({event, key, at});
  }
}
void pump() {
  for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) {
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
}
}  // namespace battle
