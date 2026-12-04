#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace snow {

// All coordinates: CoreGraphics global space, origin top-left of the main
// display, y grows downward, units are points.

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    bool contains(float px, float py) const {
        return px >= x && px < right() && py >= y && py < bottom();
    }
};

struct Span {
    float x0 = 0, x1 = 0;
};

struct WindowInfo {
    uint32_t id = 0;
    Rect bounds;
};

// True if `window` hides the whole screen, menu bar area included (a
// fullscreen transition, a borderless game). Such a screen gets no snow.
bool coversScreen(const Rect& window, const Rect& screen);

// X-intervals of the top edge (y = bounds.y) of window `index` that are not
// covered by any window in front of it (earlier in `frontToBack`).
// Spans shorter than `minSpan` are dropped.
std::vector<Span> exposedTopSpans(const std::vector<WindowInfo>& frontToBack,
                                  size_t index, float minSpan = 20.f);

}  // namespace snow
