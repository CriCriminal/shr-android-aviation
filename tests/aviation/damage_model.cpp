// AVIATION: Cabeceras del port disponibles mediante -Icode/aviation.
#include "damage_model.hpp"

#include <cstdio>
#include <limits>

using namespace heli;

#define CHECK(expression) do { \
    if (!(expression)) { \
        std::fprintf(stderr, "Damage test failed at line %d: %s\n", __LINE__, #expression); \
        return 1; \
    } \
} while (false)

int main()
{
    constexpr auto landing = HullImpact::HardLanding;
    constexpr auto impact = HullImpact::Collision;
    CHECK(ImpactDamageFraction(landing, .8f, 1.0f) == 0.0f);
    CHECK(ImpactDamageFraction(landing, 2.5f, .8f) == 0.0f);
    CHECK(ImpactDamageFraction(impact, 5.0f, 1.0f) == 0.0f);
    CHECK(ImpactDamageFraction(impact, std::numeric_limits<float>::quiet_NaN(), 1.0f) == 0.0f);
    CHECK(ImpactDamageFraction(landing, 8.0f, 1.0f) > .15f);
    CHECK(ImpactDamageFraction(landing, 8.0f, .6f) > ImpactDamageFraction(landing, 8.0f, 1.0f));
    CHECK(ImpactDamageFraction(landing, 16.0f, 1.0f) == 1.0f);
    CHECK(ImpactDamageFraction(impact, 12.0f, 1.0f) > .15f);
    CHECK(ImpactDamageFraction(impact, 23.0f, 1.0f) == 1.0f);

    const float mainRotor = RotorStrikeDamageFraction(false, 1.0f);
    const float tailRotor = RotorStrikeDamageFraction(true, 1.0f);
    CHECK(mainRotor > tailRotor);
    CHECK(mainRotor > RotorStrikeDamageFraction(false, .35f));
    CHECK(HullDamageEffect(1.0f, false) == EngineDamageEffect::None);
    CHECK(HullDamageEffect(1.0f - tailRotor, false) == EngineDamageEffect::None);
    CHECK(HullDamageEffect(1.0f - mainRotor, false) == EngineDamageEffect::LightSmoke);
    CHECK(HullDamageEffect(1.0f - mainRotor - tailRotor, false) == EngineDamageEffect::MediumSmoke);
    CHECK(HullDamageEffect(0.0f, true) == EngineDamageEffect::Burning);
    CHECK(HullDamageEffect(.001f, false) == EngineDamageEffect::MediumSmoke);
    std::puts("Landing, collision, rotor damage, and engine effects passed.");
    return 0;
}
