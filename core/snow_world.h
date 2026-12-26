#pragma once
#include <functional>
#include <optional>
#include <unordered_map>
#include <vector>

#include "geometry.h"
#include "particles.h"
#include "snow_cap.h"

namespace snow {

struct SyncOptions {
    // Remove vanished windows' snow without an avalanche (Space switch).
    bool silent = false;
    // Screens hidden by fullscreen: their windows are neither added, updated
    // nor removed, so their snow comes back unchanged.
    std::vector<Rect> frozen;
};

// Platform-free snow simulation. Feed it window rects, the Dock rect and
// cursor moves; it keeps one snow cap per window top edge and a pool of
// loose flakes. Coordinates: CG global space (top-left origin, y down).
class SnowWorld {
public:
    static constexpr uint32_t kDockId = 0xFFFFFFFFu;
    static constexpr float kCursorRadius = 40.f;
    // Corner radius of standard macOS windows, in points.
    static constexpr float kWindowCornerRadius = 16.f;

    explicit SnowWorld(size_t maxFlakes = 3000);

    void setWorldBottom(float y) { worldBottom_ = y; }
    // Both return true if cap geometry changed (a cap appeared, moved,
    // got covered or vanished); snow moving on a cap does not count.
    bool syncWindows(const std::vector<WindowInfo>& frontToBack, const SyncOptions& options = {});
    bool setDock(std::optional<Rect> dock);
    void onCursor(float x, float y, float dx, float dy);

    // Snow falls from the top of these screens; an empty list: no snowfall.
    void setSnowfall(std::vector<Rect> screens) { sky_ = std::move(screens); }
    // The parts of the screens below the menu bar: snow grows less under it.
    void setWorkAreas(std::vector<Rect> areas);
    // Advances flakes. Returns true while anything moved or changed.
    bool step(float dt);
    // True while snow falls or flies (the frame timer must run).
    bool isActive() const { return pool_.alive() > 0 || !sky_.empty(); }
    // Area whose caps changed since the last call (needs one redraw), if any.
    std::optional<Rect> takeDirtyRect();
    bool takeDirty() { return takeDirtyRect().has_value(); }
    // Drops all caps and flakes without an avalanche; the next sync rebuilds
    // fresh caps.
    void clear();

    using CapVisitor = std::function<void(uint32_t id, const SnowCap&, const std::vector<Span>& visible)>;
    void forEachCap(const CapVisitor& fn) const;
    size_t capCount() const { return caps_.size(); }
    const std::vector<Flake>& flakes() const { return pool_.flakes(); }

private:
    struct Entry {
        Rect bounds;
        SnowCap cap;
        std::vector<Span> visible;
    };

    void shatter(const Entry& e);
    float rand01();
    void makeFlake(Flake& f);       // turns a piece into a light snowflake
    void maybeMakeFlake(Flake& f);  // does so for some of the pieces
    void spawnSnowfall(float dt);
    float limitFor(const Rect& bounds) const;  // how high snow may grow there
    bool insideWindow(const Flake& f) const;
    bool tryLand(Flake& f);
    void markDirty(const Rect& r);
    void markCapDirty(const SnowCap& c);

    std::unordered_map<uint32_t, Entry> caps_;
    ParticlePool pool_;
    float worldBottom_ = 4000.f;
    std::vector<Rect> sky_, workAreas_;
    float skyDue_ = 0.f;  // snowflakes the snowfall still has to add
    std::optional<Rect> dirty_;
    uint32_t rng_ = 0x12345678u;
};

}  // namespace snow
