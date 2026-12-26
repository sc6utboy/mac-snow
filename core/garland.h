#pragma once
#include <vector>

namespace snow {

// Where the parts of the garland under the menu bar are. x runs from the left
// edge of the screen, y down from the line it hangs on. Units are points.
constexpr float kGarlandHeight = 56.f;  // everything fits above this
constexpr int kBulbGroups = 3;          // groups of lights that dim in turn

struct GarlandBulb {
    float x = 0, y = 0;  // on the wire
    float tilt = 0;      // radians: no lamp hangs exactly straight
    int colour = 0;      // 0..3, a row of the colour table
    int group = 0;
};

struct Garland {
    std::vector<float> knots;  // where it is pinned; a swag hangs between two
    std::vector<GarlandBulb> bulbs;
};

Garland layoutGarland(float width);

// How far below the line the wire is at x.
float garlandWireY(const Garland& garland, float x);

}  // namespace snow
