#include "test_main.h"
#include "pixel_tree.h"
#include "scenery.h"

static int count(const PixelImage& img, Pixel colour) {
    int n = 0;
    for (uint8_t c : img.cells) n += c == colour;
    return n;
}

// Middle of the painted pixels in one row.
static float rowCentre(const PixelImage& img, int y) {
    float sum = 0;
    int n = 0;
    for (int x = 0; x < img.width; ++x)
        if (img.at(x, y) != kEmpty) sum += x, ++n;
    return n ? sum / n : -1;
}

TEST(pixel_tree_has_needles_snow_and_a_trunk) {
    const PixelImage t = makePixelTree(56, 18, 0);
    CHECK(t.height == 56);
    CHECK(t.cells.size() == size_t(t.width) * 56);
    CHECK(count(t, kNeedle) > 50);
    CHECK(count(t, kSnow) > 20);
    CHECK(count(t, kTrunk) > 0);
    CHECK(t.at(t.width / 2, 0) == kTrunk);
    CHECK(t.at(t.width / 2, 55) == kSnow);  // the tip
}

TEST(pixel_tree_is_the_same_for_the_same_seed) {
    CHECK(makePixelTree(40, 5, 0).cells == makePixelTree(40, 5, 0).cells);
    CHECK(makePixelTree(40, 5, 0).cells != makePixelTree(40, 6, 0).cells);
}

TEST(pixel_tree_lean_bends_the_top_and_not_the_foot) {
    const PixelImage straight = makePixelTree(56, 18, 0), bent = makePixelTree(56, 18, 1);
    CHECK_NEAR(rowCentre(bent, 55) - rowCentre(straight, 55), 2, 1e-3);
    CHECK_NEAR(rowCentre(bent, 0), rowCentre(straight, 0), 1e-3);
}

TEST(drift_is_higher_in_the_corners_and_never_disappears) {
    CHECK(driftHeight(0, 1470) > driftHeight(735, 1470) + 8);
    for (float x = 0; x <= 1470; x += 5) CHECK(driftHeight(x, 1470) > 10);
}

static int bulbs(const PixelImage& img) {
    int n = 0;
    for (uint8_t c : img.cells) n += c >= kBulbRed;  // lit and dimmed
    return n;
}

TEST(pixel_tree_tilt_moves_the_top_aside) {
    const PixelImage straight = makePixelTree(56, 18, 0), tilted = makePixelTree(56, 18, 0, 3);
    const float a = rowCentre(straight, 55) - straight.width / 2;
    const float b = rowCentre(tilted, 55) - tilted.width / 2;
    CHECK_NEAR(b - a, 3, 1e-3);
}

TEST(pixel_tree_garland_is_optional_and_blinks) {
    CHECK(bulbs(makePixelTree(56, 18, 0)) == 0);
    const PixelImage one = makePixelTree(56, 18, 0, 0, 0), two = makePixelTree(56, 18, 0, 0, 1);
    CHECK(bulbs(one) > 10);
    CHECK(bulbs(one) == bulbs(two));  // the same bulbs, lit or not
    CHECK(one.cells != two.cells);  // other bulbs are lit
}
