#import "spaces.h"

#import <ColorSync/ColorSync.h>

#include <dlfcn.h>

#import "window_source.h"

namespace {
constexpr int kFullscreenSpaceType = 4;

NSArray* managedDisplaySpaces() {
    using ConnectionFn = int (*)();
    using CopyFn = CFArrayRef (*)(int);
    static const auto connection =
        reinterpret_cast<ConnectionFn>(dlsym(RTLD_DEFAULT, "CGSMainConnectionID"));
    static const auto copy =
        reinterpret_cast<CopyFn>(dlsym(RTLD_DEFAULT, "CGSCopyManagedDisplaySpaces"));
    if (!connection || !copy) return nil;
    return CFBridgingRelease(copy(connection()));
}

NSString* displayUUID(NSScreen* screen) {
    const CGDirectDisplayID display = [screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
    CFUUIDRef uuid = CGDisplayCreateUUIDFromDisplayID(display);
    if (!uuid) return nil;
    NSString* text = CFBridgingRelease(CFUUIDCreateString(nullptr, uuid));
    CFRelease(uuid);
    return text;
}
}  // namespace

std::vector<ScreenState> screenStates() {
    NSArray* displays = managedDisplaySpaces();
    std::vector<ScreenState> out;
    for (NSScreen* screen in NSScreen.screens) {
        ScreenState state;
        state.rect = cocoaToCG(screen.frame);

        // One entry per display; a single "Main" entry when displays share Spaces.
        NSDictionary* match = displays.count == 1 ? displays.firstObject : nil;
        NSString* uuid = displayUUID(screen);
        for (NSDictionary* d in displays)
            if (uuid && [d[@"Display Identifier"] isEqual:uuid]) match = d;

        NSDictionary* current = match[@"Current Space"];
        state.spaceId = [current[@"id64"] unsignedLongLongValue];
        state.fullscreenSpace = [current[@"type"] intValue] == kFullscreenSpaceType;
        out.push_back(state);
    }
    return out;
}
