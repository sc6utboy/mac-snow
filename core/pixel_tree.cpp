#include "pixel_tree.h"

#include <algorithm>
#include <cmath>

namespace snow {

namespace {
constexpr int kTiers = 5;       // "skirts" of branches
constexpr float kSpread = 0.3f; // half-width of the widest tier, share of height
constexpr int kMaxLean = 2;     // pixels the top moves when the tree bends
constexpr int kStrands = 3;     // turns of the garland
constexpr int kBulbEvery = 5;   // pixels between bulbs
}  // namespace

PixelImage makePixelTree(int height, uint32_t seed, int lean, int tilt, int blink) {
    const int widest = static_cast<int>(height * kSpread);
    PixelImage img;
    img.width = 2 * (widest + kMaxLean + std::abs(tilt)) + 1;
    img.height = height;
    img.cells.assign(size_t(img.width) * height, kEmpty);
    const int middle = img.width / 2;

    // The same seed gives the same tree, so all bent frames match.
    auto random = [&seed] {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) / float(1u << 24);
    };
    // Where a row really is: tilted like a straight stick, bent by the wind.
    auto shifted = [&](int x, int y) {
        const float up = float(y) / height;
        return x + static_cast<int>(std::lround(tilt * up + lean * kMaxLean * up * up));
    };
    auto put = [&](int x, int y, Pixel colour) {
        x = shifted(x, y);
        if (x >= 0 && x < img.width && y >= 0 && y < height)
            img.cells[size_t(y) * img.width + x] = colour;
    };

    const int trunk = std::max(3, height / 9);
    for (int y = 0; y < trunk + 2; ++y) {
        put(middle - 1, y, kTrunk);
        put(middle, y, kTrunk);
        put(middle + 1, y, kTrunkDark);
    }

    // The crown, row by row from the top. Each tier widens downwards.
    const int crown = height - trunk;
    std::vector<int> halves(crown);
    for (int row = 0; row < crown; ++row) {
        const float t = float(row) / (crown - 1);            // 0 top, 1 bottom
        const float inTier = std::fmod(t * kTiers, 1.f);     // 0..1 inside a tier
        const float share = row == crown - 1 ? 1.f : 0.45f + 0.55f * inTier;
        halves[row] = static_cast<int>(std::lround(widest * (0.2f + 0.8f * t) * share));
    }
    halves[0] = 0;

    for (int row = 0; row < crown; ++row) {
        const int y = height - 1 - row, half = halves[row];
        const float inTier = std::fmod(float(row) / (crown - 1) * kTiers, 1.f);
        const int above = row > 0 ? halves[row - 1] : -1;
        const int below = row + 1 < crown ? halves[row + 1] : -1;
        for (int x = -half; x <= half; ++x) {
            const float side = half > 0 ? float(x) / half : 0.f;  // -1 left, 1 right
            // Light from the left; just under a tier there is its shadow.
            Pixel colour = side < -0.3f ? kNeedleLight : side > 0.35f ? kNeedleDark : kNeedle;
            if (inTier < 0.22f && row > 3) colour = kNeedleDark;
            const float r = random();
            if (r < 0.12f) colour = kNeedleDark;
            else if (r > 0.92f) colour = kNeedleLight;
            // Snow lies wherever nothing covers the branch from above...
            if (std::abs(x) > above - 1 && random() < 0.85f)
                colour = side > 0.35f ? kSnowShade : kSnow;
            // ...and under the outer ends it is in shadow.
            else if (std::abs(x) > below && std::abs(x) > 1)
                colour = kNeedleDark;
            put(middle + x, y, colour);
        }
    }
    put(middle, height - 1, kSnow);

    // The garland: slanted wires with bulbs, only where there are branches.
    if (blink >= 0) {
        // Paints a pixel if the tree is there.
        auto hang = [&](int x, int y, Pixel colour) {
            const int at = shifted(x, y);
            if (y >= trunk && y < height && at >= 0 && at < img.width && img.at(at, y) != kEmpty)
                put(x, y, colour);
        };
        int bulb = 0;
        for (int strand = 0; strand < kStrands; ++strand) {
            const int start = trunk + crown * (2 + 5 * strand) / 18;
            for (int x = -widest; x <= widest; ++x)  // the wire
                hang(middle + x, start + x / 3, kTrunkDark);
            for (int x = -widest + 1 + strand; x <= widest; x += kBulbEvery) {
                const bool lit = (bulb + blink) % 2 == 0;
                const Pixel colour = Pixel((lit ? kBulbRed : kBulbRedDim) + bulb % 3);
                for (int i = 0; i < 4; ++i)  // a bulb is 2 x 2 pixels
                    hang(middle + x + i % 2, start + x / 3 - i / 2, colour);
                ++bulb;
            }
        }
    }
    return img;
}

}  // namespace snow
