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

constexpr float kEndTaper = 6.f;       // soft ends on a square edge
constexpr float kCornerInset = 0.3f;   // share of the radius left bare (~45 deg slope)

size_t sampleCount(float x0, float x1) {
    float width = std::max(0.f, x1 - x0);
    return static_cast<size_t>(std::max(1.f, std::round(width / SnowCap::kColumnWidth))) + 1;
}

}  // namespace

SnowCap::SnowCap(float x0, float x1, float edgeY, uint32_t seed, float cornerRadius)
    : x0_(x0), x1_(x1), edgeY_(edgeY), radius_(std::max(0.f, cornerRadius)),
      h_(sampleCount(x0, x1)) {
    constexpr int kKnotEvery = 8;
    for (size_t i = 0; i < h_.size(); ++i) {
        int k = static_cast<int>(i) / kKnotEvery;
        float t = smoothstep((i % kKnotEvery) / float(kKnotEvery));
        float v = hash01(seed, k) * (1.f - t) + hash01(seed, k + 1) * t;
        h_[i] = (4.f + 6.f * v) * taperAt(columnX(i));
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
    return smoothstep((d - inset) / (cornerRadius() - inset + kEndTaper));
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
            h_[i] = std::min(h_[i], kMaxHeight * taperAt(columnX(i)));
}

float SnowCap::removeAround(float x, float radius, float fraction) {
    float removed = 0.f;
    for (size_t i = 0; i < h_.size(); ++i) {
        float d = std::fabs(columnX(i) - x);
        if (d >= radius) continue;
        float dh = fraction * h_[i] * (1.f - d / radius);
        h_[i] -= dh;
        removed += dh;
    }
    return removed;
}

void SnowCap::addAt(float x, float amount) {
    if (h_.empty() || x < x0_ || x > x1_) return;
    float f = (x - x0_) / std::max(1e-3f, x1_ - x0_) * float(h_.size() - 1);
    size_t i = std::min(static_cast<size_t>(std::lround(f)), h_.size() - 1);
    const float limit = radius_ > 0.f ? kMaxHeight * taperAt(columnX(i)) : kMaxHeight;
    h_[i] = std::min(limit, h_[i] + amount);
}

float SnowCap::totalHeight() const {
    float s = 0.f;
    for (float h : h_) s += h;
    return s;
}

}  // namespace snow
