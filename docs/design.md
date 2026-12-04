# MacSnow — design

## Intent
A small macOS utility: snow already lies on window title bars and on the Dock.
The cursor pushes the snow around; when a window is minimized or closed, the snow
on it falls off. Must be nearly free in CPU/GPU when idle.

## Goals
- Snow caps on the top edge (title bar) of every visible normal window and on top of the Dock.
- Cursor near a cap knocks flakes loose / pushes them aside.
- Window minimized/closed/hidden -> its cap turns into falling particles that drop off screen.
- Window moved/resized -> cap follows (re-fitted to new width).
- Idle cost ~0: no redraw, no frame timer when nothing is happening.

## Non-goals
- Snow falling from the sky continuously.
- Menu bar snow (maybe optional later).
- Windows/Linux support.

## Anti-goals
- Stealing clicks or focus from real apps.
- Requiring Accessibility or Screen Recording permissions. (Accessibility is
  optional since 2026-12-04, by the user's choice, only to read the Dock's size.)
- Noticeable battery drain.

## Approaches considered
1. **Overlay NSWindow + CGWindowList polling + C++ physics core (chosen).**
   Bounds-only window list needs no permissions; polling at 5 Hz is cheap.
2. Accessibility API (AXObserver) for exact minimize/close events — precise, but needs
   Accessibility permission and per-app observers. Rejected (anti-goal).
3. CAEmitterLayer only — cheap, but no control over interaction with cursor/caps. Rejected.

## Design
- **Language:** C++17 core (`snow_core`), Objective-C++ shell (AppKit + CoreGraphics). Build with CMake/clang.
- **Overlay:** one borderless transparent `NSWindow` per screen, `ignoresMouseEvents = YES`,
  level above normal windows, `canJoinAllSpaces | stationary | ignoresCycle`.
- **Window tracking:** timer at 200 ms reads `CGWindowListCopyWindowInfo(OnScreenOnly | ExcludeDesktopElements)`,
  layer 0 windows only, keyed by `kCGWindowNumber`. Disappeared -> collapse cap. Moved -> refit.
  Occlusion: a cap is drawn only on the exposed parts of the window's top edge (windows above clip it).
- **Dock:** rect = `screen.frame` minus `screen.visibleFrame` on the Dock side (bottom/left/right);
  hidden Dock -> no cap.
- **Cap model:** height-field per cap (1 column ≈ 2 pt), heights with smooth noise. Drawn as one
  filled path per cap.
- **Cursor:** `NSEvent addGlobalMonitorForEventsMatchingMask:mouseMoved` (+ local). If cursor within
  radius of a cap, lower nearby columns and spawn loose flakes with velocity from cursor movement.
- **Particles:** fixed pool (max ~3000), gravity + slight wind, removed when off screen or settle on
  a cap below (adds height).
- **Render loop:** `CVDisplayLink`/`NSTimer` at display rate only while active (particles alive or
  caps animating); stops after ~0.5 s of quiet. Drawing via CoreGraphics in a layer-backed NSView
  (switch to Metal later only if profiling says so).

## Left to the builder
- Exact visual tuning (cap max height, noise, flake size).
- Menu bar icon with Quit (minimal: status item with "Quit").
