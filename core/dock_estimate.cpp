#include "dock_estimate.h"

#include <algorithm>

namespace snow {

namespace {
constexpr float kHiddenBelow = 10.f;  // an auto-hidden Dock reserves ~4 pt
constexpr float kGap = 4.f;           // space between screen edge and Dock
}  // namespace

std::optional<Rect> estimateDockRect(const Rect& screen, DockSide side, float reserved,
                                     const DockPrefs& p) {
    if (reserved < kHiddenBelow) return std::nullopt;

    const bool recents = p.showRecents && p.recents > 0;
    const int tiles = 1 /*Finder*/ + p.apps + (recents ? p.recents : 0) + p.others + 1 /*Trash*/;
    const int separators = 1 + (recents ? 1 : 0);
    const float t = std::max(16.f, p.tileSize);
    float length = tiles * t + separators * t * 0.3f + t * 0.4f;
    const float thickness = std::max(0.f, reserved - kGap);

    switch (side) {
        case DockSide::Bottom: {
            length = std::min(length, screen.w);
            return Rect{screen.x + (screen.w - length) / 2, screen.bottom() - thickness, length,
                        thickness};
        }
        case DockSide::Left:
        case DockSide::Right: {
            length = std::min(length, screen.h);
            float x = side == DockSide::Left ? screen.x : screen.right() - thickness;
            return Rect{x, screen.y + (screen.h - length) / 2, thickness, length};
        }
    }
    return std::nullopt;
}

}  // namespace snow
