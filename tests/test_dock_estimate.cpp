#include "test_main.h"
#include "dock_estimate.h"

TEST(dock_bottom_matches_measured_dock) {
    // Measured from a screenshot: Finder + 12 pinned + Trash, tile size 67,
    // 93 pt reserved on a 1470x956 screen.
    DockPrefs p; p.tileSize = 67; p.apps = 12;
    auto r = estimateDockRect({0, 0, 1470, 956}, DockSide::Bottom, 93, p);
    CHECK(r.has_value());
    if (!r) return;
    CHECK_NEAR(r->w, 1042, 4);
    CHECK_NEAR(r->x + r->w / 2, 735, 0.5);
    CHECK_NEAR(r->y, 864.5, 0.5);
    CHECK_NEAR(r->bottom(), 956, 0.5);
}

TEST(dock_hidden_returns_nothing) {
    DockPrefs p;
    CHECK(!estimateDockRect({0, 0, 1470, 956}, DockSide::Bottom, 4, p).has_value());
}

TEST(dock_never_wider_than_screen) {
    DockPrefs p; p.tileSize = 128; p.apps = 40;
    auto r = estimateDockRect({0, 0, 1470, 956}, DockSide::Bottom, 140, p);
    CHECK(r.has_value());
    if (r) CHECK(r->w <= 1470);
}

TEST(dock_unpinned_apps_add_tiles_and_a_separator) {
    DockPrefs a; a.tileSize = 50; a.apps = 5;
    DockPrefs b = a; b.unpinned = 3;
    auto ra = estimateDockRect({0, 0, 1470, 956}, DockSide::Bottom, 70, a);
    auto rb = estimateDockRect({0, 0, 1470, 956}, DockSide::Bottom, 70, b);
    CHECK(ra && rb);
    if (ra && rb) CHECK_NEAR(rb->w - ra->w, 3 * 54 + 23, 1);
}

TEST(dock_measured_extent_replaces_the_guess) {
    DockPrefs p; p.tileSize = 67; p.apps = 12;
    auto r = estimateDockRect({0, 0, 1470, 956}, DockSide::Bottom, 93, p, Span{100, 1300});
    CHECK(r.has_value());
    if (!r) return;
    CHECK_NEAR(r->x, 100, 1e-3);
    CHECK_NEAR(r->w, 1200, 1e-3);
    CHECK_NEAR(r->y, 864.5, 0.5);
}

TEST(dock_measured_extent_ignored_when_hidden) {
    DockPrefs p;
    CHECK(!estimateDockRect({0, 0, 1470, 956}, DockSide::Bottom, 0, p, Span{100, 1300}).has_value());
}

TEST(dock_left_sits_on_left_edge) {
    DockPrefs p; p.tileSize = 48; p.apps = 6;
    auto r = estimateDockRect({-1920, 0, 1920, 1080}, DockSide::Left, 70, p);
    CHECK(r.has_value());
    if (!r) return;
    CHECK_NEAR(r->x, -1920, 0.5);
    CHECK(r->w < 70);
    CHECK_NEAR(r->y + r->h / 2, 540, 0.5);
}

TEST(dock_grows_under_the_cursor_when_magnified) {
    DockPrefs p; p.tileSize = 60; p.largeSize = 80;
    const Rect rest{200, 900, 1000, 80};
    const Rect big = magnifiedDock(rest, p, 700, 940);
    CHECK_NEAR(big.w, 1060, 1e-3);
    CHECK_NEAR(big.x + big.w / 2, 700, 1e-3);
    CHECK_NEAR(magnifiedDock(rest, p, 700, 400).w, 1000, 1e-3);  // cursor elsewhere
}

TEST(dock_keeps_its_size_without_magnification) {
    DockPrefs p; p.tileSize = 60;
    CHECK_NEAR(magnifiedDock({200, 900, 1000, 80}, p, 700, 940).w, 1000, 1e-3);
}
