#pragma once
#include "flight_model.hpp"

namespace aviation {
inline heli::Controls FlightAxes(float pitch, float bank, float left, float right, float up, float down)
{
    const auto axis = [](float v) { return std::clamp(v, -1.f, 1.f); };
    return {axis(pitch), axis(bank), axis(right - left), axis(up - down)};
}

heli::Controls ReadFlightPad();
}
