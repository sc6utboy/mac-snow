#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace snow {

// A snow cap resting on a horizontal edge: a height field, one column every
// kColumnWidth points, heights grow upward (toward smaller y).
class SnowCap {
public:
    static constexpr float kColumnWidth = 2.f;
    static constexpr float kMaxHeight = 10.f;

    SnowCap(float x0, float x1, float edgeY, uint32_t seed);

    void refit(float x0, float x1, float edgeY);

    float x0() const { return x0_; }
    float x1() const { return x1_; }
    float edgeY() const { return edgeY_; }
    size_t columns() const { return h_.size(); }
    float height(size_t i) const { return h_[i]; }
    float columnX(size_t i) const;
    float heightAtX(float x) const;

    float removeAround(float x, float radius, float fraction);
    void addAt(float x, float amount);
    float totalHeight() const;

private:
    float x0_, x1_, edgeY_;
    std::vector<float> h_;
};

}  // namespace snow
