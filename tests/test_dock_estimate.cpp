#include "test_main.h"
#include "dock_estimate.h"

TEST(dock_bottom_is_centered_and_sized_by_tiles) {
    DockPrefs p; p.tileSize = 67; p.apps = 12; p.recents = 1;
    auto r = estimateDockRect({0, 0, 1470, 956}, DockSide::Bottom, 93, p);
    CHECK(r.has_value());
    if (!r) return;
    // Finder + 12 apps + 1 recent + Trash = 15 tiles.
    CHECK(r->w > 15 * 67 && r->w < 16.5 * 67);
    CHECK_NEAR(r->x + r->w / 2, 735, 0.5);
    CHECK_NEAR(r->bottom(), 956, 0.5);
    CHECK(r->y > 956 - 93 && r->y < 956 - 67);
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

TEST(dock_recents_hidden_not_counted) {
    DockPrefs a; a.tileSize = 50; a.apps = 5; a.recents = 3;
    DockPrefs b = a; b.showRecents = false;
    auto ra = estimateDockRect({0, 0, 1470, 956}, DockSide::Bottom, 70, a);
    auto rb = estimateDockRect({0, 0, 1470, 956}, DockSide::Bottom, 70, b);
    CHECK(ra && rb);
    if (ra && rb) CHECK(rb->w < ra->w - 3 * 50 + 1);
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
