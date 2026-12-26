#import "window_source.h"

#import <ApplicationServices/ApplicationServices.h>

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

// Bundle identifiers of Dock preference tiles ("" if a tile has none).
static NSArray<NSString*>* bundleIds(id tiles) {
    NSMutableArray<NSString*>* out = [NSMutableArray array];
    if (![tiles isKindOfClass:NSArray.class]) return out;
    for (id tile in (NSArray*)tiles) {
        id data = [tile isKindOfClass:NSDictionary.class] ? tile[@"tile-data"] : nil;
        id bundle = [data isKindOfClass:NSDictionary.class] ? data[@"bundle-identifier"] : nil;
        [out addObject:[bundle isKindOfClass:NSString.class] ? bundle : @""];
    }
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
    id magnify = dockValue(@"magnification"), large = dockValue(@"largesize");
    if ([magnify isKindOfClass:NSNumber.class] && [magnify boolValue] &&
        [large isKindOfClass:NSNumber.class])
        p.largeSize = [large floatValue];
    NSArray* pinned = bundleIds(dockValue(@"persistent-apps"));
    p.apps = int(pinned.count);
    id others = dockValue(@"persistent-others");
    if ([others isKindOfClass:NSArray.class]) p.others = int([others count]);

    // Tiles after the pinned apps: recent ones (if shown) and running ones.
    NSMutableSet* unpinned = [NSMutableSet set];
    id show = dockValue(@"show-recents");
    if (![show isKindOfClass:NSNumber.class] || [show boolValue])
        [unpinned addObjectsFromArray:bundleIds(dockValue(@"recent-apps"))];
    for (NSRunningApplication* a in NSWorkspace.sharedWorkspace.runningApplications)
        if (a.activationPolicy == NSApplicationActivationPolicyRegular && a.bundleIdentifier)
            [unpinned addObject:a.bundleIdentifier];
    for (NSString* b in pinned) [unpinned removeObject:b];
    [unpinned removeObject:@"com.apple.finder"];
    [unpinned removeObject:@""];
    p.unpinned = int(unpinned.count);
    return p;
}

bool accessibilityTrusted() { return AXIsProcessTrusted(); }

void requestAccessibility() {
    NSDictionary* options = @{(__bridge NSString*)kAXTrustedCheckOptionPrompt : @YES};
    AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)options);
}

static id axValue(AXUIElementRef element, CFStringRef attribute) {
    CFTypeRef value = nullptr;
    if (AXUIElementCopyAttributeValue(element, attribute, &value) != kAXErrorSuccess) return nil;
    return CFBridgingRelease(value);
}

// Frame of the Dock's icon list (CG coordinates); needs Accessibility.
static std::optional<snow::Rect> dockListFrame() {
    if (!AXIsProcessTrusted()) return std::nullopt;
    NSRunningApplication* dock =
        [NSRunningApplication runningApplicationsWithBundleIdentifier:@"com.apple.dock"].firstObject;
    if (!dock) return std::nullopt;

    id app = CFBridgingRelease(AXUIElementCreateApplication(dock.processIdentifier));
    AXUIElementRef appRef = (__bridge AXUIElementRef)app;
    AXUIElementSetMessagingTimeout(appRef, 0.1f);  // never hang the poll
    for (id child in (NSArray*)axValue(appRef, kAXChildrenAttribute)) {
        AXUIElementRef c = (__bridge AXUIElementRef)child;
        if (![axValue(c, kAXRoleAttribute) isEqual:(__bridge NSString*)kAXListRole]) continue;
        id pos = axValue(c, kAXPositionAttribute), size = axValue(c, kAXSizeAttribute);
        CGPoint p;
        CGSize s;
        if (!pos || !size ||
            !AXValueGetValue((__bridge AXValueRef)pos, (AXValueType)kAXValueCGPointType, &p) ||
            !AXValueGetValue((__bridge AXValueRef)size, (AXValueType)kAXValueCGSizeType, &s))
            continue;
        return snow::Rect{float(p.x), float(p.y), float(s.width), float(s.height)};
    }
    return std::nullopt;
}

std::optional<snow::Rect> dockRect(const snow::DockPrefs& prefs, bool* exact) {
    if (exact) *exact = false;
    for (NSScreen* s in NSScreen.screens) {
        const NSRect f = s.frame, v = s.visibleFrame;
        const snow::Rect screen = cocoaToCG(f);
        const CGFloat bottom = NSMinY(v) - NSMinY(f);
        const CGFloat left = NSMinX(v) - NSMinX(f);
        const CGFloat right = NSMaxX(f) - NSMaxX(v);

        snow::DockSide side;
        CGFloat reserved;
        if (bottom >= 10) side = snow::DockSide::Bottom, reserved = bottom;
        else if (left >= 10) side = snow::DockSide::Left, reserved = left;
        else if (right >= 10) side = snow::DockSide::Right, reserved = right;
        else continue;

        std::optional<snow::Span> measured;
        if (auto list = dockListFrame()) {
            if (screen.contains(list->x + list->w / 2, list->y + list->h / 2)) {
                if (side == snow::DockSide::Bottom)
                    measured = snow::Span{list->x, list->right()};
                else
                    measured = snow::Span{list->y, list->bottom()};
            }
        }
        if (exact) *exact = measured.has_value();
        return snow::estimateDockRect(screen, side, float(reserved), prefs, measured);
    }
    return std::nullopt;
}
