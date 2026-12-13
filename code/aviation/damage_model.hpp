#pragma once

#include "flight_model.hpp"

namespace heli {

enum class HullImpact { HardLanding, Collision };

inline float ImpactDamageFraction(HullImpact kind, float speed, float upright)
{
    if (!std::isfinite(speed) || speed <= 0.0f) return 0.0f;
    const bool landing = kind == HullImpact::HardLanding;
    const float threshold = landing ? 3.6f : 5.2f;
    const float catastrophicSpeed = landing ? 14.5f : 22.0f;
    // A tilted skid or a nose strike dissipates the energy over less of the airframe.
    if (landing && std::isfinite(upright)) {
        speed *= 1.0f + .38f * (1.0f - std::clamp(upright, 0.0f, 1.0f));
    }
    const float severity = std::clamp((speed - threshold) / (catastrophicSpeed - threshold), 0.0f, 1.0f);
    return severity * severity;
}

inline float RotorStrikeDamageFraction(bool tail, float rpm)
{
    const float power = std::clamp(rpm, 0.0f, 1.0f);
    return tail ? .18f + .13f * power : .44f + .19f * power;
}

enum class EngineDamageEffect : int { None = -1, LightSmoke = 13, Burning = 14, MediumSmoke = 16 };

inline EngineDamageEffect HullDamageEffect(float health, bool destroyed)
{
    if (destroyed) return EngineDamageEffect::Burning;
    if (health <= .13f) return EngineDamageEffect::MediumSmoke;
    if (health < .40f) return EngineDamageEffect::LightSmoke;
    return EngineDamageEffect::None;
}

} // namespace heli
