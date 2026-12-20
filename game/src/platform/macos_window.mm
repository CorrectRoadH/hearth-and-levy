#include "rts/app.hpp"

#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <mach-o/dyld.h>
#include <unistd.h>
#include <array>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

std::array<bool, 256> g_keyDown{};

// Map macOS hardware keyCode (HIToolbox virtual key codes) to platform-neutral Key codes.
int macKeyCodeToKey(unsigned short code) {
  using namespace battle;
  switch (code) {
    case 0x00: return 'A';
    case 0x0B: return 'B';
    case 0x08: return 'C';
    case 0x02: return 'D';
    case 0x0E: return 'E';
    case 0x03: return 'F';
    case 0x05: return 'G';
    case 0x04: return 'H';
    case 0x22: return 'I';
    case 0x26: return 'J';
    case 0x28: return 'K';
    case 0x25: return 'L';
    case 0x2E: return 'M';
    case 0x2D: return 'N';
    case 0x1F: return 'O';
    case 0x23: return 'P';
    case 0x0C: return 'Q';
    case 0x0F: return 'R';
    case 0x01: return 'S';
    case 0x11: return 'T';
    case 0x20: return 'U';
    case 0x09: return 'V';
    case 0x0D: return 'W';
    case 0x07: return 'X';
    case 0x10: return 'Y';
    case 0x06: return 'Z';
    case 0x1D: return '0';
    case 0x12: return '1';
    case 0x13: return '2';
    case 0x14: return '3';
    case 0x15: return '4';
    case 0x17: return '5';
    case 0x16: return '6';
    case 0x1A: return '7';
    case 0x1C: return '8';
    case 0x19: return '9';
    case 0x52: return KeyNumpad0;
    case 0x45: return KeyAdd;
    case 0x4E: return KeySubtract;
    case 0x18: return KeyPlus;
    case 0x1B: return KeyMinus;
    case 0x33: return KeyBack;
    case 0x30: return KeyTab;
    case 0x24:
    case 0x4C: return KeyReturn;
    case 0x35: return KeyEscape;
    case 0x31: return KeySpace;
    case 0x73: return KeyHome;
    case 0x7B: return KeyLeft;
    case 0x7E: return KeyUp;
    case 0x7C: return KeyRight;
    case 0x7D: return KeyDown;
    case 0x7A: return KeyF1;
    case 0x78: return KeyF2;
    case 0x63: return KeyF3;
    case 0x76: return KeyF4;
    case 0x60: return KeyF5;
    case 0x61: return KeyF6;
    case 0x67: return KeyF11;
    case 0x38:
    case 0x3C: return KeyShift;
    case 0x3B:
    case 0x3E: return KeyControl;
    default: return KeyNone;
  }
}

int mouseModMask(NSEventModifierFlags flags) {
  int m = 0;
  if (flags & NSEventModifierFlagShift) m |= battle::Mod::Shift;
  if (flags & (NSEventModifierFlagControl | NSEventModifierFlagCommand)) m |= battle::Mod::Control;
  return m;
}

}  // namespace

@interface HLMetalView : NSView
@property(nonatomic, assign) BOOL relativeMouse;
@end

@implementation HLMetalView

+ (Class)layerClass {
  return [CAMetalLayer class];
}

- (CALayer*)makeBackingLayer {
  CAMetalLayer* layer = [CAMetalLayer layer];
  layer.device = MTLCreateSystemDefaultDevice();
  layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
  layer.contentsScale = 1.0;
  return layer;
}

- (instancetype)initWithFrame:(NSRect)frameRect {
  self = [super initWithFrame:frameRect];
  if (self) {
    self.wantsLayer = YES;
    self.layerContentsRedrawPolicy = NSViewLayerContentsRedrawDuringViewResize;
  }
  return self;
}

- (BOOL)wantsUpdateLayer { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent*)event { (void)event; return YES; }

- (void)setFrameSize:(NSSize)newSize {
  [super setFrameSize:newSize];
  CAMetalLayer* layer = (CAMetalLayer*)self.layer;
  if (layer) {
    CGFloat scale = layer.contentsScale > 0 ? layer.contentsScale : 1.0;
    layer.drawableSize = CGSizeMake(std::max(1.0, std::round(newSize.width * scale)),
                                    std::max(1.0, std::round(newSize.height * scale)));
  }
}

- (battle::Point)mousePointFromEvent:(NSEvent*)event {
  NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
  NSRect b = self.bounds;
  CGFloat scale = self.layer.contentsScale > 0 ? self.layer.contentsScale : 1.0;
  return {float(p.x * scale), float((b.size.height - p.y) * scale)};
}

- (void)mouseDown:(NSEvent*)event {
  int flags = mouseModMask(event.modifierFlags) | battle::Mod::LeftButton;
  battle::events.push_back({battle::InputEvent::LeftDown, flags, [self mousePointFromEvent:event]});
}

- (void)mouseUp:(NSEvent*)event {
  battle::events.push_back({battle::InputEvent::LeftUp, mouseModMask(event.modifierFlags), [self mousePointFromEvent:event]});
}

- (void)rightMouseDown:(NSEvent*)event {
  battle::events.push_back({battle::InputEvent::RightDown, mouseModMask(event.modifierFlags), [self mousePointFromEvent:event]});
}

- (void)rightMouseUp:(NSEvent*)event {
  battle::events.push_back({battle::InputEvent::RightUp, mouseModMask(event.modifierFlags), [self mousePointFromEvent:event]});
}

- (void)otherMouseDown:(NSEvent*)event {
  if (event.buttonNumber == 2) {
    battle::events.push_back({battle::InputEvent::MiddleDown, mouseModMask(event.modifierFlags), [self mousePointFromEvent:event]});
  }
}

- (void)otherMouseUp:(NSEvent*)event {
  if (event.buttonNumber == 2) {
    battle::events.push_back({battle::InputEvent::MiddleUp, mouseModMask(event.modifierFlags), [self mousePointFromEvent:event]});
  }
}

- (void)pushMouseMove:(NSEvent*)event withLeft:(BOOL)leftDown {
  if (self.relativeMouse) {
    CGFloat dx = event.deltaX;
    CGFloat dy = event.deltaY;
    if (dx != 0 || dy != 0) {
      battle::events.push_back({battle::InputEvent::RawMouse, 0, {float(dx), float(dy)}});
    }
    return;
  }
  int flags = mouseModMask(event.modifierFlags) | (leftDown ? battle::Mod::LeftButton : 0);
  battle::events.push_back({battle::InputEvent::MouseMove, flags, [self mousePointFromEvent:event]});
}

- (void)mouseMoved:(NSEvent*)event { [self pushMouseMove:event withLeft:NO]; }
- (void)mouseDragged:(NSEvent*)event { [self pushMouseMove:event withLeft:YES]; }
- (void)rightMouseDragged:(NSEvent*)event { [self pushMouseMove:event withLeft:NO]; }
- (void)otherMouseDragged:(NSEvent*)event { [self pushMouseMove:event withLeft:NO]; }

- (void)scrollWheel:(NSEvent*)event {
  CGFloat dy = event.scrollingDeltaY;
  if (dy == 0) return;
  int delta = event.hasPreciseScrollingDeltas ? int(std::round(dy * 4.0)) : int(std::round(dy * battle::WheelNotch));
  if (delta == 0) delta = dy > 0 ? 15 : -15;
  battle::events.push_back({battle::InputEvent::Wheel, delta, [self mousePointFromEvent:event]});
}

- (void)keyDown:(NSEvent*)event {
  using namespace battle;
  int key = macKeyCodeToKey(event.keyCode);
  NSEventModifierFlags mods = event.modifierFlags;
  if ((mods & NSEventModifierFlagCommand) && key == 'Q') {
    battle::open = false;
    return;
  }
  if ((mods & NSEventModifierFlagOption) && key >= '1' && key <= '4') {
    if (!event.isARepeat) battle::events.push_back({InputEvent::AltKeyDown, key, {}});
    return;
  }
  if (key && !event.isARepeat) {
    if (key < int(g_keyDown.size())) g_keyDown[key] = true;
    battle::events.push_back({InputEvent::KeyDown, key, {}});
  }
  if (key == KeyBack || key == KeyReturn) {
    battle::events.push_back({InputEvent::Char, key, {}});
    return;
  }
  NSString* chars = event.characters;
  if (chars.length > 0 && !(mods & (NSEventModifierFlagCommand | NSEventModifierFlagControl))) {
    unichar ch = [chars characterAtIndex:0];
    if (ch >= 32 && ch < 127) {
      battle::events.push_back({InputEvent::Char, int(ch), {}});
    }
  }
}

- (void)keyUp:(NSEvent*)event {
  int key = macKeyCodeToKey(event.keyCode);
  if (key) {
    if (key < int(g_keyDown.size())) g_keyDown[key] = false;
    battle::events.push_back({battle::InputEvent::KeyUp, key, {}});
  }
}

- (void)flagsChanged:(NSEvent*)event {
  using namespace battle;
  NSEventModifierFlags mods = event.modifierFlags;
  bool shift = (mods & NSEventModifierFlagShift) != 0;
  bool ctrl = (mods & (NSEventModifierFlagControl | NSEventModifierFlagCommand)) != 0;
  if (shift != g_keyDown[KeyShift]) {
    g_keyDown[KeyShift] = shift;
    battle::events.push_back({shift ? InputEvent::KeyDown : InputEvent::KeyUp, KeyShift, {}});
  }
  if (ctrl != g_keyDown[KeyControl]) {
    g_keyDown[KeyControl] = ctrl;
    battle::events.push_back({ctrl ? InputEvent::KeyDown : InputEvent::KeyUp, KeyControl, {}});
  }
}

@end

@interface HLWindowDelegate : NSObject <NSWindowDelegate>
@property(nonatomic, assign) HLMetalView* view;
@end

@implementation HLWindowDelegate

- (BOOL)windowShouldClose:(NSWindow*)sender {
  (void)sender;
  battle::open = false;
  return YES;
}

- (void)windowDidResignKey:(NSNotification*)notification {
  (void)notification;
  g_keyDown.fill(false);
  if (self.view.relativeMouse) {
    self.view.relativeMouse = NO;
    CGAssociateMouseAndMouseCursorPosition(true);
    [NSCursor unhide];
  }
  battle::events.push_back({battle::InputEvent::FocusLost, 0, {}});
}

@end

namespace battle {

struct Window {
  NSWindow* nsWindow = nil;
  HLMetalView* view = nil;
  HLWindowDelegate* delegate = nil;
  bool smoke = false;
  bool fullscreen = false;
};

namespace {
void ensureApp(bool smoke) {
  static bool initialized = false;
  if (initialized) return;
  initialized = true;
  @autoreleasepool {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:smoke ? NSApplicationActivationPolicyAccessory : NSApplicationActivationPolicyRegular];
    if (!smoke) {
      NSMenu* menuBar = [[NSMenu alloc] init];
      NSMenuItem* appMenuItem = [[NSMenuItem alloc] init];
      [menuBar addItem:appMenuItem];
      NSMenu* appMenu = [[NSMenu alloc] init];
      NSMenuItem* quitItem = [[NSMenuItem alloc] initWithTitle:@"Quit Hearth & Levy"
                                                        action:@selector(terminate:)
                                                 keyEquivalent:@"q"];
      [appMenu addItem:quitItem];
      [appMenuItem setSubmenu:appMenu];
      [NSApp setMainMenu:menuBar];
    }
    [NSApp finishLaunching];
  }
}
}  // namespace

std::vector<Input> events;
bool open = true;

Window* windowFor(Screen& s, bool smoke) {
  @autoreleasepool {
    ensureApp(smoke);
    if (!smoke) {
      NSScreen* mainScreen = [NSScreen mainScreen];
      if (mainScreen) {
        NSRect visible = mainScreen.visibleFrame;
        s.w = std::min(s.w, std::max(640, int(visible.size.width) - 40));
        s.h = std::min(s.h, std::max(360, int(visible.size.height) - 60));
      }
    }
    NSRect frame = NSMakeRect(0, 0, s.w, s.h);
    NSWindowStyleMask style = smoke
        ? NSWindowStyleMaskBorderless
        : (NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable |
           NSWindowStyleMaskResizable);
    NSWindow* nsWindow = [[NSWindow alloc] initWithContentRect:frame
                                                     styleMask:style
                                                       backing:NSBackingStoreBuffered
                                                         defer:NO];
    if (!nsWindow) throw std::runtime_error("Window creation failed");
    [nsWindow setTitle:@"Hearth & Levy  |  Preparing the battlefield"];
    [nsWindow setAcceptsMouseMovedEvents:YES];
    [nsWindow setCollectionBehavior:NSWindowCollectionBehaviorFullScreenPrimary];

    HLMetalView* view = [[HLMetalView alloc] initWithFrame:frame];
    CAMetalLayer* layer = (CAMetalLayer*)view.layer;
    layer.contentsScale = 1.0;
    layer.drawableSize = CGSizeMake(s.w, s.h);
    [nsWindow setContentView:view];
    [nsWindow makeFirstResponder:view];

    HLWindowDelegate* delegate = [[HLWindowDelegate alloc] init];
    delegate.view = view;
    [nsWindow setDelegate:delegate];

    if (!smoke) {
      [nsWindow center];
      [nsWindow makeKeyAndOrderFront:nil];
      [NSApp activateIgnoringOtherApps:YES];
    } else {
      [nsWindow setAlphaValue:0.0];
      [nsWindow orderBack:nil];
    }

    return new Window{nsWindow, view, delegate, smoke, false};
  }
}

void pump() {
  @autoreleasepool {
    for (;;) {
      NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                          untilDate:[NSDate distantPast]
                                             inMode:NSDefaultRunLoopMode
                                            dequeue:YES];
      if (!event) break;
      [NSApp sendEvent:event];
    }
    [NSApp updateWindows];
  }
}

namespace platform {

void* nativeVulkanSurface(Window* window) {
  return window ? (__bridge void*)window->view.layer : nullptr;
}

void setWindowTitle(Window* window, const char* title) {
  if (!window || !title) return;
  @autoreleasepool {
    [window->nsWindow setTitle:[NSString stringWithUTF8String:title]];
  }
}

bool windowClientSize(Window* window, int& outW, int& outH) {
  if (!window) return false;
  @autoreleasepool {
    NSRect b = window->view.bounds;
    CGFloat scale = window->view.layer.contentsScale > 0 ? window->view.layer.contentsScale : 1.0;
    outW = int(std::round(b.size.width * scale));
    outH = int(std::round(b.size.height * scale));
    return outW > 0 && outH > 0;
  }
}

bool windowMinimized(Window* window) {
  if (!window) return false;
  @autoreleasepool {
    return window->nsWindow.isMiniaturized;
  }
}

bool windowForeground(Window* window) {
  if (!window) return false;
  @autoreleasepool {
    return window->smoke || window->nsWindow.isKeyWindow;
  }
}

bool keyDown(int key) {
  return key >= 0 && key < int(g_keyDown.size()) && g_keyDown[key];
}

void setWindowFullscreen(Window* window, bool fullscreen) {
  if (!window) return;
  @autoreleasepool {
    bool isFull = (window->nsWindow.styleMask & NSWindowStyleMaskFullScreen) != 0;
    if (isFull != fullscreen) [window->nsWindow toggleFullScreen:nil];
    window->fullscreen = fullscreen;
  }
}

void resizeWindow(Window* window, int width, int height) {
  if (!window) return;
  @autoreleasepool {
    [window->nsWindow setContentSize:NSMakeSize(width, height)];
    CAMetalLayer* layer = (CAMetalLayer*)window->view.layer;
    CGFloat scale = layer.contentsScale > 0 ? layer.contentsScale : 1.0;
    layer.drawableSize = CGSizeMake(std::max(1.0, std::round(width * scale)),
                                    std::max(1.0, std::round(height * scale)));
  }
}

void postInput(Window* window, Input input) {
  (void)window;
  if (input.event == InputEvent::KeyDown && input.value >= 0 && input.value < int(g_keyDown.size()))
    g_keyDown[input.value] = true;
  if (input.event == InputEvent::KeyUp && input.value >= 0 && input.value < int(g_keyDown.size()))
    g_keyDown[input.value] = false;
  if (input.event == InputEvent::FocusLost) g_keyDown.fill(false);
  battle::events.push_back(input);
}

bool setRelativeMouse(Window* window, bool enabled) {
  if (!window) return false;
  @autoreleasepool {
    if (enabled && !window->nsWindow.isKeyWindow && !window->smoke) return false;
    if (window->view.relativeMouse == (enabled ? YES : NO)) return true;
    window->view.relativeMouse = enabled ? YES : NO;
    if (enabled) {
      CGAssociateMouseAndMouseCursorPosition(false);
      [NSCursor hide];
    } else {
      CGAssociateMouseAndMouseCursorPosition(true);
      [NSCursor unhide];
    }
    return true;
  }
}

void sleepMs(int ms) {
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

std::filesystem::path executableDir() {
  uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  std::string buf(size, '\0');
  if (_NSGetExecutablePath(buf.data(), &size) != 0) return std::filesystem::current_path();
  return std::filesystem::weakly_canonical(std::filesystem::path(buf.c_str())).parent_path();
}

std::filesystem::path userDataDir() {
  @autoreleasepool {
    NSArray<NSURL*>* urls = [[NSFileManager defaultManager] URLsForDirectory:NSApplicationSupportDirectory
                                                                   inDomains:NSUserDomainMask];
    if (urls.count > 0 && urls.firstObject.path) return std::filesystem::path(urls.firstObject.path.UTF8String);
  }
  if (const char* home = std::getenv("HOME")) return std::filesystem::path(home) / "Library" / "Application Support";
  return {};
}

std::string systemLocale() {
  @autoreleasepool {
    NSArray<NSString*>* langs = [NSLocale preferredLanguages];
    if (langs.count > 0 && langs.firstObject.UTF8String) return std::string(langs.firstObject.UTF8String);
  }
  if (const char* lang = std::getenv("LANG"); lang && *lang) return std::string(lang);
  return "en";
}

uint64_t processId() { return uint64_t(getpid()); }

uint64_t tickCountMs() {
  using namespace std::chrono;
  return uint64_t(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

void setStdoutBinary() {}

}  // namespace platform
}  // namespace battle
