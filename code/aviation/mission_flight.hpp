#pragma once

#include "flight_model.hpp"

namespace heli {

inline bool FlightTurnNeedsBraking(Vec3 start, Vec3 corner, Vec3 next)
{
    const float inX = corner.x - start.x;
    const float inZ = corner.z - start.z;
    const float outX = next.x - corner.x;
    const float outZ = next.z - corner.z;
    const float legProduct = std::hypot(inX, inZ) * std::hypot(outX, outZ);
    return legProduct > .25f && inX * outX + inZ * outZ < .80f * legProduct;
}

inline bool FlightWaypointReached(const FlightFrame& frame, Vec3 target, bool brake)
{
    const float horizontal = std::hypot(target.x - frame.position.x, target.z - frame.position.z);
    const float speed = std::hypot(frame.velocity.x, frame.velocity.z);
    return horizontal <= (brake ? 3.0f : 5.5f) &&
           std::abs(target.y - frame.position.y) <= 2.5f &&
           (!brake || (speed <= 3.5f && std::abs(frame.velocity.y) <= 2.5f));
}

inline Controls FlyToWaypoint(const FlightFrame& frame, Vec3 target, Vec3 legStart, bool takeoff)
{
    const float dx = target.x - frame.position.x;
    const float dz = target.z - frame.position.z;
    const float range = std::hypot(dx, dz);
    const float speed = std::hypot(frame.velocity.x, frame.velocity.z);
    const float heading = std::atan2(frame.forward.x, frame.forward.z);
    const float legX = target.x - legStart.x;
    const float legZ = target.z - legStart.z;
    // Keep the nose steady while braking on a waypoint, including vertical legs.
    const float desiredHeading = range >= 12.0f ? std::atan2(dx, dz) :
        (std::hypot(legX, legZ) > .5f ? std::atan2(legX, legZ) : heading);
    const float yawError = std::remainder(desiredHeading - heading, 6.28318531f);
    const float yaw = std::clamp(1.65f * yawError - .38f * frame.angularVelocity.y, -1.0f, 1.0f);
    const float climb = std::clamp(.83f * (target.y - frame.position.y) - .30f * frame.velocity.y, -4.3f, 8.0f);
    const float collective = climb / (climb > 0.0f ? 9.0f : 5.7f);
    if (takeoff) return {0.0f, 0.0f, yaw, collective};

    const float targetSpeed = std::min(8.0f, .60f * range) * std::max(.35f, std::cos(yawError));
    const float ratio = range > .1f ? targetSpeed / range : 0.0f;
    const float drag = .19f + .005f * speed;
    const float ax = .98f * (dx * ratio - frame.velocity.x) + drag * dx * ratio;
    const float az = .98f * (dz * ratio - frame.velocity.z) + drag * dz * ratio;
    const float sinHeading = std::sin(heading);
    const float cosHeading = std::cos(heading);
    const float forward = ax * sinHeading + az * cosHeading;
    const float right = ax * cosHeading - az * sinHeading;
    return {std::clamp(forward / (forward < 0.0f ? 4.45f : 7.0f), -.9f, .9f),
            std::clamp(right / 7.5f, -.75f, .75f), yaw, collective};
}

inline Controls FinishMissionFlight(const FlightFrame& frame, Vec3 target, Vec3 approach, float elapsed)
{
    // Leave the aircraft in view during stock mission teardown. If the
    // finished actor is still in the world, settle it onto the loaded road.
    const bool landing = elapsed > 1.5f && std::isfinite(frame.ground) &&
                         std::abs(frame.position.y - frame.ground) < 145.0f;
    if (landing) target.y = frame.ground;
    auto controls = FlyToWaypoint(frame, target, approach, false);
    if (landing) controls.collective = std::min(controls.collective, -.18f);
    return controls;
}

} // namespace heli
