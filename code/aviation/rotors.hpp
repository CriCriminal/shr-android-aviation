#pragma once
// Adapted from Aviation/src/heli.cpp, see LICENSE-Aviation-MIT.txt.
#include "flight_model.hpp"
#include <array>

namespace aviation {
constexpr float kStartupSeconds = 5.004f;
constexpr float kShutdownSeconds = 4.214f;
struct RotorDrive {
    std::array<heli::RotorState, 2> rotors{};
    std::array<float, 2> startupRpm{}, shutdownRpm{};
    bool engineRunning = false;
    bool destroyed = false;
    float engineElapsed = 0.f;

    void SetPower(bool running, float seconds)
    {
        if (engineRunning != running) {
            engineRunning = running;
            engineElapsed = 0.f;
            auto& snapshot = running ? startupRpm : shutdownRpm;
            for (size_t i = 0; i < rotors.size(); ++i) snapshot[i] = rotors[i].rpm;
        }
        engineElapsed = std::min(engineElapsed + seconds, kStartupSeconds + 1.f);
    }

    void Repair()
    {
        for (auto& rotor : rotors) {
            if (rotor.broken) rotor.rpm = 0.f;
            rotor.broken = false;
        }
        destroyed = false;
    }
};

inline bool UpdateRotors(RotorDrive& state, float power, float seconds)
{
    if (state.destroyed) return false;
    constexpr std::array<float, 2> idleRpm{.39f, .41f};
    constexpr std::array<float, 2> poweredRpm{.98f, 1.0f};
    constexpr std::array<float, 2> spinAtFull{6.2f, 24.0f};
    constexpr std::array<float, 2> acceleration{1.35f, 1.85f};
    const bool ready = state.engineRunning && state.engineElapsed >= kStartupSeconds;
    for (std::size_t i = 0; i < state.rotors.size(); ++i) {
        auto& rotor = state.rotors[i];
        if (rotor.broken) continue;
        if (ready) {
            const float target = idleRpm[i] + (poweredRpm[i] - idleRpm[i]) * power;
            rotor.Step(target, acceleration[i], spinAtFull[i], seconds);
        } else {
            if (state.engineRunning) {
                const float progress = state.engineElapsed / kStartupSeconds;
                rotor.rpm = state.startupRpm[i] + (idleRpm[i] - state.startupRpm[i]) *
                    heli::StartupRpmFraction(progress);
            } else {
                const float left = std::clamp(1.0f - state.engineElapsed / kShutdownSeconds, 0.0f, 1.0f);
                rotor.rpm = state.shutdownRpm[i] * left * left;
            }
            rotor.Advance(spinAtFull[i], seconds);
        }
    }
    return ready;
}

} // namespace aviation
