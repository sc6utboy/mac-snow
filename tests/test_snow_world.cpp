#include "test_main.h"
#include "snow_world.h"

static WindowInfo win(uint32_t id, float x, float y, float w = 300, float h = 200) {
    return {id, {x, y, w, h}};
}

static float capX0(const SnowWorld& w) {
    float x = 0;
    w.forEachCap([&](const SnowCap& c, const std::vector<Span>&) { x = c.x0(); });
    return x;
}

static float capTotal(const SnowWorld& w) {
    float t = 0;
    w.forEachCap([&](const SnowCap& c, const std::vector<Span>&) { t += c.totalHeight(); });
    return t;
}

TEST(world_creates_cap_per_window) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    CHECK(w.capCount() == 1);
    CHECK(!w.isActive());
    CHECK(w.takeDirty());
    CHECK(!w.takeDirty());
}

TEST(world_skips_tiny_window) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100, 15)});
    CHECK(w.capCount() == 0);
}

TEST(world_refits_on_move) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    w.syncWindows({win(1, 150, 100)});
    CHECK(w.capCount() == 1);
    CHECK(w.flakes().empty());
    CHECK_NEAR(capX0(w), 150, 1e-4);
}

TEST(world_vanish_spawns_flakes) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100), win(2, 600, 300)});
    w.syncWindows({win(1, 100, 100)});
    CHECK(w.capCount() == 1);
    CHECK(!w.flakes().empty());
    CHECK(w.isActive());
}

TEST(world_mass_vanish_is_silent) {
    SnowWorld w;
    std::vector<WindowInfo> v;
    for (uint32_t i = 1; i <= 5; ++i) v.push_back(win(i, 400.f * i, 100));
    w.syncWindows(v);
    w.syncWindows({});
    CHECK(w.capCount() == 0);
    CHECK(w.flakes().empty());
}

TEST(world_covered_part_is_not_visible) {
    SnowWorld w;
    w.syncWindows({win(1, 200, 50, 50, 100), win(2, 100, 100)});
    size_t spans = 0;
    w.forEachCap([&](const SnowCap& c, const std::vector<Span>& vis) {
        if (c.x0() == 100) spans = vis.size();
    });
    CHECK(spans == 2);
}

TEST(world_cursor_knocks_snow) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    float before = capTotal(w);
    w.onCursor(250, 95, 10, 0);
    CHECK(!w.flakes().empty());
    CHECK(capTotal(w) < before);
}

TEST(world_cursor_far_does_nothing) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    w.onCursor(250, 300, 10, 0);
    CHECK(w.flakes().empty());
}

TEST(world_still_cursor_does_nothing) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    w.onCursor(250, 95, 0, 0);
    CHECK(w.flakes().empty());
}

TEST(world_settles_to_idle) {
    SnowWorld w;
    w.setWorldBottom(1000);
    w.syncWindows({win(1, 100, 100), win(2, 600, 300)});
    w.syncWindows({win(1, 100, 100)});
    int i = 0;
    while (w.step(1.f / 60.f) && i < 600) ++i;
    CHECK(i < 600);
    CHECK(!w.isActive());
}

TEST(world_dock_cap) {
    SnowWorld w;
    w.setDock(Rect{400, 1000, 800, 70});
    CHECK(w.capCount() == 1);
    w.setDock(std::nullopt);
    CHECK(w.capCount() == 0);
    CHECK(w.flakes().empty());
}

TEST(world_dock_not_counted_as_window) {
    SnowWorld w;
    w.setDock(Rect{400, 1000, 800, 70});
    w.syncWindows({win(1, 100, 100)});
    w.syncWindows({});
    CHECK(w.capCount() == 1);
    CHECK(!w.flakes().empty());
}

TEST(world_dirty_rect_covers_old_and_new_position) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    w.takeDirtyRect();
    w.syncWindows({win(1, 500, 300)});
    auto r = w.takeDirtyRect();
    CHECK(r.has_value());
    if (!r) return;
    CHECK(r->x <= 100 && r->right() >= 800);
    CHECK(r->y <= 100 - SnowCap::kMaxHeight && r->bottom() >= 300);
    CHECK(!w.takeDirtyRect().has_value());
}

TEST(world_clear_drops_everything_silently) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100), win(2, 600, 300)});
    w.onCursor(250, 95, 10, 0);
    w.clear();
    CHECK(w.capCount() == 0);
    CHECK(w.flakes().empty());
    w.syncWindows({win(1, 100, 100)});
    CHECK(w.capCount() == 1);
    CHECK(w.flakes().empty());
}
