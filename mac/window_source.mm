#import "window_source.h"

#include <unistd.h>

CGFloat primaryScreenHeight() {
    NSArray<NSScreen*>* screens = NSScreen.screens;
    return screens.count ? screens[0].frame.size.height : 0;
}

snow::Rect cocoaToCG(NSRect r) {
    const CGFloat h = primaryScreenHeight();
    return snow::Rect{float(r.origin.x), float(h - NSMaxY(r)), float(r.size.width),
                float(r.size.height)};
}

NSPoint cgToCocoaPoint(float x, float y) {
    return NSMakePoint(x, primaryScreenHeight() - y);
}

std::vector<snow::WindowInfo> currentWindows() {
    std::vector<snow::WindowInfo> out;
    CFArrayRef list = CGWindowListCopyWindowInfo(
        kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
    if (!list) return out;

    const pid_t self = getpid();
    NSArray* windows = (__bridge NSArray*)list;
    out.reserve(windows.count);
    for (NSDictionary* w in windows) {
        if ([w[(id)kCGWindowLayer] intValue] != 0) continue;
        if ([w[(id)kCGWindowOwnerPID] intValue] == self) continue;
        if ([w[(id)kCGWindowAlpha] doubleValue] < 0.01) continue;

        CGRect b;
        if (!CGRectMakeWithDictionaryRepresentation(
                (__bridge CFDictionaryRef)w[(id)kCGWindowBounds], &b))
            continue;
        if (b.size.width < 20 || b.size.height < 30) continue;

        out.push_back({[w[(id)kCGWindowNumber] unsignedIntValue],
                       snow::Rect{float(b.origin.x), float(b.origin.y), float(b.size.width),
                            float(b.size.height)}});
    }
    CFRelease(list);
    return out;
}

static id dockValue(NSString* key) {
    return CFBridgingRelease(
        CFPreferencesCopyAppValue((__bridge CFStringRef)key, CFSTR("com.apple.dock")));
}

snow::DockPrefs readDockPrefs() {
    CFPreferencesAppSynchronize(CFSTR("com.apple.dock"));
    snow::DockPrefs p;
    id tile = dockValue(@"tilesize");
    if ([tile isKindOfClass:NSNumber.class]) p.tileSize = [tile floatValue];
    id apps = dockValue(@"persistent-apps");
    if ([apps isKindOfClass:NSArray.class]) p.apps = int([apps count]);
    id others = dockValue(@"persistent-others");
    if ([others isKindOfClass:NSArray.class]) p.others = int([others count]);
    id recents = dockValue(@"recent-apps");
    if ([recents isKindOfClass:NSArray.class]) p.recents = int([recents count]);
    id show = dockValue(@"show-recents");
    if ([show isKindOfClass:NSNumber.class]) p.showRecents = [show boolValue];
    return p;
}

std::optional<snow::Rect> dockRect(const snow::DockPrefs& prefs) {
    for (NSScreen* s in NSScreen.screens) {
        const NSRect f = s.frame, v = s.visibleFrame;
        const snow::Rect screen = cocoaToCG(f);
        const CGFloat bottom = NSMinY(v) - NSMinY(f);
        const CGFloat left = NSMinX(v) - NSMinX(f);
        const CGFloat right = NSMaxX(f) - NSMaxX(v);
        if (bottom >= 10) return snow::estimateDockRect(screen, snow::DockSide::Bottom, float(bottom), prefs);
        if (left >= 10) return snow::estimateDockRect(screen, snow::DockSide::Left, float(left), prefs);
        if (right >= 10) return snow::estimateDockRect(screen, snow::DockSide::Right, float(right), prefs);
    }
    return std::nullopt;
}
