#include "test_main.h"
#include "snow_cap.h"

TEST(cap_initial_heights_in_range) {
    SnowCap c(0, 200, 100, 42);
    CHECK(c.columns() >= 99);
    for (size_t i = 0; i < c.columns(); ++i) {
        float x = c.columnX(i), h = c.height(i);
        CHECK(h >= 0.f && h <= 10.f);
        if (x >= 10 && x <= 190) CHECK(h >= 4.f);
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
    CHECK(c.heightAtX(100) <= 10.f);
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
