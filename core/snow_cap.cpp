#include "snow_cap.h"

#include <algorithm>
#include <cmath>

namespace snow {

namespace {

float hash01(uint32_t seed, int32_t k) {
    uint32_t h = seed * 0x9E3779B1u ^ static_cast<uint32_t>(k) * 0x85EBCA77u;
    h ^= h >> 15; h *= 0x2C1B3C6Du;
    h ^= h >> 12; h *= 0x297A2D39u;
    h ^= h >> 15;
    return (h & 0xFFFFFF) / float(0xFFFFFF);
}

float smoothstep(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

constexpr float kEndTaper = 10.f;      // soft ends on a square edge
constexpr float kCornerInset = 0.3f;   // share of the radius left bare (~45 deg slope)
constexpr float kHeapRadius = 22.f;    // half-width of the heap a flake leaves
// Steepest slope snow can hold: height difference of two neighbour columns
// (1.1 pt over 2 pt is about 30 degrees).
constexpr float kMaxStep = 1.1f;

// Bell shape: 1 in the middle, smoothly 0 at the edge. d is 0..radius.
float bell(float d, float radius) {
    const float t = d / radius;
    return t >= 1.f ? 0.f : (1.f - t * t) * (1.f - t * t);
}

// Smooth random value 0..1: a random number every `knot` columns,
// with a soft transition between neighbours.
float noise(uint32_t seed, size_t i, int knot) {
    int k = static_cast<int>(i) / knot;
    float t = smoothstep((i % knot) / float(knot));
    return hash01(seed, k) * (1.f - t) + hash01(seed, k + 1) * t;
}

size_t sampleCount(float x0, float x1) {
    float width = std::max(0.f, x1 - x0);
    return static_cast<size_t>(std::max(1.f, std::round(width / SnowCap::kColumnWidth))) + 1;
}

}  // namespace

SnowCap::SnowCap(float x0, float x1, float edgeY, uint32_t seed, float cornerRadius)
    : x0_(x0), x1_(x1), edgeY_(edgeY), radius_(std::max(0.f, cornerRadius)),
      seed_(seed), h_(sampleCount(x0, x1)) {
    // Wide smooth drifts (60 pt) plus a little unevenness (14 pt).
    for (size_t i = 0; i < h_.size(); ++i) {
        float drift = noise(seed, i, 30), ripple = noise(seed + 1, i, 7);
        h_[i] = kBaseHeight * (0.30f + 0.62f * drift + 0.08f * ripple) * taperAt(columnX(i));
    }
}

float SnowCap::cornerRadius() const {
    return std::min(radius_, std::max(0.f, (x1_ - x0_) / 2.f));
}

float SnowCap::snowInset() const { return cornerRadius() * kCornerInset; }

float SnowCap::baseYAt(float x) const {
    const float r = cornerRadius();
    const float d = std::clamp(std::min(x - x0_, x1_ - x), 0.f, r);
    const float k = r - d;
    return edgeY_ + r - std::sqrt(std::max(0.f, r * r - k * k));
}

float SnowCap::taperAt(float x) const {
    const float d = std::min(x - x0_, x1_ - x);
    const float inset = snowInset();
    // The square root makes the ends round, like a real drift, not a slope.
    return std::sqrt(smoothstep((d - inset) / (cornerRadius() - inset + kEndTaper)));
}

float SnowCap::columnX(size_t i) const {
    if (h_.size() < 2) return x0_;
    return x0_ + (x1_ - x0_) * float(i) / float(h_.size() - 1);
}

float SnowCap::heightAtX(float x) const {
    if (h_.size() < 2 || x < x0_ || x > x1_) return 0.f;
    float f = (x - x0_) / (x1_ - x0_) * float(h_.size() - 1);
    size_t i = std::min(static_cast<size_t>(f), h_.size() - 2);
    float t = f - float(i);
    return h_[i] * (1.f - t) + h_[i + 1] * t;
}

void SnowCap::refit(float x0, float x1, float edgeY) {
    std::vector<float> old = std::move(h_);
    h_.assign(sampleCount(x0, x1), 0.f);
    for (size_t i = 0; i < h_.size(); ++i) {
        float f = (h_.size() < 2 || old.size() < 2)
                      ? 0.f
                      : float(i) / float(h_.size() - 1) * float(old.size() - 1);
        size_t j = std::min(static_cast<size_t>(f), old.size() >= 2 ? old.size() - 2 : 0);
        float t = f - float(j);
        h_[i] = old.size() < 2 ? old[0] : old[j] * (1.f - t) + old[j + 1] * t;
    }
    x0_ = x0; x1_ = x1; edgeY_ = edgeY;
    if (radius_ > 0.f)
        for (size_t i = 0; i < h_.size(); ++i)
            h_[i] = std::min(h_[i], limitAt(i));
}

float SnowCap::removeAround(float x, float radius, float fraction, float keep) {
    float removed = 0.f;
    for (size_t i = 0; i < h_.size(); ++i) {
        float d = std::fabs(columnX(i) - x);
        if (d >= radius) continue;
        float spare = h_[i] - keep * taperAt(columnX(i));  // what may be swept off
        if (spare <= 0.f) continue;
        float dh = fraction * spare * bell(d, radius);  // a round dent, no V
        h_[i] -= dh;
        removed += dh;
    }
    return removed;
}

float SnowCap::limitAt(size_t i) const {
    // The highest snow can get is hilly too (same hills as a new cap), so a
    // long snowfall does not level everything into a flat slab.
    const float hills = kMaxHeight * (0.65f + 0.35f * noise(seed_, i, 30));
    const float limit = std::min(limit_, hills);
    return radius_ > 0.f ? limit * taperAt(columnX(i)) : limit;
}

size_t SnowCap::columnAt(float x) const {
    const float f = (x - x0_) / std::max(1e-3f, x1_ - x0_) * float(h_.size() - 1);
    const float last = float(h_.size() - 1);
    return static_cast<size_t>(std::lround(std::clamp(f, 0.f, last)));
}

void SnowCap::setLimit(float limit) {
    limit_ = std::clamp(limit, 0.f, kMaxHeight);
    for (size_t i = 0; i < h_.size(); ++i) h_[i] = std::min(h_[i], limitAt(i));
}

bool SnowCap::addAt(float x, float amount) {
    if (h_.empty() || x < x0_ || x > x1_) return false;
    bool added = false;
    const size_t end = columnAt(x + kHeapRadius);
    for (size_t i = columnAt(x - kHeapRadius); i <= end; ++i) {
        const float add = amount * bell(std::fabs(columnX(i) - x), kHeapRadius);
        const float next = std::min(limitAt(i), h_[i] + add);
        if (next > h_[i]) h_[i] = next, added = true;
    }
    return added;
}

void SnowCap::settle(float x, float radius) {
    if (h_.size() < 2) return;
    // Only the columns near x are checked, so this stays cheap on wide windows.
    const size_t from = columnAt(x - radius), to = columnAt(x + radius);
    for (int pass = 0; pass < 4; ++pass) {
        for (size_t i = from; i < to; ++i) {
            const size_t high = h_[i] > h_[i + 1] ? i : i + 1;
            const size_t low = high == i ? i + 1 : i;
            // Only what is too steep slides down; gentle dents stay.
            const float excess = h_[high] - h_[low] - kMaxStep;
            if (excess <= 0.f) continue;
            const float moved = std::max(0.f, std::min(excess / 2.f, limitAt(low) - h_[low]));
            h_[high] -= moved;
            h_[low] += moved;
        }
    }
}

float SnowCap::totalHeight() const {
    float s = 0.f;
    for (float h : h_) s += h;
    return s;
}

}  // namespace snow
