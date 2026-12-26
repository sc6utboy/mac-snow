#include "garland.h"

#include <algorithm>
#include <cmath>

namespace snow {

namespace {
constexpr float kSwagWidth = 220.f;  // about this much between two pins
constexpr float kPinY = 1.f;         // the wire at a pin: right at the top
constexpr int kBulbsPerSwag = 8;
}  // namespace

float garlandWireY(const Garland& g, float x) {
    for (size_t i = 0; i + 1 < g.knots.size(); ++i) {
        if (x > g.knots[i + 1]) continue;
        const float t = std::max(0.f, (x - g.knots[i]) / (g.knots[i + 1] - g.knots[i]));
        const float depth = i % 2 == 0 ? 12.f : 9.f;   // deep and shallow in turn
        return kPinY + depth * 4 * t * (1 - t);        // a parabola
    }
    return kPinY;
}

Garland layoutGarland(float width) {
    Garland g;
    const int swags = std::max(1, static_cast<int>(std::lround(width / kSwagWidth)));
    for (int i = 0; i <= swags; ++i) g.knots.push_back(width * i / swags);

    const int count = swags * kBulbsPerSwag;
    for (int i = 0; i < count; ++i) {
        const float x = width * (i + 0.5f) / count;
        const float tilt = 0.4f * std::sin(i * 2.4f);  // looks random, is not
        g.bulbs.push_back({x, garlandWireY(g, x), tilt, i % 4, i % kBulbGroups});
    }
    return g;
}

}  // namespace snow
