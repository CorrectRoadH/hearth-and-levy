#include "window.hpp"
#include "system.hpp"
#include <iso/iso.h>
#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XInput2.h>
#include <X11/extensions/Xrandr.h>
#include <X11/keysym.h>
#include <poll.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <thread>

namespace battle {
std::vector<Input> events;
bool open = true;

namespace {
constexpr int smallest[]{640, 360};
constexpr int crestSide = 256;
Window::Native* current = nullptr;

int keyOf(KeySym symbol) {
  if (symbol >= XK_a && symbol <= XK_z)
    return int(symbol - XK_a) + 'A';
  if ((symbol >= XK_A && symbol <= XK_Z) || (symbol >= XK_0 && symbol <= XK_9))
    return int(symbol);
  if (symbol >= XK_F1 && symbol <= XK_F12)
    return Key::F1 + int(symbol - XK_F1);
  if (symbol >= XK_KP_0 && symbol <= XK_KP_9)
    return Key::Pad0 + int(symbol - XK_KP_0);
  switch (symbol) {
    case XK_BackSpace: return Key::Backspace;
    case XK_Tab: case XK_ISO_Left_Tab: return Key::Tab;
    case XK_Return: case XK_KP_Enter: return Key::Enter;
    case XK_Shift_L: case XK_Shift_R: return Key::Shift;
    case XK_Control_L: case XK_Control_R: return Key::Control;
    case XK_Alt_L: case XK_Alt_R: case XK_Meta_L: case XK_Meta_R: return Key::Alt;
    case XK_Escape: return Key::Escape;
    case XK_space: return Key::Space;
    case XK_Prior: return Key::PageUp;
    case XK_Next: return Key::PageDown;
    case XK_End: return Key::End;
    case XK_Home: return Key::Home;
    case XK_Left: return Key::Left;
    case XK_Up: return Key::Up;
    case XK_Right: return Key::Right;
    case XK_Down: return Key::Down;
    case XK_Insert: return Key::Insert;
    case XK_Delete: return Key::Delete;
    case XK_KP_Insert: return Key::Pad0;
    case XK_KP_Add: return Key::PadAdd;
    case XK_KP_Subtract: return Key::PadSubtract;
    case XK_semicolon: return Key::Semicolon;
    case XK_equal: case XK_plus: return Key::Plus;
    case XK_comma: return Key::Comma;
    case XK_minus: return Key::Minus;
    case XK_period: return Key::Period;
    case XK_slash: return Key::Slash;
    case XK_grave: return Key::Grave;
    case XK_bracketleft: return Key::LeftBracket;
    case XK_backslash: return Key::Backslash;
    case XK_bracketright: return Key::RightBracket;
    case XK_apostrophe: return Key::Quote;
    default: return 0;
  }
}
// Layouts without Latin letters or with digits behind Shift fall back to the
// place of the key. X11 numbers those of a PC keyboard from the left.
int keyAt(unsigned code) {
  constexpr std::string_view rows[]{"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
  constexpr unsigned first[]{10, 24, 38, 52};
  for (size_t row = 0; row < std::size(rows); ++row)
    if (code >= first[row] && code < first[row] + rows[row].size())
      return rows[row][code - first[row]];
  return 0;
}
int modifiers(unsigned state) {
  return (state & Button1Mask ? Held::Left : 0) | (state & Button3Mask ? Held::Right : 0) |
         (state & ShiftMask ? Held::Shift : 0) | (state & ControlMask ? Held::Control : 0) |
         (state & Button2Mask ? Held::Middle : 0);
}
}  // namespace

struct Window::Native {
  Display* display = nullptr;
  ::Window window = 0, root = 0;
  Cursor blank = 0;
  iso_x11_window handle{};
  int width = 0, height = 0, plainWidth = 0, plainHeight = 0;
  int touch = -1;  // opcode of the input extension
  bool hidden = false, full = false, wide = false, iconic = false, focus = false, captured = false, fenced = false;
  Point pointer{};
  std::array<bool, Key::Count> pressed{};
  std::string copied;
  Atom deletion, protocols, ping, state, stateFull, stateWide, stateTall, stateHidden, name, utf8, clip, targets, transfer, wmState;

  void post(Signal event, int key, Point at = {}) { events.push_back({event, key, at}); }
  Atom atom(const char* text) { return XInternAtom(display, text, False); }
  void dispatch(XEvent& e);
  void key(XKeyEvent& e, bool down);
  void readState();
  void ask(Atom first, Atom second, bool on);
  void offer(const XSelectionRequestEvent& request);
};

void Window::Native::key(XKeyEvent& e, bool down) {
  int id = keyOf(XkbKeycodeToKeysym(display, KeyCode(e.keycode), 0, 0));
  // The digit row of some layouts needs Shift for its digits.
  if (const int place = keyAt(e.keycode); !id || (place >= '0' && place <= '9'))
    id = place ? place : id;
  if (id) {
    const bool repeat = down && pressed[size_t(id)];
    pressed[size_t(id)] = down;
    if ((e.state & Mod1Mask) && ((id >= '1' && id <= '4') || id == Key::Enter)) {
      if (!repeat)
        post(down ? Signal::AltDown : Signal::AltUp, id);
      return;
    }
    if (!repeat)
      post(down ? Signal::KeyDown : Signal::KeyUp, id);
  }
  if (!down)
    return;
  char text[8]{};
  if (XLookupString(&e, text, sizeof(text), nullptr, nullptr) == 1)
    post(Signal::Text, static_cast<unsigned char>(text[0]));
}
void Window::Native::readState() {
  const auto read = [&](Atom property, Atom type, auto&& use) {
    Atom actual = 0;
    int format = 0;
    unsigned long count = 0, rest = 0;
    unsigned char* data = nullptr;
    if (XGetWindowProperty(display, window, property, 0, 64, False, type, &actual, &format, &count, &rest, &data) == Success && data) {
      if (format == 32)
        for (unsigned long i = 0; i < count; ++i)
          use(i, reinterpret_cast<const unsigned long*>(data)[i]);
      XFree(data);
    }
  };
  bool covers = false, tall = false, broad = false, away = false;
  read(state, XA_ATOM, [&](unsigned long, unsigned long value) {
    covers |= value == stateFull;
    broad |= value == stateWide;
    tall |= value == stateTall;
    away |= value == stateHidden;
  });
  read(wmState, wmState, [&](unsigned long i, unsigned long value) { away |= !i && value == IconicState; });
  full = covers;
  wide = broad && tall;
  iconic = away;
}
void Window::Native::ask(Atom first, Atom second, bool on) {
  XEvent e{};
  e.xclient.type = ClientMessage;
  e.xclient.window = window;
  e.xclient.message_type = state;
  e.xclient.format = 32;
  e.xclient.data.l[0] = on;
  e.xclient.data.l[1] = long(first);
  e.xclient.data.l[2] = long(second);
  e.xclient.data.l[3] = 1;
  XSendEvent(display, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &e);
  XFlush(display);
}
void Window::Native::offer(const XSelectionRequestEvent& request) {
  XEvent reply{};
  auto& r = reply.xselection;
  r.type = SelectionNotify;
  r.requestor = request.requestor;
  r.selection = request.selection;
  r.target = request.target;
  r.time = request.time;
  r.property = request.property ? request.property : request.target;
  if (request.target == targets) {
    const Atom list[]{targets, utf8, XA_STRING};
    XChangeProperty(display, r.requestor, r.property, XA_ATOM, 32, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(list), int(std::size(list)));
  } else if (request.target == utf8 || request.target == XA_STRING) {
    XChangeProperty(display, r.requestor, r.property, request.target, 8, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(copied.data()), int(copied.size()));
  } else {
    r.property = 0;
  }
  XSendEvent(display, r.requestor, False, 0, &reply);
}
void Window::Native::dispatch(XEvent& e) {
  switch (e.type) {
    case KeyPress: return key(e.xkey, true);
    case KeyRelease: return key(e.xkey, false);
    case MotionNotify: return post(Signal::Move, modifiers(e.xmotion.state), {float(e.xmotion.x), float(e.xmotion.y)});
    case ButtonPress:
    case ButtonRelease: {
      const bool down = e.type == ButtonPress;
      const Point at{float(e.xbutton.x), float(e.xbutton.y)};
      const int held = modifiers(e.xbutton.state);
      switch (e.xbutton.button) {
        case Button1: return post(down ? Signal::LeftDown : Signal::LeftUp, down ? held | Held::Left : held & ~Held::Left, at);
        case Button2: return post(down ? Signal::MiddleDown : Signal::MiddleUp, held, at);
        case Button3: return post(down ? Signal::RightDown : Signal::RightUp, down ? held | Held::Right : held & ~Held::Right, at);
        case Button4: return down ? post(Signal::Wheel, wheelNotch) : void();
        case Button5: return down ? post(Signal::Wheel, -wheelNotch) : void();
        default: return;
      }
    }
    case FocusIn:
      if (e.xfocus.mode != NotifyGrab && e.xfocus.mode != NotifyUngrab)
        focus = true;
      return;
    case FocusOut:
      if (e.xfocus.mode == NotifyGrab || e.xfocus.mode == NotifyUngrab)
        return;
      if (fenced)
        XUngrabPointer(display, CurrentTime);
      focus = fenced = false;
      pressed.fill(false);
      return post(Signal::FocusLost, 0);
    case ConfigureNotify:
      width = e.xconfigure.width;
      height = e.xconfigure.height;
      if (!full && !wide) {
        plainWidth = width;
        plainHeight = height;
      }
      return;
    case PropertyNotify:
      if (e.xproperty.atom == state || e.xproperty.atom == wmState)
        readState();
      return;
    case MappingNotify: XRefreshKeyboardMapping(&e.xmapping); return;
    case SelectionRequest: return offer(e.xselectionrequest);
    case ClientMessage:
      if (e.xclient.message_type == protocols && Atom(e.xclient.data.l[0]) == deletion)
        open = false;
      if (e.xclient.message_type == protocols && Atom(e.xclient.data.l[0]) == ping) {
        XEvent reply = e;
        reply.xclient.window = root;
        XSendEvent(display, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &reply);
      }
      return;
    case GenericEvent:
      if (captured && e.xcookie.extension == touch && XGetEventData(display, &e.xcookie)) {
        if (e.xcookie.evtype == XI_RawMotion) {
          const auto& raw = *static_cast<const XIRawEvent*>(e.xcookie.data);
          Point travel{};
          const double* value = raw.raw_values;
          for (int i = 0; i < std::min(2, raw.valuators.mask_len * 8); ++i)
            if (XIMaskIsSet(raw.valuators.mask, i))
              (i ? travel.z : travel.x) = float(*value++);
          if (travel.x || travel.z)
            post(Signal::Look, 0, travel);
        }
        XFreeEventData(display, &e.xcookie);
      }
      return;
    default: return;
  }
}

Window::Window(const Options& options) : native(std::make_unique<Native>()) {
  auto& n = *native;
  // The graphics driver shares this connection from its own threads.
  XInitThreads();
  n.display = XOpenDisplay(nullptr);
  if (!n.display)
    throw std::runtime_error("Hearth & Levy needs a desktop with X11 or XWayland. No display answered.");
  n.hidden = options.hidden;
  const int screen = DefaultScreen(n.display);
  n.root = RootWindow(n.display, screen);
  for (auto [member, text] : {std::pair{&Native::deletion, "WM_DELETE_WINDOW"}, {&Native::protocols, "WM_PROTOCOLS"},
                              {&Native::ping, "_NET_WM_PING"}, {&Native::state, "_NET_WM_STATE"},
                              {&Native::stateFull, "_NET_WM_STATE_FULLSCREEN"}, {&Native::stateWide, "_NET_WM_STATE_MAXIMIZED_HORZ"},
                              {&Native::stateTall, "_NET_WM_STATE_MAXIMIZED_VERT"}, {&Native::stateHidden, "_NET_WM_STATE_HIDDEN"},
                              {&Native::name, "_NET_WM_NAME"}, {&Native::utf8, "UTF8_STRING"}, {&Native::clip, "CLIPBOARD"},
                              {&Native::targets, "TARGETS"}, {&Native::transfer, "HEARTH_AND_LEVY_COPY"}, {&Native::wmState, "WM_STATE"}})
    n.*member = n.atom(text);
  n.width = options.w > 0 ? options.w : 1600;
  n.height = options.h > 0 ? options.h : 900;
  if (!n.hidden) {
    n.width = std::max(smallest[0], std::min(n.width, DisplayWidth(n.display, screen) - 60));
    n.height = std::max(smallest[1], std::min(n.height, DisplayHeight(n.display, screen) - 125));
  }
  n.plainWidth = n.width;
  n.plainHeight = n.height;
  XSetWindowAttributes looks{};
  looks.background_pixel = BlackPixel(n.display, screen);
  looks.event_mask = KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | FocusChangeMask |
                     StructureNotifyMask | PropertyChangeMask;
  looks.override_redirect = n.hidden;
  n.window = XCreateWindow(n.display, n.root, 0, 0, unsigned(n.width), unsigned(n.height), 0, CopyFromParent, InputOutput,
                           CopyFromParent, CWBackPixel | CWEventMask | CWOverrideRedirect, &looks);
  n.handle = {n.display, n.window};
  int major = 2, minor = 2, event = 0, error = 0;
  if (!XQueryExtension(n.display, "XInputExtension", &n.touch, &event, &error) || XIQueryVersion(n.display, &major, &minor) != Success)
    n.touch = -1;
  XkbSetDetectableAutoRepeat(n.display, True, nullptr);
  const char empty = 0;
  const Pixmap dot = XCreateBitmapFromData(n.display, n.window, &empty, 1, 1);
  XColor black{};
  n.blank = XCreatePixmapCursor(n.display, dot, dot, &black, &black, 0, 0);
  XFreePixmap(n.display, dot);
  current = &n;
  title("Hearth & Levy");
  if (n.hidden) {
    XSync(n.display, False);
    return;
  }
  Atom wanted[]{n.deletion, n.ping};
  XSetWMProtocols(n.display, n.window, wanted, int(std::size(wanted)));
  XSizeHints size{};
  size.flags = PMinSize;
  size.min_width = smallest[0];
  size.min_height = smallest[1];
  XSetWMNormalHints(n.display, n.window, &size);
  char instance[] = "hearth-and-levy", family[] = "HearthAndLevy";
  XClassHint kind{instance, family};
  XSetClassHint(n.display, n.window, &kind);
  std::vector<uint8_t> crest(size_t(crestSide) * crestSide * 4);
  if (std::ifstream in(platform::installDirectory() / "art" / "crest.rgba", std::ios::binary);
      in.read(reinterpret_cast<char*>(crest.data()), std::streamsize(crest.size()))) {
    std::vector<unsigned long> icon{crestSide, crestSide};
    for (size_t i = 0; i < crest.size(); i += 4)
      icon.push_back((unsigned long)(crest[i + 3]) << 24 | (unsigned long)(crest[i]) << 16 | (unsigned long)(crest[i + 1]) << 8 | crest[i + 2]);
    XChangeProperty(n.display, n.window, n.atom("_NET_WM_ICON"), XA_CARDINAL, 32, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(icon.data()), int(icon.size()));
  }
  if (options.fullscreen || options.maximised) {
    const Atom covers[]{n.stateFull}, fills[]{n.stateWide, n.stateTall};
    XChangeProperty(n.display, n.window, n.state, XA_ATOM, 32, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(options.fullscreen ? covers : fills), options.fullscreen ? 1 : 2);
  }
  XMapRaised(n.display, n.window);
  // The window manager may choose another size.
  XEvent mapped;
  XIfEvent(n.display, &mapped, [](Display*, XEvent* e, XPointer window) -> Bool {
    return e->type == MapNotify && e->xmap.window == *reinterpret_cast<::Window*>(window);
  }, reinterpret_cast<XPointer>(&n.window));
  XSync(n.display, False);
  pump();
  events.clear();
}
Window::~Window() {
  auto& n = *native;
  look(false);
  current = nullptr;
  XFreeCursor(n.display, n.blank);
  XDestroyWindow(n.display, n.window);
  XCloseDisplay(n.display);
}
void* Window::surface() const { return &native->handle; }
Window::Extent Window::size() const { return minimised() ? Extent{} : Extent{native->width, native->height}; }
Window::Extent Window::restored() const { return {native->plainWidth, native->plainHeight}; }
Window::Extent Window::display() const {
  const auto& n = *native;
  // Several screens may form one desktop.
  int x = 0, y = 0, count = 0;
  ::Window child = 0;
  XTranslateCoordinates(n.display, n.window, n.root, n.width / 2, n.height / 2, &x, &y, &child);
  Extent area{DisplayWidth(n.display, DefaultScreen(n.display)), DisplayHeight(n.display, DefaultScreen(n.display))};
  if (auto* screens = XRRGetMonitors(n.display, n.root, True, &count)) {
    for (int i = 0; i < count; ++i)
      if (const auto& s = screens[i]; x >= s.x && y >= s.y && x < s.x + s.width && y < s.y + s.height)
        area = {s.width, s.height};
    XRRFreeMonitors(screens);
  }
  return area;
}
bool Window::minimised() const { return !native->hidden && native->iconic; }
bool Window::maximised() const { return native->wide; }
bool Window::fullscreen() const { return native->full; }
bool Window::focused() const { return native->focus; }
void Window::fullscreen(bool on) {
  auto& n = *native;
  if (n.full == on)
    return;
  if (n.hidden) {
    // No window manager looks after a window that is never shown.
    const int screen = DefaultScreen(n.display);
    if (on) {
      n.plainWidth = n.width;
      n.plainHeight = n.height;
    }
    n.full = on;
    n.width = on ? DisplayWidth(n.display, screen) : n.plainWidth;
    n.height = on ? DisplayHeight(n.display, screen) : n.plainHeight;
    XResizeWindow(n.display, n.window, unsigned(n.width), unsigned(n.height));
    XSync(n.display, False);
    return;
  }
  n.ask(n.stateFull, 0, on);
}
void Window::resize(int w, int h) {
  auto& n = *native;
  fullscreen(false);
  if (n.wide)
    n.ask(n.stateWide, n.stateTall, false);
  XResizeWindow(n.display, n.window, unsigned(w), unsigned(h));
  XSync(n.display, False);
}
void Window::title(std::string_view text) {
  auto& n = *native;
  const std::string label(text);
  XStoreName(n.display, n.window, label.c_str());
  XChangeProperty(n.display, n.window, n.name, n.utf8, 8, PropModeReplace, reinterpret_cast<const unsigned char*>(label.data()),
                  int(label.size()));
}
bool Window::look(bool on) {
  auto& n = *native;
  if (n.touch < 0)
    return !on;
  if (n.captured == on || (on && !n.focus))
    return true;
  unsigned char bits[XIMaskLen(XI_LASTEVENT)]{};
  XIEventMask mask{XIAllMasterDevices, int(sizeof(bits)), bits};
  if (on) {
    n.fenced = false;
    ::Window above = 0, below = 0;
    int rootX = 0, rootY = 0, x = 0, y = 0;
    unsigned state = 0;
    XQueryPointer(n.display, n.window, &above, &below, &rootX, &rootY, &x, &y, &state);
    n.pointer = {float(x), float(y)};
    if (XGrabPointer(n.display, n.window, True, ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync,
                     n.window, n.blank, CurrentTime) != GrabSuccess)
      return true;  // another program holds it for a moment, so try again
    XISetMask(bits, XI_RawMotion);
  } else {
    XUngrabPointer(n.display, CurrentTime);
    if (n.focus)
      XWarpPointer(n.display, 0, n.window, 0, 0, 0, 0, int(n.pointer.x), int(n.pointer.z));
  }
  XISelectEvents(n.display, n.root, &mask, 1);
  XFlush(n.display);
  n.captured = on;
  return true;
}
std::optional<Point> Window::pointer() const {
  const auto& n = *native;
  ::Window above = 0, below = 0;
  int rootX = 0, rootY = 0, x = 0, y = 0;
  unsigned state = 0;
  if (n.captured || !n.focus || !XQueryPointer(n.display, n.window, &above, &below, &rootX, &rootY, &x, &y, &state) || x < 0 ||
      y < 0 || x >= n.width || y >= n.height)
    return {};
  return Point{float(x), float(y)};
}
void Window::confine(bool on) {
  auto& n = *native;
  on = on && n.focus && !n.captured;
  if (on == n.fenced || n.captured)
    return;
  if (!on)
    XUngrabPointer(n.display, CurrentTime);
  else if (XGrabPointer(n.display, n.window, True, ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync,
                        n.window, 0, CurrentTime) != GrabSuccess)
    return;  // another program holds it for a moment, so try again
  n.fenced = on;
}
std::string Window::clipboard() const {
  auto& n = *native;
  if (XGetSelectionOwner(n.display, n.clip) == n.window)
    return n.copied;
  XConvertSelection(n.display, n.clip, n.utf8, n.transfer, n.window, CurrentTime);
  XEvent e;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(250);
  while (!XCheckTypedWindowEvent(n.display, n.window, SelectionNotify, &e)) {
    if (std::chrono::steady_clock::now() > deadline)
      return {};
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  std::string text;
  if (e.xselection.property) {
    Atom type = 0;
    int format = 0;
    unsigned long count = 0, rest = 0;
    unsigned char* data = nullptr;
    if (XGetWindowProperty(n.display, n.window, n.transfer, 0, 4096, True, AnyPropertyType, &type, &format, &count, &rest, &data) == Success && data) {
      if (format == 8)
        text.assign(reinterpret_cast<const char*>(data), count);
      XFree(data);
    }
  }
  return text;
}
void Window::clipboard(std::string_view text) {
  auto& n = *native;
  n.copied = text;
  XSetSelectionOwner(n.display, n.clip, n.window, CurrentTime);
  XFlush(n.display);
}
void Window::whileHeld(std::function<void()>) {}  // X11 never holds a program
void Window::send(Signal event, int key, Point at) {
  auto& n = *native;
  XEvent e{};
  const auto place = [&](auto& part) {
    part.display = n.display;
    part.window = n.window;
    part.x = int(at.x);
    part.y = int(at.z);
    part.state = (key & Held::Left ? Button1Mask : 0) | (key & Held::Right ? Button3Mask : 0) | (key & Held::Middle ? Button2Mask : 0) |
                 (key & Held::Shift ? ShiftMask : 0) | (key & Held::Control ? ControlMask : 0);
  };
  const auto button = [&](int type, unsigned which) {
    e.type = type;
    place(e.xbutton);
    e.xbutton.button = which;
    n.dispatch(e);
  };
  const auto press = [&](int type, unsigned held) {
    // Find the key that this keyboard layout uses.
    int low = 0, high = 0;
    XDisplayKeycodes(n.display, &low, &high);
    e.type = type;
    e.xkey.display = n.display;
    e.xkey.window = n.window;
    e.xkey.state = held;
    for (int code = low; code <= high; ++code) {
      const int place_ = keyAt(unsigned(code)), named = keyOf(XkbKeycodeToKeysym(n.display, KeyCode(code), 0, 0));
      if ((place_ >= '0' && place_ <= '9' ? place_ : named ? named : place_) == key) {
        e.xkey.keycode = unsigned(code);
        return n.dispatch(e);
      }
    }
    // A key that this keyboard lacks.
    n.post(type == KeyPress ? held ? Signal::AltDown : Signal::KeyDown : held ? Signal::AltUp : Signal::KeyUp, key);
  };
  switch (event) {
    case Signal::KeyDown: return press(KeyPress, 0);
    case Signal::KeyUp: return press(KeyRelease, 0);
    case Signal::AltDown: return press(KeyPress, Mod1Mask);
    case Signal::AltUp: return press(KeyRelease, Mod1Mask);
    case Signal::Move:
      e.type = MotionNotify;
      place(e.xmotion);
      return n.dispatch(e);
    case Signal::Wheel: key > 0 ? button(ButtonPress, Button4) : button(ButtonPress, Button5); return;
    case Signal::LeftDown: return button(ButtonPress, Button1);
    case Signal::LeftUp: return button(ButtonRelease, Button1);
    case Signal::RightDown: return button(ButtonPress, Button3);
    case Signal::RightUp: return button(ButtonRelease, Button3);
    case Signal::MiddleDown: return button(ButtonPress, Button2);
    case Signal::MiddleUp: return button(ButtonRelease, Button2);
    case Signal::FocusLost:
      e.type = FocusOut;
      e.xfocus.window = n.window;
      return n.dispatch(e);
    case Signal::Text:
    case Signal::Look: return n.post(event, key, at);
  }
}
void pump() {
  if (!current)
    return;
  for (XEvent e; XPending(current->display);) {
    XNextEvent(current->display, &e);
    current->dispatch(e);
  }
}
}  // namespace battle
