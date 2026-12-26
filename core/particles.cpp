#include "particles.h"

#include <cmath>

namespace snow {

namespace {
constexpr float kGravity = 400.f;   // pt/s^2
constexpr float kDrag = 2.f;        // 1/s, horizontal damping
constexpr float kMaxFall = 260.f;   // pt/s, terminal velocity for a soft look
constexpr float kWind = 18.f;       // pt/s^2, gentle sideways sway
// A snowflake is light: the air soon holds it at a steady speed. A bigger one
// looks nearer, so it falls faster, which gives the snow depth.
constexpr float kFlakeFall = 50.f;     // pt/s for the tiniest one
constexpr float kFallPerSize = 15.f;   // pt/s more for each point of size
constexpr float kAirGrip = 3.f;        // 1/s, how fast that speed is reached
constexpr float kFlutter = 45.f;       // pt/s^2, sway from side to side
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
    const float grip = 1.f - std::exp(-kAirGrip * dt);
    for (size_t i = 0; i < flakes_.size();) {
        Flake& f = flakes_[i];
        float sway;
        if (f.shape > 0) {  // snowflake
            f.vy += (kFlakeFall + kFallPerSize * f.size - f.vy) * grip;
            // Each one sways in its own rhythm: its angle shifts the sine.
            sway = kFlutter * std::sin(time_ * 1.3f + f.angle);
        } else {            // lump: heavy, keeps speeding up
            f.vy = std::fmin(f.vy + kGravity * dt, kMaxFall);
            sway = kWind * std::sin(time_ * 1.7f + f.x * 0.05f);
        }
        f.vx = f.vx * damp + sway * dt;
        f.angle += f.spin * dt;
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
