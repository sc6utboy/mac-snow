#include "geometry.h"

namespace snow {

bool coversScreen(const Rect& window, const Rect& screen) {
    constexpr float kSlack = 1.f;
    return window.x <= screen.x + kSlack && window.y <= screen.y + kSlack &&
           window.right() >= screen.right() - kSlack &&
           window.bottom() >= screen.bottom() - kSlack;
}

std::vector<Span> exposedTopSpans(const std::vector<WindowInfo>& frontToBack,
                                  size_t index, float minSpan) {
    std::vector<Span> spans;
    if (index >= frontToBack.size()) return spans;
    const Rect& self = frontToBack[index].bounds;
    const float y = self.y;
    spans.push_back({self.x, self.right()});

    for (size_t i = 0; i < index && !spans.empty(); ++i) {
        const Rect& r = frontToBack[i].bounds;
        if (!(y >= r.y && y < r.bottom())) continue;
        std::vector<Span> next;
        next.reserve(spans.size() + 1);
        for (const Span& s : spans) {
            if (r.right() <= s.x0 || r.x >= s.x1) { next.push_back(s); continue; }
            if (r.x > s.x0) next.push_back({s.x0, r.x});
            if (r.right() < s.x1) next.push_back({r.right(), s.x1});
        }
        spans.swap(next);
    }

    std::vector<Span> out;
    for (const Span& s : spans)
        if (s.x1 - s.x0 >= minSpan) out.push_back(s);
    return out;
}

}  // namespace snow
