#include "test_main.h"
#include "scenery.h"

static const Rect kDisplay{0, 0, 1470, 956};

TEST(scenery_has_trees_in_the_corners_and_a_drift_along_the_bottom) {
    auto g = layoutScenery(kDisplay, std::nullopt);
    CHECK(g.size() == 3);
    CHECK_NEAR(g[0].area.x, 0, 1e-3);
    CHECK_NEAR(g[1].area.right(), 1470, 1e-3);
    CHECK_NEAR(g[0].area.bottom(), 956, 1e-3);
    CHECK(g[0].trees.size() == 2);
    CHECK(g[2].trees.empty());  // the drift, drawn last (in front)
    CHECK_NEAR(g[2].area.w, 1470, 1e-3);
    CHECK_NEAR(g[2].area.bottom(), 956, 1e-3);
    for (const SceneryGroup& s : g)
        for (const Tree& t : s.trees) CHECK(t.x > s.area.x && t.x < s.area.right());
}

TEST(scenery_shrinks_beside_a_wide_dock) {
    auto roomy = layoutScenery(kDisplay, std::nullopt);
    auto tight = layoutScenery(kDisplay, Rect{135, 865, 1200, 91});
    CHECK(tight[0].area.w < roomy[0].area.w);
    CHECK(tight[0].trees[0].height < roomy[0].trees[0].height);
    CHECK(tight[0].area.w >= 120);
}

TEST(scenery_ignores_a_dock_on_another_screen) {
    auto g = layoutScenery({1470, 0, 1920, 1080}, Rect{135, 865, 1200, 91});
    CHECK_NEAR(g[0].area.w, 250, 1e-3);
}

TEST(scenery_is_redrawn_only_when_the_room_changes) {
    auto a = layoutScenery(kDisplay, Rect{135, 865, 1200, 91});
    auto b = layoutScenery(kDisplay, Rect{135, 865, 1200, 91});
    auto c = layoutScenery(kDisplay, Rect{175, 865, 1120, 91});
    CHECK(a[0] == b[0]);
    CHECK(!(a[0] == c[0]));
}

TEST(scenery_trees_stand_crookedly_and_one_per_corner_has_lights) {
    auto g = layoutScenery(kDisplay, std::nullopt);
    for (int side = 0; side < 2; ++side) {
        int lights = 0;
        for (const Tree& t : g[side].trees) {
            lights += t.lights;
            CHECK(t.tilt != 0);
            CHECK(t.foot > 0 && t.foot < driftHeight(t.x, 1470));
        }
        CHECK(lights == 1);
    }
}
