#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "geometry.h"

namespace snow {

// Where the decorations stand: two fir trees in each bottom corner of a screen,
// beside the Dock, and a low snowdrift along the whole bottom edge.
struct Tree {
    float x = 0;       // middle of the trunk
    float height = 0;  // of the tree itself
    float foot = 0;    // how far above the bottom edge it stands (on the drift)
    uint32_t seed = 0; // gives each tree its own branches
    int tilt = 0;      // art pixels the top leans aside: planted crookedly
    bool lights = false;  // wears a garland
};

struct SceneryGroup {
    Rect area;                // the part of the screen the group takes
    bool left = true;         // left or right corner
    std::vector<Tree> trees;  // none: this is the drift along the bottom
};

// `dock` is the Dock without magnification, if it is shown.
std::vector<SceneryGroup> layoutScenery(const Rect& screen, const std::optional<Rect>& dock);

// Height of the drift at x, on a screen `width` wide: higher in the corners.
float driftHeight(float x, float width);

bool operator==(const SceneryGroup& a, const SceneryGroup& b);

}  // namespace snow
