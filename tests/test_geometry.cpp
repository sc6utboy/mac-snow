#include "test_main.h"
#include "geometry.h"

TEST(exposed_full_when_alone) {
    std::vector<WindowInfo> w{{0, {100, 100, 300, 200}}};
    auto s = exposedTopSpans(w, 0);
    CHECK(s.size() == 1);
    if (s.size() == 1) { CHECK_NEAR(s[0].x0, 100, 1e-4); CHECK_NEAR(s[0].x1, 400, 1e-4); }
}

TEST(exposed_split_by_front_window) {
    std::vector<WindowInfo> w{{1, {200, 50, 50, 100}}, {2, {100, 100, 300, 200}}};
    auto s = exposedTopSpans(w, 1);
    CHECK(s.size() == 2);
    if (s.size() == 2) {
        CHECK_NEAR(s[0].x0, 100, 1e-4); CHECK_NEAR(s[0].x1, 200, 1e-4);
        CHECK_NEAR(s[1].x0, 250, 1e-4); CHECK_NEAR(s[1].x1, 400, 1e-4);
    }
}

TEST(front_window_not_covering_edge_y) {
    std::vector<WindowInfo> w{{1, {200, 150, 50, 50}}, {2, {100, 100, 300, 200}}};
    auto s = exposedTopSpans(w, 1);
    CHECK(s.size() == 1);
    if (s.size() == 1) { CHECK_NEAR(s[0].x0, 100, 1e-4); CHECK_NEAR(s[0].x1, 400, 1e-4); }
}

TEST(negative_coords) {
    std::vector<WindowInfo> w{{0, {-1920, -200, 800, 600}}};
    auto s = exposedTopSpans(w, 0);
    CHECK(s.size() == 1);
    if (s.size() == 1) { CHECK_NEAR(s[0].x0, -1920, 1e-4); CHECK_NEAR(s[0].x1, -1120, 1e-4); }
}

TEST(drops_short_spans) {
    std::vector<WindowInfo> w{{1, {90, 50, 300, 100}}, {2, {100, 100, 300, 200}}};
    auto s = exposedTopSpans(w, 1);
    CHECK(s.empty());
}

TEST(covers_screen_only_when_whole_screen_hidden) {
    const Rect screen{0, 0, 1470, 956};
    CHECK(coversScreen({0, 0, 1470, 956}, screen));      // fullscreen transition / game
    CHECK(!coversScreen({0, 33, 1470, 830}, screen));    // zoomed above the Dock
    CHECK(!coversScreen({0, 33, 1470, 923}, screen));    // below the notch: needs the space type
    CHECK(!coversScreen({600, 0, 1470, 956}, screen));   // sliding during a swipe
    CHECK(coversScreen({-1920, -100, 1920, 1080}, {-1920, -100, 1920, 1080}));
}
