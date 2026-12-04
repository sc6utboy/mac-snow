# MacSnow

Snow rests on the title bars of your windows and on the Dock.
Move the cursor through it and it flies off; minimize or close a window and
its snow falls down, landing on whatever is below.

- No permissions needed (no Accessibility, no Screen Recording): it only reads
  window positions.
- Never takes clicks or focus: the overlay ignores the mouse.
- Idle cost is close to zero: no frames are drawn while nothing moves.

## Build

Requires macOS 13+, Xcode Command Line Tools and CMake 3.20+.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
open build/MacSnow.app
```

A ❄ appears in the menu bar: **Fresh Snow** brings back a full layer of snow,
**Quit MacSnow** quits.

Tests for the platform-free C++ core (they also build on Linux):

```bash
ctest --test-dir build --output-on-failure
```

## Layout

| Path | What it is |
|------|------------|
| `core/` | C++17 simulation, no Apple headers: geometry, snow caps, flakes, world, Dock size estimate |
| `mac/` | Objective-C++ AppKit shell: overlay windows, layers, window polling, mouse |
| `tests/` | Unit tests for `core/` |
| `docs/` | Design and implementation plan |

## How it stays cheap

- Window positions are polled 5 times a second (30 while a window is being
  dragged, for a second after it moves).
- Each snow cap is its own small layer, redrawn only when that cap changes.
- Loose flakes are tiny GPU-composited layers that share one image; animation
  runs at 30 fps and stops as soon as the last flake has landed or left the screen.

## Measuring

```bash
MACSNOW_BENCH=1 build/MacSnow.app/Contents/MacOS/MacSnow   # a fake window appears/vanishes every 2 s
MACSNOW_DEBUG=1 build/MacSnow.app/Contents/MacOS/MacSnow   # once a second: polls, mouse, frames, flakes
```

Measured on a MacBook (1470×956 pt): idle ≈ 0.2 % CPU; while snow keeps
falling non-stop (bench mode) ≈ 2–3 % for MacSnow plus ≈ 8 % for WindowServer.

## Known limits

- The Dock's real width is not readable without Accessibility permission, so
  it is estimated from Dock preferences (icon size and count).
- Snow on a window pushed right under the menu bar overlaps the bottom of the
  menu bar.
