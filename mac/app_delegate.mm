#import "app_delegate.h"

#import <QuartzCore/QuartzCore.h>

#include <algorithm>
#include <memory>
#include <set>

#import "overlay_view.h"
#import "window_source.h"
#include "snow_world.h"

namespace {
constexpr NSTimeInterval kIdlePoll = 0.2;        // window list poll while nothing moves
constexpr NSTimeInterval kFastPoll = 1.0 / 30.0; // while a window is being dragged
constexpr NSTimeInterval kFastFor = 1.0;         // stay fast this long after a change
// 30 fps: snow is slow, and every animated frame makes WindowServer
// recomposite (measured ~+13 % WindowServer CPU at 60 fps vs ~+8 % at 30).
constexpr NSTimeInterval kFrame = 1.0 / 30.0;
constexpr NSTimeInterval kDockPrefsEvery = 3.0;
}  // namespace

@implementation AppDelegate {
    std::unique_ptr<snow::SnowWorld> _world;
    NSMutableArray<NSWindow*>* _overlays;
    NSMutableArray<OverlayView*>* _views;
    NSStatusItem* _statusItem;

    NSTimer* _pollTimer;
    BOOL _fastPolling;
    CFTimeInterval _fastUntil;

    NSTimer* _frameTimer;
    CFTimeInterval _lastFrame;

    snow::DockPrefs _dockPrefs;
    CFTimeInterval _dockPrefsAt;

    id _globalMouse, _localMouse;
    NSPoint _lastMouse;  // CG coordinates

    // MACSNOW_DEBUG=1: one line per second on stderr about what woke us up.
    BOOL _debug;
    CFTimeInterval _statsAt;
    int _statPolls, _statMoves, _statFrames, _statMouse;
    std::set<uint32_t> _lastIds;
}

- (void)applicationDidFinishLaunching:(NSNotification*)note {
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    // Only the user starts MacSnow: no relaunch after a restart or re-login.
    [NSApp disableRelaunchOnLogin];
    _world = std::make_unique<snow::SnowWorld>(3000);
    _debug = getenv("MACSNOW_DEBUG") != nullptr;
    _overlays = [NSMutableArray array];
    _views = [NSMutableArray array];

    [self buildStatusItem];
    [self rebuildOverlays];
    [self refreshDockPrefs];

    NSPoint m = NSEvent.mouseLocation;
    _lastMouse = NSMakePoint(m.x, primaryScreenHeight() - m.y);
    __weak AppDelegate* weakSelf = self;
    _globalMouse = [NSEvent addGlobalMonitorForEventsMatchingMask:NSEventMaskMouseMoved
                                                          handler:^(NSEvent*) {
                                                              [weakSelf mouseMoved];
                                                          }];
    _localMouse = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskMouseMoved
                                                        handler:^NSEvent*(NSEvent* e) {
                                                            [weakSelf mouseMoved];
                                                            return e;
                                                        }];

    [NSNotificationCenter.defaultCenter addObserver:self
                                           selector:@selector(screensChanged:)
                                               name:NSApplicationDidChangeScreenParametersNotification
                                             object:nil];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self
                                                       selector:@selector(spaceChanged:)
                                                           name:NSWorkspaceActiveSpaceDidChangeNotification
                                                         object:nil];

    [self poll];
    [self schedulePoll:NO];
}

- (void)applicationWillTerminate:(NSNotification*)note {
    if (_globalMouse) [NSEvent removeMonitor:_globalMouse];
    if (_localMouse) [NSEvent removeMonitor:_localMouse];
}

#pragma mark - UI

- (void)buildStatusItem {
    _statusItem = [NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    _statusItem.button.title = @"❄";
    NSMenu* menu = [[NSMenu alloc] init];
    NSMenuItem* fresh = [menu addItemWithTitle:@"Fresh Snow" action:@selector(freshSnow:) keyEquivalent:@""];
    fresh.target = self;
    [menu addItem:NSMenuItem.separatorItem];
    NSMenuItem* quit = [menu addItemWithTitle:@"Quit MacSnow" action:@selector(terminate:) keyEquivalent:@"q"];
    quit.target = NSApp;
    _statusItem.menu = menu;
}

- (void)rebuildOverlays {
    for (NSWindow* w in _overlays) [w orderOut:nil];
    [_overlays removeAllObjects];
    [_views removeAllObjects];

    float worldBottom = 0;
    for (NSScreen* screen in NSScreen.screens) {
        const snow::Rect cg = cocoaToCG(screen.frame);
        worldBottom = std::max(worldBottom, cg.bottom());

        NSWindow* w = [[NSWindow alloc] initWithContentRect:screen.frame
                                                  styleMask:NSWindowStyleMaskBorderless
                                                    backing:NSBackingStoreBuffered
                                                      defer:NO];
        w.releasedWhenClosed = NO;
        w.opaque = NO;
        w.backgroundColor = NSColor.clearColor;
        w.hasShadow = NO;
        w.ignoresMouseEvents = YES;
        w.level = NSStatusWindowLevel;  // above the Dock, below menus and popups
        w.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces |
                               NSWindowCollectionBehaviorStationary |
                               NSWindowCollectionBehaviorIgnoresCycle;
        [w setFrame:screen.frame display:NO];

        OverlayView* v = [[OverlayView alloc] initWithScreenRect:cg
                                                           scale:screen.backingScaleFactor
                                                           world:_world.get()];
        w.contentView = v;
        [w orderFrontRegardless];
        [_overlays addObject:w];
        [_views addObject:v];
    }
    _world->setWorldBottom(worldBottom + 20);
    [self redrawCaps:snow::Rect{-1e6f, -1e6f, 2e6f, 2e6f}];
}

- (void)redrawCaps:(snow::Rect)r {
    for (OverlayView* v in _views) [v updateCapsChangedIn:r];
}

#pragma mark - Events

- (void)screensChanged:(NSNotification*)note {
    [self rebuildOverlays];
    [self refreshDockPrefs];
    [self poll];
}

- (void)spaceChanged:(NSNotification*)note {
    [self poll];
}

- (void)freshSnow:(id)sender {
    _world->clear();
    [self poll];
}

- (void)mouseMoved {
    NSPoint m = NSEvent.mouseLocation;
    NSPoint p = NSMakePoint(m.x, primaryScreenHeight() - m.y);
    const float dx = float(p.x - _lastMouse.x), dy = float(p.y - _lastMouse.y);
    _lastMouse = p;
    ++_statMouse;
    _world->onCursor(float(p.x), float(p.y), dx, dy);
    [self afterWorldChange];
}

#pragma mark - Polling

- (void)refreshDockPrefs {
    _dockPrefs = readDockPrefs();
    _dockPrefsAt = CACurrentMediaTime();
}

- (void)schedulePoll:(BOOL)fast {
    if (_pollTimer && _fastPolling == fast) return;
    [_pollTimer invalidate];
    _fastPolling = fast;
    const NSTimeInterval interval = fast ? kFastPoll : kIdlePoll;
    _pollTimer = [NSTimer scheduledTimerWithTimeInterval:interval
                                                  target:self
                                                selector:@selector(pollTick:)
                                                userInfo:nil
                                                 repeats:YES];
    _pollTimer.tolerance = interval * 0.25;  // let macOS coalesce wake-ups
}

- (void)pollTick:(NSTimer*)t {
    [self poll];
}

- (void)poll {
    const CFTimeInterval now = CACurrentMediaTime();
    if (now - _dockPrefsAt > kDockPrefsEvery) [self refreshDockPrefs];

    std::vector<snow::WindowInfo> windows = currentWindows();
    // MACSNOW_BENCH=1: a fake 900-pt window that appears for 2 s and vanishes
    // for 2 s, so the snow falls on a fixed schedule for measurements.
    static const bool bench = getenv("MACSNOW_BENCH") != nullptr;
    if (bench && fmod(now, 4.0) < 2.0 && NSScreen.screens.count) {
        const snow::Rect s = cocoaToCG(NSScreen.screens[0].frame);
        windows.insert(windows.begin(),
                       snow::WindowInfo{0xFFFFFFFEu, {s.x + (s.w - 900) / 2, s.y + 200, 900, 400}});
    }
    bool moved = _world->syncWindows(windows);
    moved |= _world->setDock(dockRect(_dockPrefs));
    if (moved) _fastUntil = now + kFastFor;  // follow a dragged window closely
    if (_debug) [self debugPoll:windows moved:moved now:now];
    [self afterWorldChange];
    [self schedulePoll:now < _fastUntil];
}

// Pushes pending cap changes to the screen and starts animation if needed.
- (void)afterWorldChange {
    if (auto r = _world->takeDirtyRect()) [self redrawCaps:*r];
    if (_world->isActive()) [self startFrames];
}

- (void)debugPoll:(const std::vector<snow::WindowInfo>&)windows moved:(bool)moved now:(CFTimeInterval)now {
    ++_statPolls;
    if (moved) ++_statMoves;
    std::set<uint32_t> ids;
    for (const auto& w : windows) ids.insert(w.id);
    for (uint32_t id : ids)
        if (!_lastIds.count(id)) fprintf(stderr, "  + window %u\n", id);
    for (uint32_t id : _lastIds)
        if (!ids.count(id)) fprintf(stderr, "  - window %u\n", id);
    _lastIds = std::move(ids);
    if (now - _statsAt < 1.0) return;
    fprintf(stderr, "polls=%d moved=%d mouse=%d frames=%d flakes=%zu caps=%zu\n", _statPolls,
            _statMoves, _statMouse, _statFrames, _world->flakes().size(), _world->capCount());
    _statsAt = now;
    _statPolls = _statMoves = _statFrames = _statMouse = 0;
}

#pragma mark - Animation

- (void)startFrames {
    if (_frameTimer) return;
    _lastFrame = CACurrentMediaTime();
    _frameTimer = [NSTimer timerWithTimeInterval:kFrame
                                          target:self
                                        selector:@selector(frame:)
                                        userInfo:nil
                                         repeats:YES];
    _frameTimer.tolerance = 0.002;
    [NSRunLoop.currentRunLoop addTimer:_frameTimer forMode:NSRunLoopCommonModes];
}

- (void)stopFrames {
    [_frameTimer invalidate];
    _frameTimer = nil;
}

- (void)frame:(NSTimer*)timer {
    const CFTimeInterval now = CACurrentMediaTime();
    const float dt = float(std::min(now - _lastFrame, 1.0 / 20.0));
    _lastFrame = now;

    const bool moving = _world->step(dt);
    ++_statFrames;
    for (OverlayView* v in _views) [v updateFlakes];
    if (auto r = _world->takeDirtyRect()) [self redrawCaps:*r];

    if (!moving) [self stopFrames];
}

@end
