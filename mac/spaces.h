#pragma once
#import <AppKit/AppKit.h>

#include <cstdint>
#include <vector>

#include "geometry.h"

// What each screen currently shows, in NSScreen.screens order.
struct ScreenState {
    snow::Rect rect;               // CG global coordinates
    uint64_t spaceId = 0;          // changes on every Space switch
    bool fullscreenSpace = false;  // a fullscreen app (or split view)
};

// Uses the window server's Space list (private SkyLight calls, no permission).
// If they ever disappear, spaceId stays 0 and fullscreenSpace false.
std::vector<ScreenState> screenStates();
