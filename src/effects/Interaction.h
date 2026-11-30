#pragma once

#include <cstddef>
#include <vector>

namespace lwe {

// Native mouse interaction on the final image (pure logic, tested): ripples on click and a trail that
// follows the cursor. Coordinates in render pixels, top-left origin.

struct Ripple {
    float x = 0.0f;
    float y = 0.0f;
    float age = 0.0f;  // seconds
};

class RippleSet {
public:
    static constexpr size_t kMaxRipples = 8;
    static constexpr float kLifetime = 1.6f;

    void Add(float x, float y); // beyond kMaxRipples, the oldest one disappears
    void Advance(float seconds);
    void Clear() noexcept { ripples_.clear(); }
    const std::vector<Ripple>& Items() const noexcept { return ripples_; }
    bool Empty() const noexcept { return ripples_.empty(); }

private:
    std::vector<Ripple> ripples_;
};

struct TrailPoint {
    float x = 0.0f;
    float y = 0.0f;
    float age = 0.0f;
};

class CursorTrail {
public:
    static constexpr size_t kMaxPoints = 24;
    static constexpr float kLifetime = 0.45f;
    static constexpr float kMinSpacing = 3.0f; // pixels between two recorded points

    // Cursor position for this frame; `inside` false: no more new points (the trail fades).
    void Update(float x, float y, bool inside, float seconds);
    void Clear() noexcept { points_.clear(); }
    const std::vector<TrailPoint>& Points() const noexcept { return points_; }  // newest to oldest
    bool Empty() const noexcept { return points_.empty(); }

private:
    std::vector<TrailPoint> points_;
};

}  // namespace lwe
