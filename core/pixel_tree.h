#pragma once
#include <cstdint>
#include <vector>

namespace snow {

// A pixel-art picture is a table of numbers; each number is a colour.
enum Pixel : uint8_t {
    kEmpty,
    kNeedleDark,
    kNeedle,
    kNeedleLight,
    kSnow,
    kSnowShade,
    kTrunk,
    kTrunkDark,
    kBulbRed,  // garland bulbs: three colours lit, the same three dimmed
    kBulbGold,
    kBulbBlue,
    kBulbRedDim,
    kBulbGoldDim,
    kBulbBlueDim,
};

struct PixelImage {
    int width = 0, height = 0;
    std::vector<uint8_t> cells;  // row by row, row 0 is the bottom one
    uint8_t at(int x, int y) const { return cells[size_t(y) * width + x]; }
};

// A snowy fir `height` pixels tall, lit from the left. `lean` -1, 0 or 1 bends
// it: the higher a row, the further it moves (used for swaying). `tilt` is how
// many pixels the top of a crookedly planted tree stands aside. `blink` is -1
// for no garland, otherwise the frame number: it decides which bulbs are lit.
PixelImage makePixelTree(int height, uint32_t seed, int lean, int tilt = 0, int blink = -1);

}  // namespace snow
