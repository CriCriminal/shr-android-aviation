#pragma once

#include <algorithm>
#include <cmath>

namespace heli {

// The PC world physics manager configures gravity to 1600 cm/s².
constexpr float kGravity = 16.0f;

struct Vec3 {
    float x;
    float y;
    float z;
};

struct Controls {
    float pitch;
    float bank;
    float yaw;
    float collective;
};

struct FlightFrame {
    Vec3 position;
    Vec3 up;
    Vec3 forward;
    Vec3 velocity;
    Vec3 angularVelocity;
    float ground;
    bool onSkids;
};

struct FlightCommand {
    bool active;
    Vec3 velocity;
    Vec3 angularVelocity;
};

struct RotorState {
    float rpm = 0.0f;
    float angle = 0.0f;
    bool broken = false;

    void Advance(float turnsPerSecond, float seconds)
    {
        angle = std::fmod(angle + 6.28318531f * turnsPerSecond * rpm * seconds, 6.28318531f);
    }

    void Step(float target, float acceleration, float turnsPerSecond, float seconds)
    {
        const float rate = target > rpm ? acceleration : .42f;
        rpm += ((broken ? 0.0f : target) - rpm) * (1.0f - std::exp(-rate * seconds));
        Advance(turnsPerSecond, seconds);
    }

    float Blur() const
    {
        const float t = std::clamp((rpm - .34f) / .44f, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }
};

inline float StartupRpmFraction(float progress)
{
    progress = std::clamp(progress, 0.0f, 1.0f);
    return progress * (.45f + .55f * progress);
}

inline float Approach(float value, float target, float change)
{
    return value + std::clamp(target - value, -change, change);
}

inline float Dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline float Damped(float current, float target, float response, float seconds)
{
    return current + (target - current) * (1.0f - std::exp(-response * seconds));
}

class FlightModel {
public:
    void Reset() { *this = {}; }

    bool IsFlying() const { return mFlying; }
    float Power() const { return mPower; }

    FlightCommand Step(const FlightFrame& frame, Controls input, float seconds,
                       bool mainBroken = false, bool tailBroken = false)
    {
        seconds = std::clamp(seconds, 0.0f, 0.066f);
        const bool groundKnown = std::isfinite(frame.ground) && std::abs(frame.position.y - frame.ground) < 145.0f;
        if (seconds == 0.0f) return {};
        if (!mFlying) {
            if (input.collective < .15f || mainBroken) return {};
            mFlying = true;
            mTakeoffHeight = frame.position.y;
            if (groundKnown) mRestClearance = std::clamp(frame.position.y - frame.ground, .30f, 1.60f);
        }
        const float floor = groundKnown ? frame.ground + mRestClearance : mTakeoffHeight - 1.0f;
        const float clearance = frame.position.y - floor;
        // A stable contact on a slope may sit higher than the takeoff suspension.
        const bool settled = groundKnown && frame.up.y > .85f && std::abs(frame.velocity.y) < .6f &&
            std::hypot(frame.velocity.x, frame.velocity.z) < 1.5f &&
            frame.position.y - frame.ground <= 1.6f;
        const bool contact = frame.onSkids && (clearance < .20f || settled);
        const bool descending = input.collective < -.15f || mainBroken;

        if (contact && (descending || input.collective <= .0f)) {
            mTouchdown += seconds;
            if (mTouchdown >= .22f && frame.velocity.y < .8f) {
                Reset();
                return {};
            }
        } else {
            mTouchdown = 0.0f;
        }

        const float liftRate = input.collective >= .0f ? 9.0f : 5.7f;
        // Start braking before the climb controller and the body run out of headroom.
        const float headroom = std::max(0.f, mTakeoffHeight + 90.f - frame.position.y);
        const float ceilingScale = std::min(headroom / 14.f, 1.f);
        // Brake early enough to dissipate descent speed before the skids
        // reach the terrain. The small minimum lets them settle into contact.
        const float landingSpeed = .20f + std::sqrt(3.5f * std::max(clearance - .14f, 0.0f));
        const float descentLimit = groundKnown ? std::min(liftRate, landingSpeed) : liftRate;
        const float targetClimb = input.collective * (input.collective > 0 ? liftRate * ceilingScale : descentLimit);
        mClimb = Approach(mClimb, targetClimb, (input.collective == 0.0f ? 5.7f : 5.15f) * seconds);
        mClimb = std::min(mClimb, headroom);
        mPower = Damped(mPower, contact ? std::clamp(mClimb / 2.2f, 0.0f, 1.0f) : 1.0f, 3.3f, seconds);

        Vec3 forward = frame.forward;
        const float length = std::hypot(forward.x, forward.z);
        forward = length > 0.05f ? Vec3{forward.x / length, 0.0f, forward.z / length} : Vec3{0.0f, 0.0f, 1.0f};
        const Vec3 right{forward.z, 0.0f, -forward.x};

        // The horizontal thrust follows the actual disc tilt. Drag bleeds off
        // speed when the pilot levels out and preserves momentum in a turn.
        const float authority = contact ? std::clamp(clearance * 4.0f, 0.0f, .2f) : 1.0f;
        const float thrust = mainBroken ? 0.0f : 17.5f * authority / std::max(frame.up.y, .60f);
        const float speed = std::hypot(frame.velocity.x, frame.velocity.z);
        const float drag = mainBroken ? .055f : .19f + .005f * speed;
        const float liftCompensation = kGravity * seconds;
        float vertical = frame.velocity.y;
        if (!mainBroken) {
            const float liftResponse = descending ? 5.6f : 4.0f;
            vertical = Damped(vertical, mClimb, liftResponse, seconds) + liftCompensation;
            if (contact && mClimb > 0.0f) {
                // Stock suspension absorbs tiny upwards velocities while the
                // skids carry weight. Build lift progressively until it unloads.
                vertical = std::max(vertical, mClimb + liftCompensation * mPower);
            }
            // Bound net ascent only. Gravity still needs compensation in a hover.
            vertical = std::min(vertical, liftCompensation + headroom);
        }
        const Vec3 velocity{
            frame.velocity.x + (frame.up.x * thrust - frame.velocity.x * drag) * seconds,
            vertical,
            frame.velocity.z + (frame.up.z * thrust - frame.velocity.z * drag) * seconds,
        };

        mPitch = Damped(mPitch, input.pitch * (input.pitch < 0.0f ? .25f : .39f) * authority, 2.8f, seconds);
        mBank = Damped(mBank, input.bank * .43f * authority, 2.8f, seconds);
        const float forwardTilt = Dot(frame.up, forward);
        const float rightTilt = Dot(frame.up, right);
        // The stock row matrices rotate +Y toward +Z about +X, and
        // +Y toward -X about +Z, so right banking takes negative roll.
        const float pitchGoal = std::clamp((mPitch - forwardTilt) * 3.1f, -.93f, .93f);
        const float rollGoal = std::clamp((rightTilt - mBank) * 3.1f, -1.05f, 1.05f);
        const float pitch = Damped(Dot(frame.angularVelocity, right), pitchGoal, 7.0f, seconds);
        const float roll = Damped(Dot(frame.angularVelocity, forward), rollGoal, 7.0f, seconds);
        const float yawGoal = tailBroken ? (.36f * input.yaw - 1.50f) * authority : input.yaw * .90f * authority;
        const float yaw = Damped(frame.angularVelocity.y, yawGoal, 4.6f, seconds);
        return {true, velocity, {pitch * right.x + roll * forward.x, yaw,
                                 pitch * right.z + roll * forward.z}};
    }

private:
    bool mFlying = false;
    float mTakeoffHeight = 0.0f;
    float mRestClearance = 0.83f;
    float mClimb = 0.0f;
    float mPitch = 0.0f;
    float mBank = 0.0f;
    float mPower = 0.0f;
    float mTouchdown = 0.0f;
};

} // namespace heli
