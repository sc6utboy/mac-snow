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
