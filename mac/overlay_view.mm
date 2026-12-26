#import "overlay_view.h"

#import <QuartzCore/QuartzCore.h>

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "snow_world.h"

namespace {
constexpr float kPadX = 4.f;                              // around a cap's bitmap
constexpr float kPadTop = 2.f;
constexpr float kPadBottom = 8.f;                         // overhang and shadow
constexpr float kGrainTile = 64.f;                        // size of the grain tile, pt

bool intersects(const snow::Rect& a, const snow::Rect& b) {
    return a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom();
}

snow::Rect capArea(const snow::SnowCap& c) {
    return {c.x0() - kPadX, c.edgeY() - snow::SnowCap::kMaxHeight - kPadTop,
            c.x1() - c.x0() + 2 * kPadX,
            snow::SnowCap::kMaxHeight + c.dropDepth() + kPadTop + kPadBottom};
}

bool sameRect(const snow::Rect& a, const snow::Rect& b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

// Snow grain: a small square of random light and dark specks. It is made once
// and then tiled over every cap, so the texture costs almost nothing.
CGImageRef grainTile() {
    static CGImageRef tile = nullptr;
    if (tile) return tile;
    const int px = 128;
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(nullptr, px, px, 8, 0, cs,
                                             kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    if (!ctx) return nullptr;
    uint32_t seed = 1;
    for (int i = 0; i < 600; ++i) {
        seed = seed * 1664525u + 1013904223u;  // simple random numbers
        const int x = (seed >> 8) % px, y = (seed >> 20) % px;
        const bool dark = i % 3 != 0;
        CGContextSetRGBFillColor(ctx, dark ? 0.60 : 1.0, dark ? 0.63 : 1.0, dark ? 0.68 : 1.0,
                                 dark ? 0.10 : 0.45);
        CGContextFillRect(ctx, CGRectMake(x, y, 2, 2));
    }
    tile = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return tile;
}

// The underside hangs a little over the window's edge in a soft wave.
float underY(const snow::SnowCap& c, float x) {
    return c.baseYAt(x) + 2.5f + 1.5f * std::sin((x - c.x0()) * 0.07f);
}

// Outline of the snow between a and b. `share` scales the height and `shift`
// moves the drifts sideways (both are used for the inner shadow).
void addDrift(CGMutablePathRef path, const snow::SnowCap& c, float a, float b, float share,
              float shift) {
    const float step = snow::SnowCap::kColumnWidth;
    // Where to read the height from: never past the end, there is no snow there.
    const float last = c.x1() - 30.f;
    auto topY = [&](float x) {
        const float from = std::min(x + shift, std::max(x, last));
        return c.baseYAt(x) - share * c.heightAtX(from);
    };
    CGPathMoveToPoint(path, nullptr, a, underY(c, a));
    for (float x = a; x < b; x += step) CGPathAddLineToPoint(path, nullptr, x, topY(x));
    CGPathAddLineToPoint(path, nullptr, b, topY(b));
    for (float x = b; x > a; x -= step) CGPathAddLineToPoint(path, nullptr, x, underY(c, x));
    CGPathCloseSubpath(path);
}

// Renders one cap (only its visible spans) into a bitmap the size of `area`.
CGImageRef renderCap(const snow::SnowCap& c, const std::vector<snow::Span>& visible,
                     const snow::Rect& area, CGFloat scale) {
    const size_t pw = size_t(std::ceil(area.w * scale)), ph = size_t(std::ceil(area.h * scale));
    if (!pw || !ph) return nullptr;
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(nullptr, pw, ph, 8, 0, cs,
                                             kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host);
    CGColorSpaceRelease(cs);
    if (!ctx) return nullptr;

    // Flip to y-down and to points, with the area's top-left at (0, 0).
    CGContextTranslateCTM(ctx, 0, ph);
    CGContextScaleCTM(ctx, scale, -scale);
    CGContextTranslateCTM(ctx, -area.x, -area.y);

    CGMutablePathRef body = CGPathCreateMutable();
    CGMutablePathRef shade = CGPathCreateMutable();
    for (const snow::Span& s : visible) {
        // Snow only rests between the insets (not on the steep corners).
        const float a = std::max(s.x0, c.x0() + c.snowInset());
        const float b = std::min(s.x1, c.x1() - c.snowInset());
        if (b <= a) continue;
        addDrift(body, c, a, b, 1.0f, 0.f);
        addDrift(shade, c, a, b, 0.65f, 70.f);
    }

    // 1. Solid snow with a thin shadow, so it is visible on white windows too.
    // In the flipped context a positive height offset moves the shadow down.
    CGContextSaveGState(ctx);
    CGContextSetShadowWithColor(ctx, CGSizeMake(0, -1), 3.0,
                                [NSColor colorWithSRGBRed:0.1 green:0.15 blue:0.3 alpha:0.35].CGColor);
    CGContextSetRGBFillColor(ctx, 0.925, 0.925, 0.92, 1.0);
    CGContextAddPath(ctx, body);
    CGContextFillPath(ctx);
    CGContextRestoreGState(ctx);

    CGContextAddPath(ctx, body);
    CGContextClip(ctx);  // everything below is painted only inside the snow
    // 2. A slightly darker inner drift gives depth.
    CGContextSetRGBFillColor(ctx, 0.855, 0.86, 0.87, 1.0);
    CGContextAddPath(ctx, shade);
    CGContextFillPath(ctx);
    // 3. Grain. The tile starts at the cap's corner, so it moves with the window.
    if (CGImageRef grain = grainTile())
        CGContextDrawTiledImage(ctx, CGRectMake(c.x0(), c.edgeY(), kGrainTile, kGrainTile), grain);
    CGPathRelease(body);
    CGPathRelease(shade);

    CGImageRef img = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return img;
}
// A soft white dot; every flake layer shows this same image, scaled.
CGImageRef makeFlakeImage(CGFloat scale) {
    const size_t px = size_t(8 * scale);
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(nullptr, px, px, 8, 0, cs,
                                             kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host);
    CGColorSpaceRelease(cs);
    if (!ctx) return nullptr;
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 0.92);
    CGContextFillEllipseInRect(ctx, CGRectMake(0.5, 0.5, px - 1.0, px - 1.0));
    CGImageRef img = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return img;
}
// A lumpy piece of snow: a few overlapping circles.
CGImageRef makeClumpImage(CGFloat scale) {
    const size_t px = size_t(16 * scale);
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(nullptr, px, px, 8, 0, cs,
                                             kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host);
    CGColorSpaceRelease(cs);
    if (!ctx) return nullptr;
    CGContextScaleCTM(ctx, scale, scale);
    // x, y, size of each circle inside the 16 x 16 square
    const CGRect parts[] = {{{1, 4}, {9, 9}}, {{6, 6}, {9, 8}}, {{4, 1}, {8, 8}}, {{5, 8}, {7, 7}}};
    CGContextSetShadowWithColor(ctx, CGSizeZero, 2.0,
                                [NSColor colorWithSRGBRed:0.1 green:0.15 blue:0.3 alpha:0.4].CGColor);
    CGContextBeginTransparencyLayer(ctx, nullptr);  // one shadow around the whole lump
    CGContextSetRGBFillColor(ctx, 0.93, 0.93, 0.93, 1);
    for (const CGRect& r : parts) CGContextFillEllipseInRect(ctx, r);
    CGContextEndTransparencyLayer(ctx);
    CGImageRef img = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return img;
}
}  // namespace

@implementation OverlayView {
    snow::Rect _screen;  // this screen in CG global coordinates
    CGFloat _scale;
    const snow::SnowWorld* _world;
    CALayer* _capsLayer;
    CALayer* _flakesLayer;
    std::unordered_map<uint32_t, snow::Rect> _capAreas;  // id -> area drawn
    NSMutableDictionary<NSNumber*, CALayer*>* _capLayers;
    NSMutableArray<CALayer*>* _flakeLayers;
    size_t _flakesShown;
    CGImageRef _flakeImage;  // one soft dot shared by every flake layer
    CGImageRef _clumpImage;  // and one lump shared by every big piece
}

- (void)dealloc {
    if (_flakeImage) CGImageRelease(_flakeImage);
    if (_clumpImage) CGImageRelease(_clumpImage);
}

- (instancetype)initWithScreenRect:(snow::Rect)screenCG
                             scale:(CGFloat)scale
                             world:(const snow::SnowWorld*)world {
    self = [super initWithFrame:NSMakeRect(0, 0, screenCG.w, screenCG.h)];
    if (self) {
        _screen = screenCG;
        _scale = scale;
        _world = world;
        _capLayers = [NSMutableDictionary dictionary];
        _flakeLayers = [NSMutableArray array];

        // Layer-hosting: the root layer has no contents, so no backing store.
        // Layers keep the native bottom-left origin (no geometryFlipped), so
        // bitmaps show upright; -localRect: converts from CG coordinates.
        CALayer* root = [CALayer layer];
        self.layer = root;
        self.wantsLayer = YES;

        _capsLayer = [CALayer layer];
        _flakesLayer = [CALayer layer];
        for (CALayer* l in @[ _capsLayer, _flakesLayer ]) {
            l.frame = root.bounds;
            l.autoresizingMask = kCALayerWidthSizable | kCALayerHeightSizable;
            [root addSublayer:l];
        }
    }
    return self;
}

// CG global rect -> this view's layer coordinates (origin bottom-left).
- (CGRect)localRect:(snow::Rect)r {
    return CGRectMake(r.x - _screen.x, _screen.h - (r.y - _screen.y) - r.h, r.w, r.h);
}
- (BOOL)isOpaque { return NO; }
- (NSView*)hitTest:(NSPoint)point { return nil; }

- (void)updateCapsChangedIn:(snow::Rect)changed {
    if (!_world) return;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];

    NSMutableSet<NSNumber*>* alive = [NSMutableSet set];
    _world->forEachCap([&](uint32_t capId, const snow::SnowCap& c,
                           const std::vector<snow::Span>& visible) {
        const snow::Rect area = capArea(c);
        if (!intersects(area, _screen)) return;
        NSNumber* key = @(capId);
        [alive addObject:key];

        CALayer* layer = _capLayers[key];
        auto known = _capAreas.find(capId);
        const bool moved = known == _capAreas.end() || !sameRect(known->second, area);
        if (!layer) {
            layer = [CALayer layer];
            layer.contentsScale = _scale;
            _capLayers[key] = layer;
            [_capsLayer addSublayer:layer];
        }
        if (moved)
            layer.frame = [self localRect:area];
        if (moved || intersects(area, changed)) {
            CGImageRef img = renderCap(c, visible, area, _scale);
            layer.contents = (__bridge id)img;
            if (img) CGImageRelease(img);
            _capAreas[capId] = area;
        }
    });

    for (NSNumber* key in _capLayers.allKeys) {
        if ([alive containsObject:key]) continue;
        [_capLayers[key] removeFromSuperlayer];
        [_capLayers removeObjectForKey:key];
        _capAreas.erase(key.unsignedIntValue);
    }
    [CATransaction commit];
}

- (void)updateFlakes {
    if (!_world) return;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];

    size_t used = 0;
    if (!_flakeImage) _flakeImage = makeFlakeImage(_scale);
    if (!_clumpImage) _clumpImage = makeClumpImage(_scale);
    for (const snow::Flake& f : _world->flakes()) {
        if (f.x < _screen.x - 4 || f.x > _screen.right() + 4 || f.y < _screen.y - 4 ||
            f.y > _screen.bottom() + 4)
            continue;
        CALayer* l;
        if (used < _flakeLayers.count) {
            l = _flakeLayers[used];
        } else {
            l = [CALayer layer];
            l.contentsScale = _scale;
            [_flakeLayers addObject:l];
            [_flakesLayer addSublayer:l];
        }
        const CGFloat d = 2 * f.size;
        // Big pieces are lumps, small ones are dots. Layers are reused.
        id image = (__bridge id)(f.size >= 2.5f ? _clumpImage : _flakeImage);
        if (l.contents != image) l.contents = image;
        if (l.bounds.size.width != d) l.bounds = CGRectMake(0, 0, d, d);
        l.position = CGPointMake(f.x - _screen.x, _screen.h - (f.y - _screen.y));
        if (l.hidden) l.hidden = NO;
        ++used;
    }

    if (used == 0) {
        // Snow settled: drop the pool so idle memory stays small.
        for (CALayer* l in _flakeLayers) [l removeFromSuperlayer];
        [_flakeLayers removeAllObjects];
    } else {
        for (size_t i = used; i < _flakesShown && i < _flakeLayers.count; ++i)
            _flakeLayers[i].hidden = YES;
    }
    _flakesShown = used;
    [CATransaction commit];
}

@end
