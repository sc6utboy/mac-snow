#import "overlay_view.h"

#import <QuartzCore/QuartzCore.h>

#include <algorithm>
#include <cmath>
#include <unordered_map>

#import "scenery_draw.h"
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
// The small pictures of flying snow. Each is drawn once and then shared by all
// the flake layers, so a thousand flakes cost no extra drawing.
constexpr int kLump = 0, kFirstFluff = 1;
constexpr int kPictures = kFirstFluff + snow::kFluffShapes;
constexpr CGFloat kSprite = 16;  // side of every picture, in points

// A round spot that is solid in the middle and fades to nothing at the edge.
void softSpot(CGContextRef ctx, CGFloat x, CGFloat y, CGFloat radius, CGFloat grey, CGFloat alpha) {
    const CGFloat colors[] = {grey, grey, grey, alpha,   // middle
                              grey, grey, grey, 0.0};    // edge
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGGradientRef fade = CGGradientCreateWithColorComponents(cs, colors, nullptr, 2);
    // "Before start" also fills the solid middle inside the small circle.
    CGContextDrawRadialGradient(ctx, fade, CGPointMake(x, y), radius * 0.25, CGPointMake(x, y),
                                radius, kCGGradientDrawsBeforeStartLocation);
    CGGradientRelease(fade);
    CGColorSpaceRelease(cs);
}

// Draws one picture: many soft spots scattered around the middle make an
// uneven tuft. A lump has more of them, packed densely.
CGImageRef makePicture(int which, CGFloat scale) {
    const size_t px = size_t(kSprite * scale);
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(nullptr, px, px, 8, 0, cs,
                                             kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host);
    CGColorSpaceRelease(cs);
    if (!ctx) return nullptr;
    CGContextScaleCTM(ctx, scale, scale);

    // A faint bluish shade, so that white snow is not lost on a white window.
    CGContextSetShadowWithColor(ctx, CGSizeZero, scale,
                                [NSColor colorWithSRGBRed:0.2 green:0.3 blue:0.5 alpha:0.35].CGColor);
    CGContextBeginTransparencyLayer(ctx, nullptr);

    const bool lump = which == kLump;
    uint32_t seed = 77u + which * 1013u;  // same picture at every start
    auto rand01 = [&seed] {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) / float(1u << 24);
    };
    const CGFloat middle = kSprite / 2;
    softSpot(ctx, middle, middle, lump ? 6.0 : 5.0, lump ? 0.92 : 1.0, 1.0);
    for (int i = 0; i < (lump ? 16 : 9); ++i) {
        const float angle = rand01() * 6.28f, away = rand01() * (lump ? 4.2f : 4.6f);
        const float radius = 1.2f + rand01() * (lump ? 2.0f : 1.6f);
        const float grey = lump ? 0.88f + 0.12f * rand01() : 1.0f;
        softSpot(ctx, middle + away * std::cos(angle), middle + away * std::sin(angle), radius,
                 grey, lump ? 0.95 : 0.75);
    }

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
    BOOL _sky;  // the view behind the windows: snowfall and trees, no caps
    std::vector<snow::SceneryGroup> _scenery;  // what is drawn now
    NSMutableArray<CALayer*>* _sceneryLayers;
    CALayer* _garland;
    snow::Rect _garlandArea;  // where the garland is drawn now
    CALayer* _capsLayer;
    CALayer* _flakesLayer;
    std::unordered_map<uint32_t, snow::Rect> _capAreas;  // id -> area drawn
    NSMutableDictionary<NSNumber*, CALayer*>* _capLayers;
    NSMutableArray<CALayer*>* _flakeLayers;
    size_t _flakesShown;
    CGImageRef _pictures[kPictures];  // the lump and the snowflakes
}

- (void)dealloc {
    for (CGImageRef picture : _pictures) CGImageRelease(picture);  // null is fine
}

- (instancetype)initWithScreenRect:(snow::Rect)screenCG
                             scale:(CGFloat)scale
                             world:(const snow::SnowWorld*)world
                               sky:(BOOL)sky {
    self = [super initWithFrame:NSMakeRect(0, 0, screenCG.w, screenCG.h)];
    if (self) {
        _screen = screenCG;
        _scale = scale;
        _world = world;
        _sky = sky;
        _capLayers = [NSMutableDictionary dictionary];
        _flakeLayers = [NSMutableArray array];
        _sceneryLayers = [NSMutableArray array];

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
    if (!_world || _sky) return;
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

// A layer with one or several ready pictures. Core Animation swaps them itself:
// the app does no work, and the screen changes only a few times a second.
- (CALayer*)addPictureLayer:(CGRect)frame
                     frames:(NSArray*)frames
                      every:(CFTimeInterval)step
                 startingAt:(CFTimeInterval)offset {
    CALayer* l = [CALayer layer];
    l.contentsScale = _scale;
    l.frame = frame;
    l.contents = frames.firstObject;
    if (frames.count > 1) {
        CAKeyframeAnimation* a = [CAKeyframeAnimation animationWithKeyPath:@"contents"];
        a.values = frames;
        a.calculationMode = kCAAnimationDiscrete;  // jumps, no blending in between
        a.duration = step * frames.count;
        a.repeatCount = HUGE_VALF;
        a.timeOffset = offset;
        a.removedOnCompletion = NO;
        [l addAnimation:a forKey:@"frames"];
    }
    [_capsLayer addSublayer:l];  // under the falling snow
    return l;
}

- (void)updateGarlandShown:(BOOL)shown {
    if (!_sky) return;
    snow::Rect wanted;
    if (shown) {
        // It hangs right under the menu bar, whatever its height on this screen.
        NSScreen* screen = self.window.screen;
        const float menuBar = NSMaxY(screen.frame) - NSMaxY(screen.visibleFrame);
        wanted = {_screen.x, _screen.y + menuBar, _screen.w, snow::kGarlandHeight};
    }
    if (sameRect(wanted, _garlandArea)) return;  // the usual case: nothing to do
    _garlandArea = wanted;

    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    [_garland removeFromSuperlayer];
    _garland = nil;
    if (wanted.w > 0) {
        const snow::Garland garland = snow::layoutGarland(wanted.w);
        NSMutableArray* frames = [NSMutableArray array];
        for (int i = 0; i < snow::kBulbGroups; ++i)
            [frames addObject:CFBridgingRelease(renderGarland(garland, wanted.w, i, _scale))];
        _garland = [self addPictureLayer:[self localRect:wanted] frames:frames every:0.7 startingAt:0];
    }
    [CATransaction commit];
}

- (void)updateScenery:(const std::optional<snow::Rect>&)dock shown:(BOOL)shown {
    if (!_sky) return;
    std::vector<snow::SceneryGroup> wanted;
    if (shown) wanted = snow::layoutScenery(_screen, dock);
    if (wanted == _scenery) return;  // the usual case: nothing to do
    _scenery = wanted;

    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    for (CALayer* l in _sceneryLayers) [l removeFromSuperlayer];
    [_sceneryLayers removeAllObjects];
    // Back to front: the text hills, the drift, the trees.
    std::vector<snow::Tree> trees;
    for (const snow::SceneryGroup& g : _scenery) {
        if (g.trees.empty()) continue;
        trees.insert(trees.end(), g.trees.begin(), g.trees.end());
        NSMutableArray* frames = [NSMutableArray array];
        for (int i = 0; i < kShimmerFrames; ++i)
            [frames addObject:CFBridgingRelease(renderAsciiHill(g, i, _scale))];
        [_sceneryLayers addObject:[self addPictureLayer:[self localRect:g.area]
                                                  frames:frames
                                                   every:0.45
                                              startingAt:0]];
    }
    for (const snow::SceneryGroup& g : _scenery) {
        if (!g.trees.empty()) continue;
        NSArray* still = @[ CFBridgingRelease(renderDrift(g.area, trees, _scale)) ];
        [_sceneryLayers addObject:[self addPictureLayer:[self localRect:g.area]
                                                  frames:still
                                                   every:0
                                              startingAt:0]];
    }
    for (const snow::Tree& t : trees) {
        // The sway: straight, right, straight, left.
        CGSize size = CGSizeZero;
        NSMutableArray* frames = [NSMutableArray array];
        const int leans[] = {0, 1, 0, -1};
        for (int i = 0; i < 4; ++i)
            [frames addObject:CFBridgingRelease(renderTree(t, leans[i], i, _scale, &size))];
        const CGRect r = CGRectMake(std::round(t.x - _screen.x - size.width / 2),
                                    std::round(t.foot), size.width, size.height);
        // Each tree starts at its own moment, so they do not move as one.
        [_sceneryLayers addObject:[self addPictureLayer:r
                                                  frames:frames
                                                   every:0.9
                                              startingAt:(t.seed % 7) * 0.5]];
    }
    [CATransaction commit];
}

- (void)updateFlakes {
    if (!_world) return;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];

    size_t used = 0;
    for (int i = 0; i < kPictures; ++i)
        if (!_pictures[i]) _pictures[i] = makePicture(i, _scale);
    for (const snow::Flake& f : _world->flakes()) {
        if (f.sky != bool(_sky)) continue;  // the other view shows it
        const float m = 2 * f.size + 2;  // a flake just off the screen still shows an edge
        if (f.x < _screen.x - m || f.x > _screen.right() + m || f.y < _screen.y - m ||
            f.y > _screen.bottom() + m)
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
        const CGFloat d = 2.6 * f.size;  // the soft edge takes part of the picture
        // Layers are reused, so set the picture, turn and brightness each time.
        const int which = f.shape > 0 ? kFirstFluff + f.shape - 1 : kLump;
        id image = (__bridge id)_pictures[which];
        if (l.contents != image) l.contents = image;
        l.affineTransform = CGAffineTransformMakeRotation(f.angle);
        // Small snowflakes look far away, so they are paler.
        l.opacity = f.shape > 0 ? std::min(0.95f, 0.45f + 0.12f * f.size) : 1.f;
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
