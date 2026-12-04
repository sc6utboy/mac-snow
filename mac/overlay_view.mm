#import "overlay_view.h"

#import <QuartzCore/QuartzCore.h>

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "snow_world.h"

namespace {
constexpr float kPadX = 2.f;                              // around a cap's bitmap
constexpr float kPadTop = 2.f;
constexpr float kPadBottom = 4.f;                         // room for the shadow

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

    CGMutablePathRef path = CGPathCreateMutable();
    for (const snow::Span& s : visible) {
        // Snow only rests between the insets, and its underside follows the
        // window outline (rounded corners included).
        const float a = std::max(s.x0, c.x0() + c.snowInset());
        const float b = std::min(s.x1, c.x1() - c.snowInset());
        if (b <= a) continue;
        const float step = snow::SnowCap::kColumnWidth;
        CGPathMoveToPoint(path, nullptr, a, c.baseYAt(a));
        for (float x = a; x < b; x += step)
            CGPathAddLineToPoint(path, nullptr, x, c.baseYAt(x) - c.heightAtX(x));
        CGPathAddLineToPoint(path, nullptr, b, c.baseYAt(b) - c.heightAtX(b));
        for (float x = b; x > a; x -= step)
            CGPathAddLineToPoint(path, nullptr, x, c.baseYAt(x));
        CGPathCloseSubpath(path);
    }
    // In the flipped context a positive height offset moves the shadow down.
    CGContextSetShadowWithColor(ctx, CGSizeMake(0, -1), 2.0,
                                [NSColor colorWithWhite:0 alpha:0.25].CGColor);
    CGContextSetRGBFillColor(ctx, 0.97, 0.98, 1.0, 0.96);
    CGContextAddPath(ctx, path);
    CGContextFillPath(ctx);
    CGPathRelease(path);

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
}

- (void)dealloc {
    if (_flakeImage) CGImageRelease(_flakeImage);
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
    for (const snow::Flake& f : _world->flakes()) {
        if (f.x < _screen.x - 4 || f.x > _screen.right() + 4 || f.y < _screen.y - 4 ||
            f.y > _screen.bottom() + 4)
            continue;
        CALayer* l;
        if (used < _flakeLayers.count) {
            l = _flakeLayers[used];
        } else {
            l = [CALayer layer];
            l.contents = (__bridge id)_flakeImage;
            l.contentsScale = _scale;
            [_flakeLayers addObject:l];
            [_flakesLayer addSublayer:l];
        }
        const CGFloat d = 2 * f.size;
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
