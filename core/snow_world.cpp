#include "snow_world.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace snow {

namespace {
constexpr float kMinWidth = 20.f;
constexpr float kMassVanishShare = 0.6f;
constexpr size_t kMassVanishMinWindows = 3;
// Cursor affects snow only in a band around the edge: as high above it as
// snow can be and 8 pt below it (top of the title bar).
constexpr float kCursorAbove = SnowCap::kMaxHeight + 2.f;
constexpr float kCursorBelow = 8.f;
// Landing tolerance below the edge. It must be more than a flake falls in one
// frame (260 pt/s * 1/20 s = 13 pt), or flakes skip over thin snow.
constexpr float kLandBelow = 14.f;
// Peak height of the heap a landed flake leaves. The whole heap holds about
// as much snow as the flake took away (kHeightPerFlake), so snow comes back.
constexpr float kLandAmount = 1.2f;
constexpr float kSkyLandAmount = 0.35f;  // snowfall builds up slowly, over minutes
constexpr float kSettleRadius = 40.f;  // how far around a hit snow may slide
// One loose flake stands for this much cap height. Every flake is a
// composited layer, so this sets the cost of an avalanche.
constexpr float kHeightPerFlake = 14.f;
// The cursor ploughs a furrow: it takes this share of the snow per move but
// always leaves a thin layer of kSweepKeep points.
constexpr float kSweepShare = 0.36f;  // per kSweepStep points of cursor travel
constexpr float kSweepStep = 12.f;
constexpr float kSweepKeep = 2.f;
constexpr int kMaxSweepSteps = 60;    // a cursor jump across screens is cut short
constexpr float kHeightPerClump = 18.f;  // swept snow that makes one clump
constexpr float kFlakeShare = 0.65f;     // share of pieces that are light snowflakes
// Snowfall: new snowflakes per second for every 1000 pt of screen width.
constexpr float kSnowfallRate = 10.f;
constexpr float kLimitUnderMenuBar = 14.f;  // a maximized window keeps this much
// The Dock's corner radius grows with its thickness.
constexpr float kDockCornerShare = 0.27f;

float dockCornerRadius(const Rect& dock) { return kDockCornerShare * std::min(dock.w, dock.h); }

bool sameSpans(const std::vector<Span>& a, const std::vector<Span>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].x0 != b[i].x0 || a[i].x1 != b[i].x1) return false;
    return true;
}

bool sameRect(const Rect& a, const Rect& b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

bool centerInAny(const std::vector<Rect>& areas, const Rect& r) {
    for (const Rect& a : areas)
        if (a.contains(r.x + r.w / 2, r.y + r.h / 2)) return true;
    return false;
}

bool inSpans(const std::vector<Span>& spans, float x) {
    for (const Span& s : spans)
        if (x >= s.x0 && x <= s.x1) return true;
    return false;
}
}  // namespace

SnowWorld::SnowWorld(size_t maxFlakes) : pool_(maxFlakes) {}

float SnowWorld::rand01() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return (rng_ >> 8) / float(1u << 24);
}

void SnowWorld::makeFlake(Flake& f) {
    f.shape = 1 + static_cast<int>(rand01() * kFluffShapes);
    const float r = rand01();
    f.size = 1.2f + 4.8f * r * r;  // many small (far) ones, few big (near) ones
    f.angle = rand01() * 6.28f;
    f.spin = (rand01() - 0.5f) * 1.2f;  // turns slowly, either way
}

void SnowWorld::maybeMakeFlake(Flake& f) {
    if (rand01() < kFlakeShare) makeFlake(f);
}

void SnowWorld::spawnSnowfall(float dt) {
    for (const Rect& screen : sky_) {
        skyDue_ += kSnowfallRate * screen.w / 1000.f * dt;
        for (; skyDue_ >= 1.f; skyDue_ -= 1.f) {
            Flake f;
            makeFlake(f);
            f.x = screen.x + rand01() * screen.w;
            f.y = screen.y - 8.f;  // just above the screen
            f.vy = 60.f;
            f.sky = true;
            if (!pool_.spawn(f)) return;
        }
    }
}

float SnowWorld::limitFor(const Rect& r) const {
    const float middle = r.x + r.w / 2;
    for (const Rect& a : workAreas_) {
        if (middle < a.x || middle >= a.right() || r.y < a.y - 40.f || r.y >= a.bottom()) continue;
        return std::clamp(r.y - a.y, kLimitUnderMenuBar, SnowCap::kMaxHeight);
    }
    return SnowCap::kMaxHeight;
}

void SnowWorld::setWorkAreas(std::vector<Rect> areas) {
    workAreas_ = std::move(areas);
    for (auto& [id, e] : caps_) {
        e.cap.setLimit(limitFor(e.bounds));
        markCapDirty(e.cap);
    }
}

bool SnowWorld::insideWindow(const Flake& f) const {
    for (const auto& [id, e] : caps_)
        if (e.bounds.contains(f.x, f.y)) return true;
    return false;
}

bool SnowWorld::syncWindows(const std::vector<WindowInfo>& frontToBack,
                            const SyncOptions& options) {
    bool changed = false;
    std::unordered_set<uint32_t> seen;
    for (size_t i = 0; i < frontToBack.size(); ++i) {
        const WindowInfo& w = frontToBack[i];
        if (w.id == kDockId || w.bounds.w < kMinWidth) continue;
        if (centerInAny(options.frozen, w.bounds)) continue;
        seen.insert(w.id);
        std::vector<Span> visible = exposedTopSpans(frontToBack, i, kMinWidth);
        auto it = caps_.find(w.id);
        if (it == caps_.end()) {
            caps_.emplace(w.id, Entry{w.bounds,
                                      SnowCap(w.bounds.x, w.bounds.right(), w.bounds.y, w.id,
                                              kWindowCornerRadius),
                                      std::move(visible)});
            caps_.at(w.id).cap.setLimit(limitFor(w.bounds));
            markCapDirty(caps_.at(w.id).cap);
            changed = true;
            continue;
        }
        Entry& e = it->second;
        if (!sameRect(e.bounds, w.bounds)) {
            markCapDirty(e.cap);
            e.cap.refit(w.bounds.x, w.bounds.right(), w.bounds.y);
            e.cap.setLimit(limitFor(w.bounds));
            e.bounds = w.bounds;
            markCapDirty(e.cap);
            changed = true;
        }
        if (!sameSpans(e.visible, visible)) {
            e.visible = std::move(visible);
            markCapDirty(e.cap);
            changed = true;
        }
    }

    size_t windowCount = 0;
    std::vector<uint32_t> vanished;
    for (const auto& [id, e] : caps_) {
        if (id == kDockId || centerInAny(options.frozen, e.bounds)) continue;
        ++windowCount;
        if (!seen.count(id)) vanished.push_back(id);
    }
    if (vanished.empty()) return changed;

    // Space switch / Mission Control: most windows leave at once. Remove the
    // snow quietly instead of burying the screen in an avalanche.
    const bool massVanish = windowCount >= kMassVanishMinWindows &&
                            vanished.size() >= kMassVanishShare * windowCount;
    const bool quiet = options.silent || massVanish;
    for (uint32_t id : vanished) {
        const Entry& e = caps_.at(id);
        markCapDirty(e.cap);
        if (!quiet) shatter(e);
        caps_.erase(id);
    }
    return true;
}

void SnowWorld::shatter(const Entry& e) {
    const SnowCap& c = e.cap;
    for (size_t i = 0; i < c.columns(); ++i) {
        float x = c.columnX(i);
        if (!inSpans(e.visible, x)) continue;
        float h = c.height(i);
        int n = static_cast<int>(h / kHeightPerFlake + rand01());
        for (int k = 0; k < n; ++k) {
            Flake f;
            f.x = x + (rand01() - 0.5f) * SnowCap::kColumnWidth;
            f.y = c.baseYAt(x) - rand01() * h;
            f.vx = (rand01() - 0.5f) * 30.f;
            f.vy = -rand01() * 40.f;
            f.size = 1.5f + rand01() * 1.5f;
            maybeMakeFlake(f);
            if (!pool_.spawn(f)) return;
        }
    }
}

bool SnowWorld::setDock(std::optional<Rect> dock) {
    auto it = caps_.find(kDockId);
    if (!dock || dock->w < kMinWidth) {
        if (it == caps_.end()) return false;
        markCapDirty(it->second.cap);
        caps_.erase(it);
        return true;
    }
    std::vector<Span> visible{{dock->x, dock->right()}};
    if (it == caps_.end()) {
        auto [nit, ok] = caps_.emplace(
            kDockId, Entry{*dock, SnowCap(dock->x, dock->right(), dock->y, kDockId,
                                          dockCornerRadius(*dock)),
                           std::move(visible)});
        nit->second.cap.setLimit(limitFor(*dock));
        markCapDirty(nit->second.cap);
        return true;
    }
    if (!sameRect(it->second.bounds, *dock)) {
        markCapDirty(it->second.cap);
        it->second.cap.refit(dock->x, dock->right(), dock->y);
        it->second.cap.setLimit(limitFor(*dock));
        it->second.bounds = *dock;
        it->second.visible = std::move(visible);
        markCapDirty(it->second.cap);
        return true;
    }
    return false;
}

void SnowWorld::onCursor(float x, float y, float dx, float dy) {
    const float travel = std::hypot(dx, dy);
    if (travel < 0.5f) return;
    // A fast cursor jumps far between two mouse events, so walk along its path
    // in short steps. The snow removed then depends on the distance, not on speed.
    const int steps = std::min(kMaxSweepSteps, static_cast<int>(std::ceil(travel / kSweepStep)));
    const float share = kSweepShare * std::min(1.f, travel / steps / kSweepStep);

    for (auto& [id, e] : caps_) {
        SnowCap& c = e.cap;
        float removed = 0.f, from = 0.f, to = 0.f;  // swept part of this cap
        for (int i = 1; i <= steps; ++i) {
            const float back = 1.f - float(i) / steps;
            const float px = x - dx * back, py = y - dy * back;
            const float above = c.edgeY() - py;
            if (above > kCursorAbove || above < -kCursorBelow) continue;
            if (!inSpans(e.visible, px)) continue;
            const float here = c.removeAround(px, kCursorRadius, share, kSweepKeep);
            if (here <= 0.f) continue;
            from = removed > 0.f ? std::min(from, px) : px;
            to = removed > 0.f ? std::max(to, px) : px;
            removed += here;
        }
        if (removed <= 0.f) continue;
        const float middle = (from + to) / 2, half = (to - from) / 2 + kCursorRadius;
        c.settle(middle, half + kSettleRadius);  // round off the dent's edges
        markDirty({middle - half - kSettleRadius, c.edgeY() - SnowCap::kMaxHeight - 2.f,
                   2.f * (half + kSettleRadius), SnowCap::kMaxHeight + c.dropDepth() + 4.f});

        const int n = static_cast<int>(removed / kHeightPerClump + rand01());
        for (int k = 0; k < n; ++k) {
            Flake f;
            f.x = std::clamp(from + rand01() * (to - from) + (rand01() - 0.5f) * kCursorRadius,
                             c.x0() + c.snowInset(), c.x1() - c.snowInset());
            f.y = c.baseYAt(f.x) - rand01() * 6.f;
            // Clumps tumble off the ledge: a push sideways and a small hop.
            f.vx = std::clamp(dx * 3.f, -250.f, 250.f) + (rand01() - 0.5f) * 60.f;
            f.vy = -10.f - 60.f * rand01();
            f.size = 2.f + rand01() * 3.5f;
            f.from = id;
            maybeMakeFlake(f);
            if (!pool_.spawn(f)) return;
        }
    }
}

bool SnowWorld::tryLand(Flake& f) {
    for (auto& [id, e] : caps_) {
        SnowCap& c = e.cap;
        if (id == f.from) continue;  // knocked off this cap: fall past it
        if (f.x < c.x0() + c.snowInset() || f.x > c.x1() - c.snowInset()) continue;
        const float base = c.baseYAt(f.x);
        if (f.y > base + kLandBelow) continue;
        if (f.y < base - c.heightAtX(f.x)) continue;
        if (!inSpans(e.visible, f.x)) continue;
        if (!c.addAt(f.x, f.sky ? kSkyLandAmount : kLandAmount)) return true;  // full: nothing to redraw
        c.settle(f.x, kSettleRadius);
        markDirty({f.x - kSettleRadius, c.edgeY() - SnowCap::kMaxHeight - 2.f, 2.f * kSettleRadius,
                   SnowCap::kMaxHeight + c.dropDepth() + 4.f});
        return true;
    }
    // Snowfall that drifted behind a window is not seen: drop it, save work.
    return f.sky && insideWindow(f);
}

bool SnowWorld::step(float dt) {
    spawnSnowfall(dt);
    const bool hadFlakes = pool_.alive() > 0;
    if (hadFlakes)
        pool_.step(dt, worldBottom_, [this](Flake& f) { return tryLand(f); });
    return hadFlakes || !sky_.empty();
}

std::optional<Rect> SnowWorld::takeDirtyRect() {
    std::optional<Rect> r = dirty_;
    dirty_.reset();
    return r;
}

void SnowWorld::markDirty(const Rect& r) {
    if (!dirty_) { dirty_ = r; return; }
    const float x0 = std::min(dirty_->x, r.x), y0 = std::min(dirty_->y, r.y);
    const float x1 = std::max(dirty_->right(), r.right());
    const float y1 = std::max(dirty_->bottom(), r.bottom());
    dirty_ = Rect{x0, y0, x1 - x0, y1 - y0};
}

void SnowWorld::markCapDirty(const SnowCap& c) {
    markDirty({c.x0() - 2.f, c.edgeY() - SnowCap::kMaxHeight - 4.f, c.x1() - c.x0() + 4.f,
               SnowCap::kMaxHeight + c.dropDepth() + 8.f});
}

void SnowWorld::clear() {
    for (const auto& [id, e] : caps_) markCapDirty(e.cap);
    for (const Flake& f : pool_.flakes()) markDirty({f.x - 4.f, f.y - 4.f, 8.f, 8.f});
    caps_.clear();
    pool_.clear();
}

void SnowWorld::forEachCap(const CapVisitor& fn) const {
    for (const auto& [id, e] : caps_) fn(id, e.cap, e.visible);
}

}  // namespace snow
