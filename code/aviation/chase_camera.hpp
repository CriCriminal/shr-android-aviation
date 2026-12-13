#pragma once

#include "flight_model.hpp"

namespace heli {

struct RotorSweep {
    Vec3 pivot;
    float radius;
};

struct ChaseLens {
    Vec3 aim;
    Vec3 worldUp;
    float horizontalFov;
    float aspect;
};

inline float CameraVectorLength(Vec3 value)
{
    return std::sqrt(Dot(value, value));
}

inline Vec3 CameraVectorScale(Vec3 value, float scale)
{
    return {value.x * scale, value.y * scale, value.z * scale};
}

inline Vec3 CameraVectorCross(Vec3 first, Vec3 second)
{
    return {first.y * second.z - first.z * second.y, first.z * second.x - first.x * second.z,
            first.x * second.y - first.y * second.x};
}

inline float TailFramingRadius(RotorSweep tail)
{
    // The vertical fin and its support usually extend beyond the blade disc.
    return 1.45f * tail.radius;
}

inline float RearComfortDistance(RotorSweep tail)
{
    // Keep at least 3.3 enclosure radii between the camera and tail hub in
    // a rear close-up, even when the game's aspect permits a tighter fit.
    return CameraVectorLength(tail.pivot) + 3.3f * TailFramingRadius(tail);
}

inline float PaddedChaseAperture(float horizontalFov)
{
    return std::tan(horizontalFov * .5f) * .88f;
}

inline bool TailFitsChaseFrame(Vec3 position, RotorSweep tail, const ChaseLens& lens)
{
    const Vec3 view{lens.aim.x - position.x, lens.aim.y - position.y, lens.aim.z - position.z};
    const float viewLength = CameraVectorLength(view);
    if (viewLength < .05f) return false;
    const auto forward = CameraVectorScale(view, 1.0f / viewLength);
    auto right = CameraVectorCross(lens.worldUp, forward);
    if (Dot(right, right) < .0001f) right = CameraVectorCross({0.0f, 0.0f, 1.0f}, forward);
    const float rightLength = CameraVectorLength(right);
    if (rightLength < .001f) return false;
    right = CameraVectorScale(right, 1.0f / rightLength);
    const auto up = CameraVectorCross(forward, right);

    const Vec3 tailOffset{tail.pivot.x - position.x, tail.pivot.y - position.y, tail.pivot.z - position.z};
    const float depth = Dot(forward, tailOffset);
    const float horizontal = PaddedChaseAperture(lens.horizontalFov);
    const float vertical = horizontal / lens.aspect;
    const float radius = TailFramingRadius(tail);
    return depth * horizontal >= std::abs(Dot(right, tailOffset)) + radius * std::hypot(1.0f, horizontal) &&
           depth * vertical >= std::abs(Dot(up, tailOffset)) + radius * std::hypot(1.0f, vertical);
}

inline float ChaseFramingRange(RotorSweep tail, const ChaseLens& lens)
{
    // Enclose the tail in a second sphere centered at the aim point for a
    // conservative reach at any orbit angle, including steep overhead views.
    const Vec3 fromAim{tail.pivot.x - lens.aim.x, tail.pivot.y - lens.aim.y, tail.pivot.z - lens.aim.z};
    const float vertical = PaddedChaseAperture(lens.horizontalFov) / lens.aspect;
    const float range = CameraVectorLength(lens.aim) +
                        (CameraVectorLength(fromAim) + TailFramingRadius(tail)) * std::hypot(1.0f, vertical) / vertical;
    return std::max(range, RearComfortDistance(tail));
}

inline float ChaseClearanceScale(Vec3 rod, RotorSweep main, RotorSweep tail, const ChaseLens& lens)
{
    const float length = CameraVectorLength(rod);
    if (!(length > .1f) || !std::isfinite(length)) return 1.0f;

    const auto direction = CameraVectorScale(rod, 1.0f / length);
    const float mainEdge = Dot(direction, main.pivot) + main.radius * std::hypot(direction.x, direction.z);
    const float tailEdge = Dot(direction, tail.pivot) + tail.radius * std::hypot(direction.y, direction.z);
    constexpr float nearPlaneClearance = .68f;
    const float clear = std::max(length, std::max(mainEdge, tailEdge) + nearPlaneClearance);
    const float horizontal = std::hypot(direction.x, direction.z);
    const float rear = -direction.z / std::max(horizontal, .08f);
    const float blend = std::clamp((rear - .22f) / .45f, 0.0f, 1.0f);
    if (blend == 0.0f) return clear / length;

    const float comfortable = std::max(clear, RearComfortDistance(tail));
    float framed = comfortable;
    if (!TailFitsChaseFrame(CameraVectorScale(direction, comfortable), tail, lens)) {
        float low = comfortable;
        framed = std::max(comfortable, ChaseFramingRange(tail, lens));
        for (int i = 0; i < 10; ++i) {
            const float distance = (low + framed) * .5f;
            if (TailFitsChaseFrame(CameraVectorScale(direction, distance), tail, lens)) framed = distance;
            else low = distance;
        }
    }
    const float rearWeight = blend * blend * (3.0f - 2.0f * blend);
    return (clear + rearWeight * (framed - clear)) / length;
}

} // namespace heli
