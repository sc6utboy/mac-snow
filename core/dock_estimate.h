#pragma once
#include <optional>

#include "geometry.h"

namespace snow {

// The Dock's real width is only readable with Accessibility permission.
// Without it, it is estimated from the Dock preferences (com.apple.dock), the
// running apps and the strip of the screen the Dock reserves (NSScreen frame
// minus visibleFrame).
struct DockPrefs {
    float tileSize = 48.f;
    float largeSize = 0.f;  // icon size under the cursor; 0: magnification is off
    int apps = 0;      // persistent-apps
    int others = 0;    // persistent-others (folders, stacks)
    int unpinned = 0;  // recent or running apps that are not pinned
};

enum class DockSide { Bottom, Left, Right };

// screen: the screen's frame in CG global coordinates.
// reserved: thickness of the strip the Dock reserves on `side`, in points.
// measured: the Dock's real extent along its edge (x for a bottom Dock, y for
// a side Dock), if known; it replaces the guess from prefs.
// Returns nullopt when the Dock is hidden (reserved < 10 pt).
std::optional<Rect> estimateDockRect(const Rect& screen, DockSide side, float reserved,
                                     const DockPrefs& prefs,
                                     std::optional<Span> measured = std::nullopt);

// The Dock as it looks with the cursor at (px, py): with magnification on, a
// Dock under the cursor grows along its edge. `rest` is its normal rect.
Rect magnifiedDock(const Rect& rest, const DockPrefs& prefs, float px, float py);

}  // namespace snow
