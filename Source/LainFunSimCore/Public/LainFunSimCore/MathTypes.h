#pragma once

#include "LainFunSimCore/SimCoreExport.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lainfun {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;
inline constexpr float kHalfPi = 1.57079632679489661923f;
inline constexpr float kEpsilon = 1e-5f;

inline float ClampVal(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline int ClampInt(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline float LerpVal(float a, float b, float t) {
    return a + (b - a) * ClampVal(t, 0.0f, 1.0f);
}

inline float DegToRad(float deg) { return deg * (kPi / 180.0f); }
inline float RadToDeg(float rad) { return rad * (180.0f / kPi); }

inline float WrapAngle(float angle) {
    while (angle > kPi) angle -= kTwoPi;
    while (angle < -kPi) angle += kTwoPi;
    return angle;
}

inline float AngleDiff(float fromYaw, float toYaw) {
    return WrapAngle(toYaw - fromYaw);
}

inline float MoveAngleTowards(float currentYaw, float targetYaw, float maxDelta) {
    const float diff = AngleDiff(currentYaw, targetYaw);
    if (std::fabs(diff) <= maxDelta) {
        return WrapAngle(targetYaw);
    }
    return WrapAngle(currentYaw + (diff > 0.0f ? maxDelta : -maxDelta));
}

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float ix, float iy) : x(ix), y(iy) {}

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2 operator/(float s) const { return {x / s, y / s}; }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
    Vec2& operator*=(float s) { x *= s; y *= s; return *this; }

    float LengthSq() const { return x * x + y * y; }
    float Length() const { return std::sqrt(LengthSq()); }
    Vec2 Normalized() const {
        const float len = Length();
        return (len > kEpsilon) ? Vec2{x / len, y / len} : Vec2{0.0f, 0.0f};
    }

    static float Dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }
    static float DistanceSq(const Vec2& a, const Vec2& b) { return (a - b).LengthSq(); }
    static float Distance(const Vec2& a, const Vec2& b) { return (a - b).Length(); }
    static Vec2 Lerp(const Vec2& a, const Vec2& b, float t) {
        const float ct = ClampVal(t, 0.0f, 1.0f);
        return {a.x + (b.x - a.x) * ct, a.y + (b.y - a.y) * ct};
    }
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(float ix, float iy, float iz) : x(ix), y(iy), z(iz) {}
    constexpr Vec3(const Vec2& xy, float iz) : x(xy.x), y(xy.y), z(iz) {}

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }

    Vec2 XY() const { return {x, y}; }
    float LengthSq() const { return x * x + y * y + z * z; }
    float Length() const { return std::sqrt(LengthSq()); }
    Vec3 Normalized() const {
        const float len = Length();
        return (len > kEpsilon) ? Vec3{x / len, y / len, z / len} : Vec3{0.0f, 0.0f, 0.0f};
    }

    static float Dot(const Vec3& a, const Vec3& b) {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }
    static Vec3 Cross(const Vec3& a, const Vec3& b) {
        return {
            a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x
        };
    }
    static float DistanceSq(const Vec3& a, const Vec3& b) { return (a - b).LengthSq(); }
    static float Distance(const Vec3& a, const Vec3& b) { return (a - b).Length(); }
};

inline float YawFromDir(const Vec2& dir) {
    if (dir.LengthSq() < kEpsilon * kEpsilon) return 0.0f;
    return std::atan2(dir.y, dir.x);
}

inline Vec2 DirFromYaw(float yaw) {
    return {std::cos(yaw), std::sin(yaw)};
}

// Point-to-segment distance in 2D (for Match-up passing lane checks)
inline float PointToSegmentDistance2D(const Vec2& p, const Vec2& a, const Vec2& b, float* outT = nullptr) {
    const Vec2 ab = b - a;
    const float lenSq = ab.LengthSq();
    float t = 0.0f;
    if (lenSq > kEpsilon) {
        t = ClampVal(Vec2::Dot(p - a, ab) / lenSq, 0.0f, 1.0f);
    }
    if (outT) *outT = t;
    const Vec2 proj = a + ab * t;
    return Vec2::Distance(p, proj);
}

// Cross-platform deterministic xorshift64* PRNG (identical on Linux GCC & Windows MSVC)
class LAINFUNSIMCORE_API DeterministicRng {
public:
    explicit DeterministicRng(uint64_t seed = 0x5EED2027CAFEBABEULL)
        : state_(seed ? seed : 0x5EED2027CAFEBABEULL) {}

    void Reseed(uint64_t seed) {
        state_ = seed ? seed : 0x5EED2027CAFEBABEULL;
    }

    uint64_t NextU64() {
        uint64_t x = state_;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        state_ = x;
        return x * 0x2545F4914F6CDD1DULL;
    }

    // Uniform float in [0, 1)
    float NextUnit() {
        return static_cast<float>((NextU64() >> 40) & 0xFFFFFFULL) / 16777216.0f;
    }

    // Uniform float in [lo, hi]
    float NextRange(float lo, float hi) {
        return lo + (hi - lo) * NextUnit();
    }

    // Approximate standard normal in [-3, 3] using Irwin-Hall sum
    float NextNormalApprox() {
        float sum = 0.0f;
        for (int i = 0; i < 6; ++i) {
            sum += NextUnit();
        }
        return (sum - 3.0f) * 1.41421356f;
    }

    uint64_t State() const { return state_; }

private:
    uint64_t state_;
};

}  // namespace lainfun
