#import "scenery_draw.h"

#include <algorithm>
#include <cmath>

#include "pixel_tree.h"

namespace {

constexpr CGFloat kPixel = 3;  // side of one "art pixel", in points

// A transparent picture of the given size in points; y grows upward.
CGContextRef newPicture(CGFloat width, CGFloat height, CGFloat scale) {
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(
        nullptr, size_t(std::ceil(width * scale)), size_t(std::ceil(height * scale)), 8, 0, cs,
        kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host);
    CGColorSpaceRelease(cs);
    if (ctx) CGContextScaleCTM(ctx, scale, scale);
    return ctx;
}

CGImageRef finish(CGContextRef ctx) {
    CGImageRef img = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return img;
}

void fill(CGContextRef ctx, int red, int green, int blue) {
    CGContextSetRGBFillColor(ctx, red / 255.0, green / 255.0, blue / 255.0, 1);
}

void square(CGContextRef ctx, int column, int row) {
    CGContextFillRect(ctx, CGRectMake(column * kPixel, row * kPixel, kPixel, kPixel));
}

// The colours of the pixel art.
void setColour(CGContextRef ctx, uint8_t pixel) {
    switch (pixel) {
        case snow::kNeedleDark: fill(ctx, 14, 82, 66); break;
        case snow::kNeedle: fill(ctx, 28, 134, 84); break;
        case snow::kNeedleLight: fill(ctx, 72, 186, 104); break;
        case snow::kSnow: fill(ctx, 248, 252, 255); break;
        case snow::kSnowShade: fill(ctx, 168, 204, 244); break;
        case snow::kTrunk: fill(ctx, 150, 92, 52); break;
        case snow::kTrunkDark: fill(ctx, 98, 56, 36); break;
        case snow::kBulbRed: fill(ctx, 255, 74, 74); break;
        case snow::kBulbGold: fill(ctx, 255, 214, 64); break;
        case snow::kBulbBlue: fill(ctx, 86, 188, 255); break;
        case snow::kBulbRedDim: fill(ctx, 150, 46, 52); break;
        case snow::kBulbGoldDim: fill(ctx, 160, 124, 40); break;
        case snow::kBulbBlueDim: fill(ctx, 46, 104, 156); break;
    }
}

// ---------- The garland. Here y grows downward, like in snow::Garland. ----------

// The colours of the lamps: four shades of warm light.
const int kLamps[4][3] = {{255, 184, 92}, {255, 204, 128}, {255, 170, 78}, {255, 214, 148}};

// A radial gradient from `inner` to `outer` colour. Each is red, green, blue, alpha.
void radial(CGContextRef ctx, CGPoint centre, CGFloat radius, const CGFloat* inner,
            const CGFloat* outer) {
    const CGFloat colors[] = {inner[0], inner[1], inner[2], inner[3],
                              outer[0], outer[1], outer[2], outer[3]};
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGGradientRef fade = CGGradientCreateWithColorComponents(cs, colors, nullptr, 2);
    CGContextDrawRadialGradient(ctx, fade, centre, 0, centre, radius, 0);
    CGGradientRelease(fade);
    CGColorSpaceRelease(cs);
}

// Two thin strands twisted around each other.
void drawWire(CGContextRef ctx, const snow::Garland& g) {
    CGContextSetRGBStrokeColor(ctx, 0.13, 0.17, 0.14, 0.95);
    CGContextSetLineWidth(ctx, 1.1);
    for (CGFloat side : {-1.0, 1.0}) {
        CGContextMoveToPoint(ctx, g.knots.front(), snow::garlandWireY(g, g.knots.front()));
        for (CGFloat x = g.knots.front(); x <= g.knots.back(); x += 1.5)
            CGContextAddLineToPoint(ctx, x, snow::garlandWireY(g, float(x)) + side * std::sin(x * 0.3));
        CGContextStrokePath(ctx);
    }
}

// One small lamp: a soft halo, a dark holder and the glass, white hot inside.
void drawBulb(CGContextRef ctx, const snow::GarlandBulb& b, bool bright) {
    const int* c = kLamps[b.colour];
    const CGFloat r = c[0] / 255.0, g = c[1] / 255.0, bl = c[2] / 255.0;
    const CGFloat k = bright ? 1.0 : 0.4;  // a dimmed lamp still glows a little

    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, b.x, b.y);
    CGContextRotateCTM(ctx, b.tilt);  // from here the lamp hangs straight down

    const CGFloat clear[] = {r, g, bl, 0};
    const CGFloat wide[] = {r, g, bl, 0.28 * k}, near[] = {r, g, bl, 0.6 * k};
    const CGPoint middle = CGPointMake(0, 11.5);  // of the round glass
    radial(ctx, middle, 28, wide, clear);
    radial(ctx, middle, 15, near, clear);

    CGContextSetRGBFillColor(ctx, 0.16, 0.19, 0.17, 1);
    CGContextFillRect(ctx, CGRectMake(-2.5, 0, 5, 6));  // holder

    const CGRect glass = CGRectMake(middle.x - 6.5, middle.y - 6.5, 13, 13);
    CGContextAddEllipseInRect(ctx, glass);
    CGContextClip(ctx);
    const CGFloat shine = 0.55 + 0.45 * k;
    const CGFloat rim[] = {r * shine, g * shine, bl * shine, 1};
    const CGFloat white[] = {1.0, 0.98, 0.92, 1}, soft[] = {r, g, bl, 1};
    radial(ctx, middle, 7, bright ? white : soft, rim);
    CGContextRestoreGState(ctx);
}

}  // namespace

CGImageRef renderGarland(const snow::Garland& g, CGFloat width, int frame, CGFloat scale) {
    CGContextRef ctx = newPicture(width, snow::kGarlandHeight, scale);
    if (!ctx) return nullptr;
    CGContextTranslateCTM(ctx, 0, snow::kGarlandHeight);
    CGContextScaleCTM(ctx, 1, -1);

    // A thin shadow, so the wire reads on a light wallpaper too.
    CGContextSaveGState(ctx);
    CGColorRef shade = CGColorCreateSRGB(0, 0, 0, 0.35);
    CGContextSetShadowWithColor(ctx, CGSizeMake(0, -1 * scale), 2 * scale, shade);
    CGColorRelease(shade);
    drawWire(ctx, g);
    CGContextRestoreGState(ctx);

    for (const snow::GarlandBulb& b : g.bulbs) drawBulb(ctx, b, b.group != frame);
    return finish(ctx);
}

CGImageRef renderTree(const snow::Tree& tree, int lean, int frame, CGFloat scale, CGSize* size) {
    const int rows = std::max(12, int(tree.height / kPixel));
    const snow::PixelImage art =
        snow::makePixelTree(rows, tree.seed, lean, tree.tilt, tree.lights ? frame : -1);
    *size = CGSizeMake(art.width * kPixel, art.height * kPixel);
    CGContextRef ctx = newPicture(size->width, size->height, scale);
    if (!ctx) return nullptr;
    for (int y = 0; y < art.height; ++y)
        for (int x = 0; x < art.width; ++x) {
            if (art.at(x, y) == snow::kEmpty) continue;
            setColour(ctx, art.at(x, y));
            square(ctx, x, y);
        }
    return finish(ctx);
}

CGImageRef renderDrift(const snow::Rect& area, const std::vector<snow::Tree>& trees,
                       CGFloat scale) {
    CGContextRef ctx = newPicture(area.w, area.h, scale);
    if (!ctx) return nullptr;
    const int columns = int(area.w / kPixel) + 1;
    for (int c = 0; c < columns; ++c) {
        const int top = int(snow::driftHeight(c * kPixel, area.w) / kPixel);
        for (int r = 0; r <= top; ++r) {
            if (r == top) fill(ctx, 255, 255, 255);            // bright edge
            else if (r >= top * 2 / 3) fill(ctx, 236, 244, 255);
            else if (r >= top / 3) fill(ctx, 214, 230, 251);
            else fill(ctx, 188, 210, 244);                     // shade at the bottom
            if (r < top && (c * 37 + r * 91) % 29 == 0) fill(ctx, 255, 255, 255);  // sparkles
            square(ctx, c, r);
        }
    }
    // Shadows: the light comes from the left, so they fall to the right.
    fill(ctx, 150, 180, 228);
    for (const snow::Tree& t : trees) {
        const int foot = int(t.foot / kPixel), middle = int((t.x - area.x) / kPixel);
        const int reach = int(t.height * 0.3f / kPixel);
        for (int r = 0; r < 3; ++r)
            for (int c = middle - reach / 3 + 2 * r; c <= middle + reach - r; ++c)
                square(ctx, c, foot - r);
    }
    return finish(ctx);
}

CGImageRef renderAsciiHill(const snow::SceneryGroup& g, int frame, CGFloat scale) {
    CGContextRef ctx = newPicture(g.area.w, g.area.h, scale);
    if (!ctx) return nullptr;
    NSGraphicsContext* before = NSGraphicsContext.currentContext;
    NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:ctx
                                                                              flipped:NO];
    NSFont* font = [NSFont monospacedSystemFontOfSize:9 weight:NSFontWeightBold];
    NSArray<NSString*>* letters = @[ @".", @":", @"+", @"*", @"·", @"'" ];
    NSColor* colours[] = {[NSColor colorWithSRGBRed:0.95 green:0.98 blue:1.0 alpha:1],
                          [NSColor colorWithSRGBRed:0.62 green:0.80 blue:1.0 alpha:1],
                          [NSColor colorWithSRGBRed:0.82 green:0.76 blue:1.0 alpha:1]};
    constexpr CGFloat kCellW = 7, kCellH = 8;
    for (int c = 0; c * kCellW < g.area.w; ++c) {
        // The hill is highest at the screen edge and fades towards the middle.
        const CGFloat fromEdge = g.left ? c * kCellW : g.area.w - c * kCellW;
        const CGFloat t = fromEdge / g.area.w;
        const CGFloat ridge = (1 - t * t) * (112 + 14 * std::sin(c * 0.35) + 7 * std::sin(c * 0.9));
        for (int r = 0; r * kCellH < ridge; ++r) {
            const uint32_t mix = uint32_t(c * 73856093) ^ uint32_t(r * 19349663);
            // A slanted band of light walks across the hill from frame to frame.
            const bool bright = (c + r + frame * 2) % (kShimmerFrames * 2) < 2;
            const CGFloat alpha = bright ? 1.0 : 0.65 - 0.3 * (r * kCellH / ridge);
            [letters[mix % letters.count] drawAtPoint:NSMakePoint(c * kCellW, r * kCellH)
                                       withAttributes:@{
                NSFontAttributeName : font,
                NSForegroundColorAttributeName : [colours[mix % 3] colorWithAlphaComponent:alpha]
            }];
        }
    }
    NSGraphicsContext.currentContext = before;
    return finish(ctx);
}
