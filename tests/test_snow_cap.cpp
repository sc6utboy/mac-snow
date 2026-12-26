#include "test_main.h"
#include "snow_cap.h"

TEST(cap_initial_heights_in_range) {
    SnowCap c(0, 200, 100, 42);
    CHECK(c.columns() >= 99);
    for (size_t i = 0; i < c.columns(); ++i) {
        float x = c.columnX(i), h = c.height(i);
        CHECK(h >= 0.f && h <= SnowCap::kMaxHeight);
        if (x >= 10 && x <= 190) CHECK(h >= 7.f);
    }
    CHECK(c.height(0) <= 1.f);
    CHECK(c.height(c.columns() - 1) <= 1.f);
}

TEST(cap_deterministic_seed) {
    SnowCap a(0, 200, 100, 7), b(0, 200, 100, 7);
    CHECK(a.columns() == b.columns());
    for (size_t i = 0; i < a.columns(); ++i) CHECK(a.height(i) == b.height(i));
}

TEST(cap_refit_preserves_total_ratio) {
    SnowCap c(0, 200, 100, 3);
    float before = c.totalHeight();
    c.refit(0, 400, 120);
    CHECK_NEAR(c.totalHeight() / before, 2.0, 0.2);
    CHECK_NEAR(c.x1(), 400, 1e-4);
    CHECK_NEAR(c.edgeY(), 120, 1e-4);
}

TEST(cap_remove_around_lowers_only_nearby) {
    SnowCap c(0, 200, 100, 5);
    size_t far = 75;  // x = 150
    float farBefore = c.height(far);
    float removed = c.removeAround(100, 20, 1.0f);
    CHECK(removed > 0);
    CHECK_NEAR(c.heightAtX(100), 0, 1e-3);
    CHECK(c.height(far) == farBefore);
}

TEST(cap_add_clamps) {
    SnowCap c(0, 200, 100, 9);
    c.addAt(100, 50);
    CHECK(c.heightAtX(100) <= SnowCap::kMaxHeight);
}

TEST(cap_corner_base_follows_rounded_edge) {
    SnowCap c(0, 200, 100, 4, 16);
    CHECK_NEAR(c.baseYAt(100), 100, 1e-4);
    CHECK_NEAR(c.baseYAt(16), 100, 1e-4);
    CHECK_NEAR(c.baseYAt(8), 102.144, 1e-2);   // 16 - sqrt(16^2 - 8^2)
    CHECK_NEAR(c.baseYAt(192), 102.144, 1e-2);
    CHECK_NEAR(c.baseYAt(0), 116, 1e-3);
}

TEST(cap_corner_keeps_snow_off_the_steep_part) {
    SnowCap c(0, 200, 100, 4, 16);
    CHECK(c.snowInset() > 3.f && c.snowInset() < 8.f);
    for (size_t i = 0; i < c.columns(); ++i) {
        float x = c.columnX(i);
        if (x <= c.snowInset() || x >= 200 - c.snowInset()) CHECK(c.height(i) == 0.f);
        if (x >= 24 && x <= 176) CHECK(c.height(i) >= 4.f);
    }
}

TEST(cap_corner_landing_cannot_pile_up_past_the_curve) {
    SnowCap c(0, 200, 100, 4, 16);
    for (int i = 0; i < 20; ++i) { c.addAt(2, 5); c.addAt(198, 5); }
    CHECK(c.heightAtX(2) == 0.f);
    CHECK(c.heightAtX(198) == 0.f);
}

TEST(cap_corner_refit_keeps_ends_clear) {
    SnowCap c(0, 400, 100, 4, 16);
    c.refit(0, 100, 100);  // narrowing compresses the old taper
    for (size_t i = 0; i < c.columns(); ++i) {
        float x = c.columnX(i);
        if (x <= c.snowInset() || x >= 100 - c.snowInset()) CHECK(c.height(i) == 0.f);
    }
}

TEST(cap_corner_radius_limited_by_width) {
    SnowCap c(0, 20, 100, 4, 16);
    CHECK_NEAR(c.cornerRadius(), 10, 1e-4);
}

TEST(cap_remove_keeps_a_thin_layer) {
    SnowCap c(0, 200, 100, 5);
    for (int i = 0; i < 100; ++i) c.removeAround(100, 20, 0.5f, 8.f);
    CHECK_NEAR(c.heightAtX(100), 8, 0.1);
}

// Biggest height difference between neighbour columns, away from the ends.
static float steepest(const SnowCap& c) {
    float worst = 0;
    for (size_t i = 20; i + 20 < c.columns(); ++i)
        worst = std::fmax(worst, std::fabs(c.height(i + 1) - c.height(i)));
    return worst;
}

TEST(cap_landing_makes_a_soft_heap_not_a_spike) {
    SnowCap c(0, 200, 100, 5);
    c.removeAround(100, 60, 0.8f);
    const float before = c.heightAtX(100), side = c.heightAtX(106);
    c.addAt(100, 3);
    CHECK(c.heightAtX(100) > before);
    CHECK(c.heightAtX(106) > side);  // neighbours get snow too
}

TEST(cap_settle_flattens_steep_snow_and_loses_none) {
    SnowCap c(0, 200, 100, 5);
    c.removeAround(100, 8, 1.0f);  // a narrow deep hole
    const float total = c.totalHeight(), steep = steepest(c);
    CHECK(steep > 2.f);
    for (int i = 0; i < 20; ++i) c.settle(100, 60);
    CHECK(steepest(c) < 1.5f);
    CHECK_NEAR(c.totalHeight(), total, 0.1);
}
