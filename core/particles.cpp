#include "particles.h"

#include <cmath>

namespace snow {

namespace {
constexpr float kGravity = 400.f;   // pt/s^2
constexpr float kDrag = 2.f;        // 1/s, horizontal damping
constexpr float kMaxFall = 260.f;   // pt/s, terminal velocity for a soft look
constexpr float kWind = 18.f;       // pt/s^2, gentle sideways sway
}  // namespace

ParticlePool::ParticlePool(size_t capacity) : capacity_(capacity) {
    flakes_.reserve(capacity);
}

bool ParticlePool::spawn(const Flake& f) {
    if (flakes_.size() >= capacity_) return false;
    flakes_.push_back(f);
    return true;
}

void ParticlePool::step(float dt, float worldBottom,
                        const std::function<bool(Flake&)>& tryLand) {
    time_ += dt;
    const float damp = std::exp(-kDrag * dt);
    for (size_t i = 0; i < flakes_.size();) {
        Flake& f = flakes_[i];
        f.vy = std::fmin(f.vy + kGravity * dt, kMaxFall);
        f.vx = f.vx * damp + kWind * std::sin(time_ * 1.7f + f.x * 0.05f) * dt;
        f.x += f.vx * dt;
        f.y += f.vy * dt;

        bool remove = f.y > worldBottom || (f.vy > 0 && tryLand(f));
        if (remove) {
            flakes_[i] = flakes_.back();
            flakes_.pop_back();
        } else {
            ++i;
        }
    }
}

}  // namespace snow
