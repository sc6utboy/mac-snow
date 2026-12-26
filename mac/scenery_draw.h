#pragma once
#import <AppKit/AppKit.h>

#include <vector>

#include "garland.h"
#include "scenery.h"

// Pictures for the decorations. Each is drawn once; the caller releases it.

// One fir in pixel art. `lean` is -1, 0 or 1 (frames of the sway), `frame`
// numbers the frame (the garland blinks). `size` gets the size in points.
CGImageRef renderTree(const snow::Tree& tree, int lean, int frame, CGFloat scale, CGSize* size);

// The pixel drift along the bottom, with the shadows of `trees` on it.
CGImageRef renderDrift(const snow::Rect& area, const std::vector<snow::Tree>& trees, CGFloat scale);

// The garland that hangs under the menu bar, `width` x snow::kGarlandHeight
// points. In frame i (0..snow::kBulbGroups-1) the lights of group i are dim.
CGImageRef renderGarland(const snow::Garland& garland, CGFloat width, int frame, CGFloat scale);

// A far hill of snow made of text characters behind a corner group. The frames
// 0..kShimmerFrames-1 differ only in which characters are bright.
constexpr int kShimmerFrames = 4;
CGImageRef renderAsciiHill(const snow::SceneryGroup& group, int frame, CGFloat scale);
