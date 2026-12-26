#include "scenery.h"

#include <algorithm>
#include <cmath>

namespace snow {

namespace {
constexpr float kFullWidth = 250.f;  // a group with plenty of room
constexpr float kMinWidth = 120.f;
constexpr float kAreaHeight = 200.f;
constexpr float kDriftStrip = 48.f;   // the strip the bottom drift is drawn in
constexpr float kUnderDock = 40.f;   // a group may reach a bit behind the Dock

// The two trees of each corner, set unevenly, as in a wood: place (share of the
// group's width, from the screen edge), height, how deep the trunk stands in the
// drift, tilt and garland.
struct Spot {
    float at, height, sunk;
    int tilt;
    bool lights;
};
constexpr Spot kLeftSpots[] = {{0.25f, 176.f, 11.f, -5, true}, {0.66f, 104.f, 4.f, 3, false}};
constexpr Spot kRightSpots[] = {{0.34f, 156.f, 5.f, 4, true}, {0.73f, 122.f, 13.f, -4, false}};

// True if the Dock lies along the bottom of this screen.
bool atBottomOf(const Rect& dock, const Rect& screen) {
    return dock.w > dock.h && screen.contains(dock.x + dock.w / 2, dock.y + dock.h / 2);
}
}  // namespace

std::vector<SceneryGroup> layoutScenery(const Rect& screen, const std::optional<Rect>& dock) {
    std::vector<SceneryGroup> groups;
    for (bool left : {true, false}) {
        float width = kFullWidth;
        if (dock && atBottomOf(*dock, screen)) {
            const float free = left ? dock->x - screen.x : screen.right() - dock->right();
            width = std::clamp(free + kUnderDock, kMinWidth, kFullWidth);
        }
        // Less room: smaller trees.
        const float scale = std::max(0.7f, width / kFullWidth);

        SceneryGroup g;
        g.left = left;
        g.area = {left ? screen.x : screen.right() - width, screen.bottom() - kAreaHeight, width,
                  kAreaHeight};
        uint32_t seed = left ? 11u : 57u;
        for (const Spot& s : left ? kLeftSpots : kRightSpots) {
            const float x = left ? screen.x + s.at * width : screen.right() - s.at * width;
            const float foot = driftHeight(x - screen.x, screen.w) - s.sunk;
            g.trees.push_back({x, s.height * scale, foot, seed += 7u, s.tilt, s.lights});
        }
        groups.push_back(std::move(g));
    }
    // Last, so it is drawn in front and hides the foot of the trunks.
    SceneryGroup drift;
    drift.area = {screen.x, screen.bottom() - kDriftStrip, screen.w, kDriftStrip};
    groups.push_back(std::move(drift));
    return groups;
}

float driftHeight(float x, float width) {
    const float t = std::min(1.f, std::max(0.f, std::min(x, width - x)) / 240.f);
    return 17.f + 17.f * (1.f - t) * (1.f - t) + 2.5f * std::sin(x * 0.035f) +
           1.5f * std::sin(x * 0.11f);
}

bool operator==(const SceneryGroup& a, const SceneryGroup& b) {
    // The trees follow from the area, so comparing it is enough.
    return a.left == b.left && a.area.x == b.area.x && a.area.y == b.area.y &&
           a.area.w == b.area.w && a.area.h == b.area.h;
}

}  // namespace snow
