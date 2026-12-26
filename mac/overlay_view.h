#pragma once
#import <AppKit/AppKit.h>

#include <optional>

#include "geometry.h"

namespace snow { class SnowWorld; }

// Transparent, click-through, layer-hosting view covering one screen.
// Inputs are CG global coordinates (top-left origin, y down).
// It has no full-screen backing store: each snow cap is a small layer with
// its own bitmap, redrawn only when that cap changes, and each loose flake
// is a tiny layer showing one of a few shared images, so the GPU composites flakes
// and nothing is rasterized per frame.
@interface OverlayView : NSView
- (instancetype)initWithScreenRect:(snow::Rect)screenCG
                             scale:(CGFloat)scale
                             world:(const snow::SnowWorld*)world
                               sky:(BOOL)sky;  // YES: shows the snowfall only
// Adds, moves or removes cap layers to match the world, and redraws the caps
// that touch `changed` (CG global coordinates).
- (void)updateCapsChangedIn:(snow::Rect)changed;
// Moves flake layers to the world's flakes on this screen.
- (void)updateFlakes;
// The garland under the menu bar (sky view only). Redraws only when needed.
- (void)updateGarlandShown:(BOOL)shown;
// The trees beside the Dock (sky view only). Redraws only when they change.
- (void)updateScenery:(const std::optional<snow::Rect>&)dock shown:(BOOL)shown;
@end
