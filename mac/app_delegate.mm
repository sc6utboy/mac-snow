#import "app_delegate.h"

#import <QuartzCore/QuartzCore.h>

#include <algorithm>
#include <memory>
#include <set>

#import "overlay_view.h"
#import "spaces.h"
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
constexpr NSTimeInterval kQuietAfterSpace = 1.0;  // no avalanche after a Space switch
}  // namespace

@implementation AppDelegate {
    std::unique_ptr<snow::SnowWorld> _world;
    NSMutableArray<NSWindow*>* _overlays;    // above the windows: caps and clumps
    NSMutableArray<NSWindow*>* _skyWindows;  // behind the windows: snowfall
    BOOL _snowfall;
    BOOL _trees;
    BOOL _garland;
    NSMutableArray<OverlayView*>* _views;
    NSStatusItem* _statusItem;
    NSMenuItem* _accessItem;

    std::vector<uint64_t> _spaceIds;  // current Space of each screen
    CFTimeInterval _quietUntil;
    std::vector<snow::Rect> _hidden;  // screens covered by fullscreen
    BOOL _dockExact;
    std::optional<snow::Rect> _dockRest;  // the Dock without magnification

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
    std::optional<snow::Rect> _lastDock;
}

- (void)applicationDidFinishLaunching:(NSNotification*)note {
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    // Only the user starts MacSnow: no relaunch after a restart or re-login.
    [NSApp disableRelaunchOnLogin];
    _world = std::make_unique<snow::SnowWorld>(3000);
    _debug = getenv("MACSNOW_DEBUG") != nullptr;
    _overlays = [NSMutableArray array];
    _skyWindows = [NSMutableArray array];
    [NSUserDefaults.standardUserDefaults registerDefaults:@{
        @"snowfall" : @YES,
        @"trees" : @YES,
        @"garland" : @YES
    }];
    _snowfall = [NSUserDefaults.standardUserDefaults boolForKey:@"snowfall"];
    _trees = [NSUserDefaults.standardUserDefaults boolForKey:@"trees"];
    _garland = [NSUserDefaults.standardUserDefaults boolForKey:@"garland"];
    _views = [NSMutableArray array];

    [self buildStatusItem];
    [self rebuildOverlays];
    [self refreshDockPrefs];
    [self askForAccessibilityOnce];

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
    // A system symbol: bigger than the "❄" letter, and it follows the menu bar's colour.
    NSImage* icon = [NSImage imageWithSystemSymbolName:@"snowflake" accessibilityDescription:@"MacSnow"];
    _statusItem.button.image = [icon imageWithSymbolConfiguration:
        [NSImageSymbolConfiguration configurationWithPointSize:18 weight:NSFontWeightMedium]];
    NSMenu* menu = [[NSMenu alloc] init];
    NSMenuItem* fresh = [menu addItemWithTitle:@"Fresh Snow" action:@selector(freshSnow:) keyEquivalent:@""];
    fresh.target = self;
    NSMenuItem* snowfall = [menu addItemWithTitle:@"Snowfall" action:@selector(toggleSnowfall:) keyEquivalent:@""];
    snowfall.target = self;
    snowfall.state = _snowfall ? NSControlStateValueOn : NSControlStateValueOff;
    NSMenuItem* trees = [menu addItemWithTitle:@"Trees" action:@selector(toggleTrees:) keyEquivalent:@""];
    trees.target = self;
    trees.state = _trees ? NSControlStateValueOn : NSControlStateValueOff;
    NSMenuItem* garland = [menu addItemWithTitle:@"Garland" action:@selector(toggleGarland:) keyEquivalent:@""];
    garland.target = self;
    garland.state = _garland ? NSControlStateValueOn : NSControlStateValueOff;
    _accessItem = [menu addItemWithTitle:@"" action:@selector(enableExactDock:) keyEquivalent:@""];
    _accessItem.target = self;
    menu.autoenablesItems = NO;
    menu.delegate = self;
    [self menuNeedsUpdate:menu];
    [menu addItem:NSMenuItem.separatorItem];
    NSMenuItem* quit = [menu addItemWithTitle:@"Quit MacSnow" action:@selector(terminate:) keyEquivalent:@"q"];
    quit.target = NSApp;
    _statusItem.menu = menu;
}

- (void)menuNeedsUpdate:(NSMenu*)menu {
    const BOOL trusted = accessibilityTrusted();
    _accessItem.title = trusted ? @"Exact Dock Size: On" : @"Enable Exact Dock Size…";
    _accessItem.enabled = !trusted;
}

- (void)enableExactDock:(id)sender {
    requestAccessibility();
}

- (void)askForAccessibilityOnce {
    NSString* const asked = @"askedForAccessibility";
    if (accessibilityTrusted() || [NSUserDefaults.standardUserDefaults boolForKey:asked]) return;
    [NSUserDefaults.standardUserDefaults setBool:YES forKey:asked];
    requestAccessibility();
}

// A transparent click-through window over one screen, at the given level.
- (NSWindow*)overlayOn:(NSScreen*)screen level:(NSInteger)level sky:(BOOL)sky {
    NSWindow* w = [[NSWindow alloc] initWithContentRect:screen.frame
                                              styleMask:NSWindowStyleMaskBorderless
                                                backing:NSBackingStoreBuffered
                                                  defer:NO];
    w.releasedWhenClosed = NO;
    w.opaque = NO;
    w.backgroundColor = NSColor.clearColor;
    w.hasShadow = NO;
    w.ignoresMouseEvents = YES;
    w.level = level;
    w.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces |
                           NSWindowCollectionBehaviorStationary |
                           NSWindowCollectionBehaviorIgnoresCycle;
    [w setFrame:screen.frame display:NO];

    OverlayView* v = [[OverlayView alloc] initWithScreenRect:cocoaToCG(screen.frame)
                                                       scale:screen.backingScaleFactor
                                                       world:_world.get()
                                                         sky:sky];
    w.contentView = v;
    [w orderFrontRegardless];
    [_views addObject:v];
    return w;
}

- (void)rebuildOverlays {
    for (NSWindow* w in _overlays) [w orderOut:nil];
    for (NSWindow* w in _skyWindows) [w orderOut:nil];
    [_overlays removeAllObjects];
    [_skyWindows removeAllObjects];
    [_views removeAllObjects];

    float worldBottom = 0;
    std::vector<snow::Rect> workAreas;
    for (NSScreen* screen in NSScreen.screens) {
        worldBottom = std::max(worldBottom, cocoaToCG(screen.frame).bottom());
        workAreas.push_back(cocoaToCG(screen.visibleFrame));
        // Snowfall sits just above the desktop icons, under every window.
        [_skyWindows addObject:[self overlayOn:screen
                                         level:CGWindowLevelForKey(kCGDesktopIconWindowLevelKey) + 1
                                           sky:YES]];
        // Snow caps: above the Dock, below menus and popups.
        [_overlays addObject:[self overlayOn:screen level:NSStatusWindowLevel sky:NO]];
    }
    _world->setWorldBottom(worldBottom + 20);
    _world->setWorkAreas(workAreas);
    [self redrawCaps:snow::Rect{-1e6f, -1e6f, 2e6f, 2e6f}];
}

// Snow falls on every screen that is not hidden by a fullscreen app.
- (void)updateSnowfall {
    std::vector<snow::Rect> sky;
    if (_snowfall) {
        for (NSScreen* screen in NSScreen.screens) {
            const snow::Rect r = cocoaToCG(screen.frame);
            bool covered = false;
            for (const snow::Rect& h : _hidden) covered |= h.contains(r.x + r.w / 2, r.y + r.h / 2);
            if (!covered) sky.push_back(r);
        }
    }
    _world->setSnowfall(sky);
}

- (void)redrawCaps:(snow::Rect)r {
    for (OverlayView* v in _views) [v updateCapsChangedIn:r];
}

#pragma mark - Events

- (void)screensChanged:(NSNotification*)note {
    [self rebuildOverlays];
    [self refreshDockPrefs];
    [self askForAccessibilityOnce];
    [self poll];
}

- (void)spaceChanged:(NSNotification*)note {
    [self poll];
}

- (void)toggleSnowfall:(NSMenuItem*)item {
    _snowfall = !_snowfall;
    item.state = _snowfall ? NSControlStateValueOn : NSControlStateValueOff;
    [NSUserDefaults.standardUserDefaults setBool:_snowfall forKey:@"snowfall"];
    [self poll];
}

- (void)toggleTrees:(NSMenuItem*)item {
    _trees = !_trees;
    item.state = _trees ? NSControlStateValueOn : NSControlStateValueOff;
    [NSUserDefaults.standardUserDefaults setBool:_trees forKey:@"trees"];
    [self poll];
}

- (void)toggleGarland:(NSMenuItem*)item {
    _garland = !_garland;
    item.state = _garland ? NSControlStateValueOn : NSControlStateValueOff;
    [NSUserDefaults.standardUserDefaults setBool:_garland forKey:@"garland"];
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
    for (const snow::Rect& r : _hidden)
        if (r.contains(float(p.x), float(p.y))) return;  // no snow shown there
    // The snow follows a magnified Dock at once, without waiting for the poll.
    if (_dockRest) _world->setDock([self shownDock]);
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
    const snow::SyncOptions options = [self syncOptionsFor:windows now:now];
    bool moved = false;
    // With every screen covered there is nothing to show, and windows sliding
    // through the transition animation must not disturb the resting snow.
    if (options.frozen.size() < NSScreen.screens.count) {
        moved = _world->syncWindows(windows, options);
        moved |= [self syncDock];
    }
    if (moved) _fastUntil = now + kFastFor;  // follow a dragged window closely
    if (_debug) [self debugPoll:windows moved:moved now:now];
    [self updateSnowfall];
    for (OverlayView* v in _views) {
        [v updateScenery:_dockRest shown:_trees];
        [v updateGarlandShown:_garland];
    }
    [self afterWorldChange];
    [self schedulePoll:now < _fastUntil];
}

// Finds screens covered by fullscreen (hiding their overlay and freezing
// their snow) and notices Space switches (no avalanche for those).
- (snow::SyncOptions)syncOptionsFor:(const std::vector<snow::WindowInfo>&)windows
                                now:(CFTimeInterval)now {
    snow::SyncOptions options;
    const std::vector<ScreenState> screens = screenStates();
    std::vector<uint64_t> ids;
    for (size_t i = 0; i < screens.size(); ++i) {
        const ScreenState& s = screens[i];
        ids.push_back(s.spaceId);
        bool covered = s.fullscreenSpace;
        for (const snow::WindowInfo& w : windows) covered |= snow::coversScreen(w.bounds, s.rect);
        if (covered) options.frozen.push_back(s.rect);
        if (i >= _overlays.count) continue;
        NSWindow* overlay = _overlays[i];
        if (covered && overlay.visible) [overlay orderOut:nil];
        if (!covered && !overlay.visible) [overlay orderFrontRegardless];
    }
    if (!_spaceIds.empty() && ids != _spaceIds) _quietUntil = now + kQuietAfterSpace;
    _spaceIds = ids;
    options.silent = now < _quietUntil;
    _hidden = options.frozen;
    return options;
}

- (bool)syncDock {
    bool exact = false;
    const std::optional<snow::Rect> dock = dockRect(_dockPrefs, &exact);
    _dockExact = exact;
    // With a screen in fullscreen the Dock may be reported hidden or sit on that
    // screen: keep its snow as it is until fullscreen ends.
    if (!_hidden.empty()) {
        if (!dock) return false;
        for (const snow::Rect& r : _hidden)
            if (r.contains(dock->x + dock->w / 2, dock->y + dock->h / 2)) return false;
    }
    _dockRest = dock;
    if (_debug) _lastDock = dock;
    return _world->setDock([self shownDock]);
}

// The Dock rect the snow should lie on right now. A size read through
// Accessibility is used as it is; the estimate is widened under the cursor.
- (std::optional<snow::Rect>)shownDock {
    if (!_dockRest || _dockExact) return _dockRest;
    return snow::magnifiedDock(*_dockRest, _dockPrefs, float(_lastMouse.x), float(_lastMouse.y));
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
    fprintf(stderr, "  hidden screens=%zu exact dock=%d", _hidden.size(), int(_dockExact));
    if (_lastDock)
        fprintf(stderr, " dock x=%.1f y=%.1f w=%.1f h=%.1f", _lastDock->x, _lastDock->y,
                _lastDock->w, _lastDock->h);
    fprintf(stderr, "\n");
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
    // Caps that snow lands on are redrawn by the poll, a few times a second:
    // redrawing them on every frame would cost much more and look the same.

    if (!moving) [self stopFrames];
}

@end
