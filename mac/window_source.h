#pragma once
#import <AppKit/AppKit.h>

#include <optional>
#include <vector>

#include "dock_estimate.h"
#include "geometry.h"

// Height of the primary screen, used to flip Cocoa (bottom-left origin)
// coordinates into CG global coordinates (top-left origin).
CGFloat primaryScreenHeight();
snow::Rect cocoaToCG(NSRect r);
NSPoint cgToCocoaPoint(float x, float y);

// Normal app windows (layer 0) on screen, front to back, in CG coordinates.
// Needs no Screen Recording permission: only bounds are read.
std::vector<snow::WindowInfo> currentWindows();

// Dock preferences and running apps; cheap but not free, so call it every few
// seconds.
snow::DockPrefs readDockPrefs();

// Dock rect in CG coordinates, or nullopt if it is hidden. Its length is exact
// when the app has Accessibility permission (exact = true), estimated if not.
std::optional<snow::Rect> dockRect(const snow::DockPrefs& prefs, bool* exact = nullptr);

// Accessibility permission, used only to read the Dock's position and size.
bool accessibilityTrusted();
void requestAccessibility();  // shows the system prompt
