#include "snow_world.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace snow {

namespace {
constexpr float kMinWidth = 20.f;
constexpr float kMassVanishShare = 0.6f;
constexpr size_t kMassVanishMinWindows = 3;
// Cursor affects snow only in a band around the edge: up to 30 pt above it
// (where the snow is) and 8 pt below it (top of the title bar).
constexpr float kCursorAbove = 30.f;
constexpr float kCursorBelow = 8.f;
constexpr float kLandBelow = 6.f;   // landing tolerance below the edge
constexpr float kLandAmount = 2.f;  // height a landed flake adds
// One loose flake stands for this much cap height. Every flake is a
// composited layer, so this sets the cost of an avalanche.
constexpr float kHeightPerFlake = 6.f;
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
            markCapDirty(caps_.at(w.id).cap);
            changed = true;
            continue;
        }
        Entry& e = it->second;
        if (!sameRect(e.bounds, w.bounds)) {
            markCapDirty(e.cap);
            e.cap.refit(w.bounds.x, w.bounds.right(), w.bounds.y);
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
        markCapDirty(nit->second.cap);
        return true;
    }
    if (!sameRect(it->second.bounds, *dock)) {
        markCapDirty(it->second.cap);
        it->second.cap.refit(dock->x, dock->right(), dock->y);
        it->second.bounds = *dock;
        it->second.visible = std::move(visible);
        markCapDirty(it->second.cap);
        return true;
    }
    return false;
}

void SnowWorld::onCursor(float x, float y, float dx, float dy) {
    const float speed = std::hypot(dx, dy);
    if (speed < 0.5f) return;
    const float strength = std::min(1.f, speed / 12.f);

    for (auto& [id, e] : caps_) {
        SnowCap& c = e.cap;
        const float above = c.edgeY() - y;
        if (above > kCursorAbove || above < -kCursorBelow) continue;
        if (!inSpans(e.visible, x)) continue;

        float removed = c.removeAround(x, kCursorRadius, 0.35f * strength);
        if (removed <= 0.f) continue;
        markDirty({x - kCursorRadius, c.edgeY() - SnowCap::kMaxHeight - 2.f,
                   2.f * kCursorRadius, SnowCap::kMaxHeight + c.dropDepth() + 4.f});

        int n = std::max(1, static_cast<int>(removed / kHeightPerFlake));
        for (int k = 0; k < n; ++k) {
            Flake f;
            f.x = std::clamp(x + (rand01() - 0.5f) * kCursorRadius * 1.2f,
                             c.x0() + c.snowInset(), c.x1() - c.snowInset());
            f.y = c.baseYAt(f.x) - rand01() * 6.f;
            f.vx = std::clamp(dx * 4.f, -400.f, 400.f) + (rand01() - 0.5f) * 40.f;
            f.vy = std::max(-300.f, -std::fabs(dy) * 2.f - 20.f - 60.f * rand01());
            f.size = 1.5f + rand01() * 1.5f;
            if (!pool_.spawn(f)) return;
        }
    }
}

bool SnowWorld::tryLand(Flake& f) {
    for (auto& [id, e] : caps_) {
        SnowCap& c = e.cap;
        if (f.x < c.x0() + c.snowInset() || f.x > c.x1() - c.snowInset()) continue;
        const float base = c.baseYAt(f.x);
        if (f.y > base + kLandBelow) continue;
        if (f.y < base - c.heightAtX(f.x)) continue;
        if (!inSpans(e.visible, f.x)) continue;
        c.addAt(f.x, kLandAmount);
        markDirty({f.x - 4.f, c.edgeY() - SnowCap::kMaxHeight - 2.f, 8.f,
                   SnowCap::kMaxHeight + c.dropDepth() + 4.f});
        return true;
    }
    return false;
}

bool SnowWorld::step(float dt) {
    const bool hadFlakes = pool_.alive() > 0;
    if (hadFlakes)
        pool_.step(dt, worldBottom_, [this](Flake& f) { return tryLand(f); });
    return hadFlakes;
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
