#pragma once
#include <optional>

#include "geometry.h"

namespace snow {

// The Dock's real width is not exposed without Accessibility permission.
// It is estimated from its preferences (com.apple.dock) and the strip of the
// screen it reserves (NSScreen frame minus visibleFrame).
struct DockPrefs {
    float tileSize = 48.f;
    int apps = 0;      // persistent-apps
    int others = 0;    // persistent-others (folders, stacks)
    int recents = 0;   // recent-apps
    bool showRecents = true;
};

enum class DockSide { Bottom, Left, Right };

// screen: the screen's frame in CG global coordinates.
// reserved: thickness of the strip the Dock reserves on `side`, in points.
// Returns nullopt when the Dock is hidden (reserved < 10 pt).
std::optional<Rect> estimateDockRect(const Rect& screen, DockSide side, float reserved,
                                     const DockPrefs& prefs);

}  // namespace snow
