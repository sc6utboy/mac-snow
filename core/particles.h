#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace snow {

constexpr int kFluffShapes = 3;  // how many different snowflakes are drawn

struct Flake {
    float x = 0, y = 0, vx = 0, vy = 0, size = 1.5f;
    uint32_t from = 0;  // cap it was knocked off; it never lands back there
    int shape = 0;      // 0: a heavy lump, 1..kFluffShapes: a light snowflake
    float angle = 0, spin = 0;  // radians and radians per second
    bool sky = false;           // part of the snowfall: shown behind the windows
};

// Fixed-capacity flake pool. Removal is swap-with-last, so order is not stable.
class ParticlePool {
public:
    explicit ParticlePool(size_t capacity = 3000);

    bool spawn(const Flake& f);
    // tryLand is called for falling flakes; returning true removes the flake.
    void step(float dt, float worldBottom, const std::function<bool(Flake&)>& tryLand);
    void clear() { flakes_.clear(); }

    size_t alive() const { return flakes_.size(); }
    size_t capacity() const { return capacity_; }
    const std::vector<Flake>& flakes() const { return flakes_; }

private:
    size_t capacity_;
    std::vector<Flake> flakes_;
    float time_ = 0.f;
};

}  // namespace snow
