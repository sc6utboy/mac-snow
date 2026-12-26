#include "test_main.h"
#include "garland.h"

TEST(garland_is_pinned_from_edge_to_edge) {
    const Garland g = layoutGarland(1470);
    CHECK(g.knots.size() == 8);  // seven swags
    CHECK_NEAR(g.knots.front(), 0, 1e-3);
    CHECK_NEAR(g.knots.back(), 1470, 1e-2);
}

TEST(garland_lights_hang_on_the_wire_in_three_groups) {
    const Garland g = layoutGarland(1470);
    int groups[kBulbGroups] = {};
    for (const GarlandBulb& b : g.bulbs) {
        CHECK_NEAR(b.y, garlandWireY(g, b.x), 1e-3);
        CHECK(b.tilt > -0.5f && b.tilt < 0.5f);
        ++groups[b.group];
    }
    for (int n : groups) CHECK(n > 10);
}

TEST(garland_sags_between_pins_and_fits_its_height) {
    const Garland g = layoutGarland(1470);
    CHECK(garlandWireY(g, g.knots[1] / 2) > garlandWireY(g, 0) + 10);
    for (const GarlandBulb& b : g.bulbs) CHECK(b.y + 40 <= kGarlandHeight);
}

TEST(garland_lights_cover_the_whole_width) {
    const Garland g = layoutGarland(1470);
    CHECK(g.bulbs.front().x < 20);
    CHECK(g.bulbs.back().x > 1450);
}

TEST(garland_on_a_narrow_screen_is_one_swag) {
    CHECK(layoutGarland(100).knots.size() == 2);
}
