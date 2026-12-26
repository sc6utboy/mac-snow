#include "test_main.h"
#include "snow_world.h"

static WindowInfo win(uint32_t id, float x, float y, float w = 300, float h = 200) {
    return {id, {x, y, w, h}};
}

static float capX0(const SnowWorld& w) {
    float x = 0;
    w.forEachCap([&](uint32_t, const SnowCap& c, const std::vector<Span>&) { x = c.x0(); });
    return x;
}

static float capTotal(const SnowWorld& w) {
    float t = 0;
    w.forEachCap([&](uint32_t, const SnowCap& c, const std::vector<Span>&) { t += c.totalHeight(); });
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
    w.forEachCap([&](uint32_t, const SnowCap& c, const std::vector<Span>& vis) {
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
    while (w.step(1.f / 60.f) && i < 1200) ++i;
    CHECK(i < 1200);  // light snowflakes: the screen is quiet within 20 s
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

TEST(world_sync_reports_geometry_changes_only) {
    SnowWorld w;
    CHECK(w.syncWindows({win(1, 100, 100)}));
    CHECK(!w.syncWindows({win(1, 100, 100)}));
    CHECK(w.syncWindows({win(1, 120, 100)}));
    w.onCursor(250, 95, 10, 0);  // knocking snow is not a geometry change
    CHECK(!w.syncWindows({win(1, 120, 100)}));
    CHECK(w.syncWindows({}));
}

TEST(world_set_dock_reports_changes) {
    SnowWorld w;
    CHECK(w.setDock(Rect{400, 1000, 800, 70}));
    CHECK(!w.setDock(Rect{400, 1000, 800, 70}));
    CHECK(w.setDock(std::nullopt));
    CHECK(!w.setDock(std::nullopt));
}

TEST(world_visitor_gets_ids) {
    SnowWorld w;
    w.syncWindows({win(7, 100, 100)});
    w.setDock(Rect{400, 1000, 800, 70});
    bool sawWindow = false, sawDock = false;
    w.forEachCap([&](uint32_t id, const SnowCap&, const std::vector<Span>&) {
        sawWindow |= id == 7;
        sawDock |= id == SnowWorld::kDockId;
    });
    CHECK(sawWindow && sawDock);
}

TEST(world_vanish_flake_count_is_modest) {
    // A 300-pt window should turn into a light flurry, not a blizzard:
    // every flake is a composited layer, so the count drives the cost.
    SnowWorld w;
    w.syncWindows({win(1, 100, 100), win(2, 600, 300)});
    w.syncWindows({win(1, 100, 100)});
    CHECK(w.flakes().size() >= 30);
    CHECK(w.flakes().size() <= 250);
}

TEST(world_cursor_knock_flake_count_is_modest) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    w.onCursor(250, 95, 40, 0);
    CHECK(!w.flakes().empty());
    CHECK(w.flakes().size() <= 25);
}

TEST(world_caps_have_rounded_corners) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    w.setDock(Rect{400, 1000, 800, 90});
    float winR = 0, dockR = 0;
    w.forEachCap([&](uint32_t id, const SnowCap& c, const std::vector<Span>&) {
        (id == SnowWorld::kDockId ? dockR : winR) = c.cornerRadius();
    });
    CHECK_NEAR(winR, 16, 1e-4);
    CHECK(dockR > 20 && dockR < 35);
}

TEST(world_dirty_rect_includes_corner_drop) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    auto r = w.takeDirtyRect();
    CHECK(r.has_value());
    if (r) CHECK(r->bottom() >= 106);  // snow drapes ~5 pt down the corner
}

TEST(world_silent_sync_never_avalanches) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100), win(2, 600, 300)});
    SyncOptions quiet;
    quiet.silent = true;
    w.syncWindows({win(1, 100, 100)}, quiet);
    CHECK(w.capCount() == 1);
    CHECK(w.flakes().empty());
}

TEST(world_frozen_screen_keeps_its_snow_untouched) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    w.onCursor(250, 95, 20, 0);
    while (w.step(1.f / 60.f)) {}
    const float total = capTotal(w);
    SyncOptions fs;
    fs.frozen = {Rect{0, 0, 1470, 956}};
    // Window vanishes and a screen-sized one appears: nothing may happen.
    w.syncWindows({win(9, 0, 0, 1470, 956)}, fs);
    CHECK(w.capCount() == 1);
    CHECK(w.flakes().empty());
    CHECK_NEAR(capTotal(w), total, 1e-4);
    // Back again: same window, same snow.
    w.syncWindows({win(1, 100, 100)});
    CHECK(w.capCount() == 1);
    CHECK_NEAR(capTotal(w), total, 1e-4);
}

TEST(world_other_screen_stays_live_while_one_is_frozen) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100), win(2, 2000, 100)});
    SyncOptions fs;
    fs.frozen = {Rect{0, 0, 1470, 956}};
    w.syncWindows({}, fs);  // window 2 closed on the second screen
    CHECK(w.capCount() == 1);
    CHECK(!w.flakes().empty());
}

TEST(world_flakes_do_not_fall_through_thin_snow) {
    // The cursor sweeps window 2 down to a thin layer. Then window 1 closes
    // above it: the falling pieces must land, not fly on through the window.
    SnowWorld w;
    w.setWorldBottom(1000);
    w.syncWindows({win(1, 550, 100), win(2, 500, 500, 400)});
    for (int pass = 0; pass < 4; ++pass)
        for (float x = 510; x <= 890; x += 10) w.onCursor(x, 495, 10, 0);
    while (w.step(1.f / 20.f)) {}
    w.syncWindows({win(2, 500, 500, 400)});
    bool fellThrough = false;
    for (int i = 0; i < 600 && w.step(1.f / 20.f); ++i)
        for (const Flake& f : w.flakes())
            // Snowflakes are left out: they flutter and may drift in under the
            // window from the side, and are too slow to skip over the snow.
            if (f.shape == 0 && f.x > 506 && f.x < 894 && f.y > 530) fellThrough = true;
    CHECK(!fellThrough);
}

TEST(world_sweeping_never_strips_the_window) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    for (int i = 0; i < 200; ++i) w.onCursor(250, 95, 20, 0);
    float h = 0;
    w.forEachCap([&](uint32_t, const SnowCap& c, const std::vector<Span>&) { h = c.heightAtX(250); });
    CHECK(h >= 1.5f);
}

TEST(world_knocked_snow_falls_off_and_stays_off) {
    SnowWorld w;
    w.setWorldBottom(1000);
    w.syncWindows({win(1, 100, 100)});
    for (int i = 0; i < 5; ++i) w.onCursor(250, 95, 20, 0);
    const float swept = capTotal(w);
    while (w.step(1.f / 30.f)) {}
    CHECK_NEAR(capTotal(w), swept, 1e-3);  // nothing crept back onto the window
}

TEST(world_fast_swipe_removes_as_much_as_slow) {
    auto swipe = [](float step) {
        SnowWorld w;
        w.syncWindows({win(1, 100, 100, 600)});
        const float before = capTotal(w);
        for (float x = 200 + step; x <= 560; x += step) w.onCursor(x, 95, step, 0);
        return before - capTotal(w);
    };
    const float slow = swipe(6), fast = swipe(120);
    CHECK(slow > 0);
    CHECK(fast > 0.75f * slow && fast < 1.25f * slow);
}

TEST(world_vertical_flick_hits_the_snow_it_crosses) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100)});
    const float before = capTotal(w);
    w.onCursor(250, 200, 0, 200);  // one event from above the window to below it
    CHECK(capTotal(w) < before);
}

TEST(world_some_pieces_are_snowflakes) {
    SnowWorld w;
    w.syncWindows({win(1, 100, 100), win(2, 600, 300)});
    w.syncWindows({win(1, 100, 100)});
    size_t light = 0;
    for (const Flake& f : w.flakes()) {
        CHECK(f.shape >= 0 && f.shape <= kFluffShapes);
        if (f.shape > 0) ++light;
    }
    CHECK(light > 0);                 // soft snowflakes
    CHECK(light < w.flakes().size());  // and some heavy lumps
}

static const Rect kScreen{0, 0, 1470, 956};

static float highest(const SnowWorld& w) {
    float top = 0;
    w.forEachCap([&](uint32_t, const SnowCap& c, const std::vector<Span>&) {
        for (size_t i = 0; i < c.columns(); ++i) top = std::fmax(top, c.height(i));
    });
    return top;
}

static void run(SnowWorld& w, int seconds) {
    for (int i = 0; i < 30 * seconds; ++i) w.step(1.f / 30.f);
}

TEST(world_snowfall_builds_the_caps_up_to_the_limit) {
    SnowWorld w;
    w.setWorldBottom(976);
    w.syncWindows({win(1, 300, 400, 800)});
    const float before = capTotal(w);
    w.setSnowfall({kScreen});
    CHECK(w.isActive());
    run(w, 60);
    CHECK(capTotal(w) > before);
    run(w, 540);  // ten minutes in all
    CHECK(highest(w) > SnowCap::kBaseHeight + 5);
    CHECK(highest(w) <= SnowCap::kMaxHeight);
    CHECK(w.flakes().size() > 50 && w.flakes().size() < 400);  // a calm snowfall
}

TEST(world_snowfall_stops_and_the_world_goes_idle) {
    SnowWorld w;
    w.setWorldBottom(976);
    w.setSnowfall({kScreen});
    run(w, 5);
    CHECK(!w.flakes().empty());
    w.setSnowfall({});
    run(w, 30);
    CHECK(!w.isActive());
}

TEST(world_snowfall_disappears_behind_windows) {
    SnowWorld w;
    w.setWorldBottom(976);
    const Rect window{300, 400, 800, 300};
    w.syncWindows({{1, window}});
    w.setSnowfall({kScreen});
    for (int i = 0; i < 900; ++i) {
        w.step(1.f / 30.f);
        for (const Flake& f : w.flakes()) CHECK(!window.contains(f.x, f.y) || f.vy <= 0);
    }
}

TEST(world_snow_under_the_menu_bar_stays_low) {
    SnowWorld w;
    w.setWorldBottom(976);
    w.setWorkAreas({Rect{0, 33, 1470, 923}});
    w.syncWindows({win(1, 0, 33, 1470, 800)});  // maximized
    w.setSnowfall({kScreen});
    run(w, 300);
    CHECK(highest(w) <= 14.f);
}
