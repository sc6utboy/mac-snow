#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace snow {

// A snow cap resting on the top edge of a window or the Dock: a height field,
// one column every kColumnWidth points, heights grow upward (toward smaller y).
// With a corner radius the edge curves down at both ends; the snow follows the
// curve and thins out to nothing before it gets steep.
class SnowCap {
public:
    static constexpr float kColumnWidth = 2.f;
    static constexpr float kMaxHeight = 10.f;

    SnowCap(float x0, float x1, float edgeY, uint32_t seed, float cornerRadius = 0.f);

    void refit(float x0, float x1, float edgeY);

    float x0() const { return x0_; }
    float x1() const { return x1_; }
    float edgeY() const { return edgeY_; }
    // Radius actually used (never more than half the width).
    float cornerRadius() const;
    // Y of the edge outline at x: edgeY on the flat part, lower in the corners.
    float baseYAt(float x) const;
    // Distance from each end where no snow can rest.
    float snowInset() const;
    // How far below edgeY the snow reaches in the corners.
    float dropDepth() const { return baseYAt(x0_ + snowInset()) - edgeY_; }
    size_t columns() const { return h_.size(); }
    float height(size_t i) const { return h_[i]; }
    float columnX(size_t i) const;
    float heightAtX(float x) const;

    float removeAround(float x, float radius, float fraction);
    void addAt(float x, float amount);
    float totalHeight() const;

private:
    float taperAt(float x) const;  // 0..1, share of snow that can rest at x

    float x0_, x1_, edgeY_, radius_;
    std::vector<float> h_;
};

}  // namespace snow
