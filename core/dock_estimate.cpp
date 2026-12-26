#include "dock_estimate.h"

#include <algorithm>

namespace snow {

namespace {
constexpr float kHiddenBelow = 10.f;  // an auto-hidden Dock reserves ~4 pt
// Measured on macOS 27 from a screenshot (tile size 67, 93 pt reserved).
constexpr float kTopInset = 1.5f;     // Dock top below the reserved strip's edge
constexpr float kTileGap = 4.f;       // added to the tile size per tile
constexpr float kSeparator = 0.46f;   // separator slot, share of the tile size
constexpr float kEndPadding = 15.f;   // both ends together
// The icon under the cursor and its neighbours grow, so the Dock gets longer by
// about this many times the difference of one icon.
constexpr float kMagnifySpread = 3.f;
}  // namespace

std::optional<Rect> estimateDockRect(const Rect& screen, DockSide side, float reserved,
                                     const DockPrefs& p, std::optional<Span> measured) {
    if (reserved < kHiddenBelow) return std::nullopt;

    const int tiles = 1 /*Finder*/ + p.apps + p.unpinned + p.others + 1 /*Trash*/;
    const int separators = 1 + (p.unpinned > 0 ? 1 : 0);
    const float t = std::max(16.f, p.tileSize);
    float length = tiles * (t + kTileGap) + separators * t * kSeparator + kEndPadding;
    if (measured) length = measured->x1 - measured->x0;
    const float thickness = std::max(0.f, reserved - kTopInset);

    switch (side) {
        case DockSide::Bottom: {
            length = std::min(length, screen.w);
            const float x = measured ? measured->x0 : screen.x + (screen.w - length) / 2;
            return Rect{x, screen.bottom() - thickness, length, thickness};
        }
        case DockSide::Left:
        case DockSide::Right: {
            length = std::min(length, screen.h);
            float x = side == DockSide::Left ? screen.x : screen.right() - thickness;
            const float y = measured ? measured->x0 : screen.y + (screen.h - length) / 2;
            return Rect{x, y, thickness, length};
        }
    }
    return std::nullopt;
}

Rect magnifiedDock(const Rect& rest, const DockPrefs& p, float px, float py) {
    const float grow = std::max(0.f, p.largeSize - p.tileSize) * kMagnifySpread;
    const bool horizontal = rest.w >= rest.h;
    Rect big = rest;
    if (horizontal) {
        big.x -= grow / 2;
        big.w += grow;
    } else {
        big.y -= grow / 2;
        big.h += grow;
    }
    return big.contains(px, py) ? big : rest;
}

}  // namespace snow
