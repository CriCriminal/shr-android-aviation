#pragma once
// Native Pure3D adaptation of Aviation/src/rotor_visuals.hpp.
#include "rotors.hpp"
#include <p3d/anim/pose.hpp>
#include <p3d/anim/compositedrawable.hpp>
#include <p3d/drawable.hpp>
#include <pddi/pddishade.hpp>

namespace aviation {
struct RotorLayout {
    rmt::Vector pivot;
    float radius = 0.f;
};

inline bool ReadRotorLayout(tPose* pose, std::array<RotorLayout, 2>& layout)
{
    if (!pose || pose->GetNumJoint() < 5) return false;
    for (int i = 0; i < 2; ++i) {
        auto* tip = pose->FindJoint(i ? "aviationTailTip" : "aviationMainTip");
        auto* hub = pose->FindJoint(i ? "tailRotor" : "mainRotor");
        if (!hub || !tip || tip->parent != hub || hub->parent != pose->GetJoint(0)) return false;
        const auto& offset = tip->objectMatrix.m[3];
        const float radius = std::hypot(offset[i], offset[2]);
        const auto& pivot = hub->objectMatrix.m[3];
        if (!std::isfinite(radius) || radius <= 0.f || !std::isfinite(pivot[0]) ||
            !std::isfinite(pivot[1]) || !std::isfinite(pivot[2])) return false;
        layout[i].pivot.Set(pivot[0], pivot[1], pivot[2]);
        layout[i].radius = radius;
    }
    return true;
}

inline void Spin(rmt::Matrix& world, float angle, bool tail)
{
    const float c = std::cos(angle);
    const float s = std::sin(angle) * (tail ? 1.f : -1.f);
    auto& axis = world.m[tail ? 1 : 0];
    for (int j = 0; j < 4; ++j) {
        const float a = axis[j], b = world.m[2][j];
        axis[j] = c * a + s * b;
        world.m[2][j] = c * b - s * a;
    }
}

class RotorDraw {
    using Element = tCompositeDrawable::DrawableElement;
    tPose::Joint* hub = nullptr;
    Element *blade = nullptr, *disc = nullptr;
    rmt::Matrix saved;
    bool bladeVisible = false, discVisible = false;

    static void Opacity(Element* node, int alpha, bool visible)
    {
        if (!node) return;
        node->SetVisibility(visible);
        if (auto* drawable = node->GetDrawable()) {
            tShaderIntBroadcast opacity(PDDI_SP_EMISSIVEALPHA, alpha);
            drawable->ProcessShaders(opacity);
        }
    }

public:
    RotorDraw(tCompositeDrawable* model, const heli::RotorState& rotor, bool tail)
    {
        auto* pose = model->GetPose();
        if (!pose || !pose->IsPoseReady()) return;
        blade = model->FindNode(tail ? "redheliTailRotorShape" : "redheliMainRotorShape");
        if (!blade) return;
        hub = pose->FindJoint(tail ? "tailRotor" : "mainRotor");
        if (!hub) return;
        disc = model->FindNode(tail ? "redheliTailBlurShape" : "redheliMainBlurShape");
        saved = hub->worldMatrix;
        Spin(hub->worldMatrix, rotor.angle, tail);
        bladeVisible = blade->IsVisible();
        discVisible = disc && disc->IsVisible();
        const int blur = disc ? int(rotor.Blur() * 255.f + .5f) : 0;
        Opacity(blade, 255 - blur, !rotor.broken && blur < 255);
        Opacity(disc, blur, !rotor.broken && blur > 0);
    }

    ~RotorDraw()
    {
        if (!hub) return;
        hub->worldMatrix = saved;
        Opacity(blade, 255, bladeVisible);
        Opacity(disc, 0, discVisible);
    }
    RotorDraw(const RotorDraw&) = delete;
    RotorDraw& operator=(const RotorDraw&) = delete;
};
} // namespace aviation
