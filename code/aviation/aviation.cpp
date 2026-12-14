#include "aviation.h"
#include "flight_model.hpp"
#include "rotor_visuals.hpp"
#include "damage_model.hpp"
#include "chase_camera.hpp"
#include "mission_flight.hpp"

#include <array>
#include <cstring>
#include <cstdio>
#include <string>
#include <SDL.h>
#include <SDL_system.h>
#include <radfile.hpp>
#include <android/log.h>
#include <worldsim/redbrick/vehicle.h>
#include <worldsim/redbrick/physicslocomotion.h>
#include "controls.hpp"
#include "rotoraudio.hpp"
#include <sound/soundmanager.h>
#include <input/touch/touchhudsystem.h>
#include <input/touch/touchinputmodemanager.h>
#include <simcommon/simstate.hpp>
#include <simcommon/simulatedobject.hpp>
#include <simcommon/simstatearticulated.hpp>
#include <simcollision/collisionobject.hpp>
#include <worldsim/redbrick/geometryvehicle.h>
#include <worldsim/coins/sparkle.h>
#include <ai/actor/intersectionlist.h>
#include <render/IntersectManager/IntersectManager.h>
#include <cheats/cheatinputsystem.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SimpsonsHitAndRun", __VA_ARGS__)

namespace aviation {
namespace {
struct Aircraft : RotorDrive {
    struct CollisionFlags {
        sim::CollisionObject* obj = nullptr;
        bool enabled = false, rays = false;
    };
    std::array<CollisionFlags, 3> collision{};
    std::array<RotorLayout, 2> layout{};
    std::array<float, 2> previousAngle{};
    bool layoutReady = false, exploded = false, wasVisible = false, measuredAirborne = false;
    float strikeTimer = 0.f, repairGrace = 0.f, contactGrace = 0.f;
    float previousDescent = 0.f, pendingDamage = 0.f, impactYaw = 0.f, impactPitch = 0.f;
    Vehicle* vehicle = nullptr;
    heli::FlightModel flight;
    heli::Controls controls{};
    float logElapsed = 0;
    bool piloted = false;
    bool missingGround = false;
};

std::array<Aircraft, 30> aircraft{};
RotorAudio audio;

const char* GameRoot()
{
    const char* mode = SDL_getenv("SHAR_STORAGE_MODE");
    return mode && std::strcmp(mode, "shared") == 0
        ? radGetAndroidSharedStoragePath() : SDL_AndroidGetExternalStoragePath();
}

Aircraft* Find(const Vehicle* vehicle)
{
    for (auto& state : aircraft)
        if (state.vehicle == vehicle) return &state;
    return nullptr;
}

heli::Vec3 Vector(const rmt::Vector& v)
{
    return {v.x, v.y, v.z};
}

// The game samples buttons once per frame, but can run several physics steps.
heli::Controls ReadControls()
{
    auto& hud = TouchHudSystem::GetInstance();
    if (hud.IsTouchControlsEditModeActive()) return {};
    if (TouchInputModeManager::GetInstance().IsGamepadMode()) return ReadFlightPad();
    const auto touch = [&hud](TouchActionId action) { return hud.GetFlightAction(action); };
    return FlightAxes(touch(TOUCH_ACTION_HELI_PITCH_FWD) - touch(TOUCH_ACTION_HELI_PITCH_BACK),
        touch(TOUCH_ACTION_HELI_BANK_RIGHT) - touch(TOUCH_ACTION_HELI_BANK_LEFT),
        touch(TOUCH_ACTION_HELI_YAW_LEFT), touch(TOUCH_ACTION_HELI_YAW_RIGHT),
        touch(TOUCH_ACTION_HELI_COLLECTIVE_UP), touch(TOUCH_ACTION_HELI_COLLECTIVE_DOWN));
}

bool CanDamageHull(Vehicle* v)
{
    return v->mVehicleCanSustainDamage && !v->IsVehicleDestroyed() &&
           !(v->IsUserDrivingCar() && GetCheatInputSystem()->IsCheatEnabled(CHEAT_ID_INVINCIBLE_CAR));
}

void DamageHull(Vehicle* v, float fraction)
{
    const float maxHealth = v->mDesignerParams.mHitPoints;
    if (CanDamageHull(v) && std::isfinite(maxHealth) && maxHealth > 0.f &&
        std::isfinite(fraction) && fraction >= .015f)
        v->TriggerDamage(maxHealth * fraction, fraction < 1.f);
}

void SyncEngineDamage(Vehicle* v)
{
    if (!v->mGeometryVehicle || !(v->mDesignerParams.mHitPoints > 0.f)) return;
    const auto effect = heli::HullDamageEffect(v->mHitPoints / v->mDesignerParams.mHitPoints,
                                                v->IsVehicleDestroyed());
    ParticleEnum::ParticleID particle = ParticleEnum::eNull;
    switch (effect) {
        case heli::EngineDamageEffect::LightSmoke: particle = ParticleEnum::eEngineSmokeLight; break;
        case heli::EngineDamageEffect::MediumSmoke: particle = ParticleEnum::eEngineSmokeMedium; break;
        case heli::EngineDamageEffect::Burning: particle = ParticleEnum::eEngineSmokeHeavy; break;
        default: break;
    }
    v->mGeometryVehicle->SetAviationSmoke(particle);
}

void ProcessHullContacts(Aircraft& state, float seconds, const heli::FlightFrame& frame)
{
    state.contactGrace = std::max(0.f, state.contactGrace - seconds);
    const float height = frame.position.y - frame.ground;
    if (state.measuredAirborne && frame.onSkids && height >= -.45f && height <= 2.25f &&
        state.contactGrace == 0.f) {
        state.pendingDamage = std::max(state.pendingDamage, heli::ImpactDamageFraction(
            heli::HullImpact::HardLanding, state.previousDescent, frame.up.y));
    }
    state.measuredAirborne = !frame.onSkids;
    state.previousDescent = frame.onSkids ? 0.f : std::max(0.f, -frame.velocity.y);
    if (state.pendingDamage >= .015f) {
        DamageHull(state.vehicle, state.pendingDamage);
        state.contactGrace = .32f;
    }
    state.pendingDamage = 0.f;
}

void CheckRotorStrikes(Aircraft& state, float seconds, const rmt::Vector& velocity)
{
    auto* v = state.vehicle;
    if (!CanDamageHull(v)) return;
    if (state.repairGrace > 0.f) {
        state.repairGrace -= seconds;
        return;
    }
    // Ignore stationary contact, vertical takeoff and slow manoeuvres near walls.
    const float speedSq = velocity.x * velocity.x + velocity.z * velocity.z;
    if (!state.flight.IsFlying() || !v->mAirBorn || speedSq < 4.f) return;
    state.strikeTimer += seconds;
    if (state.strikeTimer < .085f) return;
    state.strikeTimer = 0.f;
    if (!state.layoutReady && v->mGeometryVehicle)
        state.layoutReady = ReadRotorLayout(v->mGeometryVehicle->GetP3DPose(), state.layout);
    if (!state.layoutReady) return;
    constexpr float pi = 3.14159265f;
    for (int i = 0; i < 2; ++i) {
        auto& rotor = state.rotors[i];
        const float previous = state.previousAngle[i];
        state.previousAngle[i] = rotor.angle;
        if (rotor.broken || rotor.rpm < .27f) continue;
        const auto& layout = state.layout[i];
        rmt::Vector center = layout.pivot;
        center.Transform(v->mTransform);
        IntersectionList rays;
        rays.FillIntersectionListStatics(center, layout.radius + 1.2f);
        if (AboveFences(v)) rays.ClearFencePieces();
        const float sweep = std::fmod(rotor.angle - previous + 2.f*pi, 2.f*pi);
        const int count = rotor.rpm > .46f ? 12 : 6;
        for (int ray = 0; ray < count; ++ray) {
            const float phase = count == 12 ? rotor.angle + 2.f*pi*ray/count :
                previous + sweep*(ray/2 + 1)/3.f + pi*(ray%2);
            rmt::Vector end = layout.pivot;
            (i ? end.y : end.x) += std::cos(phase) * layout.radius;
            end.z += std::sin(phase) * layout.radius;
            end.Transform(v->mTransform);
            rmt::Vector impact;
            if (!rays.TestIntersectionStatics(center, end, &impact)) continue;
            // An intact aircraft can brush a wall without losing lift. Limit repeated hits.
            if (speedSq < 144.f || v->mHitPoints > .10f * v->mDesignerParams.mHitPoints) {
                DamageHull(v, heli::RotorStrikeDamageFraction(i != 0, rotor.rpm));
                state.strikeTimer = -.915f;
                return;
            }
            rotor.broken = true;
            state.impactYaw -= i ? 2.45f : 3.25f;
            state.impactPitch -= i ? 1.7f : .35f;
            GetSparkleManager()->AddSparks(impact, velocity, i ? .7f : 1.f);
            DamageHull(v, heli::RotorStrikeDamageFraction(i != 0, rotor.rpm));
            LOGI("Aviation rotor strike: %s", i ? "tail" : "main");
            if (v->IsVehicleDestroyed()) return;
            break;
        }
    }
}

void UpdateWreck(Aircraft& state)
{
    auto* v = state.vehicle;
    const bool exploded = v->IsVehicleDestroyed() && v->mAlreadyPlayedExplosion;
    if (!exploded && !state.exploded) return;
    if (!state.exploded) state.wasVisible = v->mDrawVehicle;
    v->mDrawVehicle = !exploded && state.wasVisible;
    for (auto* body : {v->mSimStateArticulatedInCar, v->mSimStateArticulatedOutOfCar,
                       v->mSimStateArticulated}) {
        auto* obj = body ? body->GetCollisionObject() : nullptr;
        if (!obj) continue;
        if (exploded) {
            for (auto& entry : state.collision) {
                if (entry.obj == obj) break;
                if (!entry.obj) {
                    entry = {obj, obj->GetCollisionEnabled(), obj->GetRayCastingEnabled()};
                    break;
                }
            }
            obj->SetCollisionEnabled(false);
            obj->SetRayCastingEnabled(false);
        } else {
            for (const auto& entry : state.collision) {
                if (entry.obj != obj) continue;
                obj->SetCollisionEnabled(entry.enabled);
                obj->SetRayCastingEnabled(entry.rays);
            }
        }
    }
    if (!exploded) state.collision = {};
    state.exploded = exploded;
}

} // namespace

void DisplayRotors(Vehicle* vehicle, tCompositeDrawable* model)
{
    const auto* state = Find(vehicle);
    if (!state) {
        model->Display();
        return;
    }
    RotorDraw mainDraw(model, state->rotors[0], false);
    RotorDraw tailDraw(model, state->rotors[1], true);
    model->Display();
}

void RecordImpact(Vehicle* vehicle, float impulseSpeed, float closingSpeed, bool landing)
{
    auto* state = Find(vehicle);
    if (!state || state->contactGrace > 0.f || impulseSpeed < .95f || !CanDamageHull(vehicle)) return;
    const auto kind = landing ? heli::HullImpact::HardLanding : heli::HullImpact::Collision;
    state->pendingDamage = std::max(state->pendingDamage, heli::ImpactDamageFraction(
        kind, std::max(closingSpeed, impulseSpeed), vehicle->mVehicleUp.y));
}

void RepairAircraft(Vehicle* vehicle)
{
    vehicle->mAlreadyPlayedExplosion = false;
    if (auto* state = Find(vehicle)) {
        state->Repair();
        state->impactYaw = state->impactPitch = state->strikeTimer = 0.f;
        state->pendingDamage = state->previousDescent = 0.f;
        state->measuredAirborne = false;
        state->contactGrace = .32f;
        state->repairGrace = 1.35f;
        UpdateWreck(*state);
        SyncEngineDamage(vehicle);
    }
}

void FindTakeoffSpot(Vehicle* vehicle, rmt::Vector& position, float facing)
{
    // Search only at spawn. Keep the original locator intact for other vehicles.
    std::array<RotorLayout, 2> layout{};
    float radius = 6.f;
    if (vehicle->mGeometryVehicle && ReadRotorLayout(vehicle->mGeometryVehicle->GetP3DPose(), layout)) {
        radius = 0.f;
        for (const auto& rotor : layout)
            radius = std::max(radius, std::hypot(rotor.pivot.x, rotor.pivot.z) + rotor.radius + .5f);
    }
    IntersectionList rays;
    rmt::Vector start = position, hit;
    start.y += 1.f;
    constexpr float angleStep = 3.14159265f / 4.f;
    for (float distance : {5.f, 9.f, 13.f}) {
        for (int i = 0; i < 8; ++i) {
            const float angle = facing + i * angleStep;
            rmt::Vector probe = position, ground, normal;
            probe.x += distance * std::sin(angle);
            probe.z += distance * std::cos(angle);
            probe.y += 2.f;
            bool found = false;
            GetIntersectManager()->FindIntersection(probe, found, normal, ground);
            if (!found || normal.y < .95f || std::abs(ground.y - position.y) > 1.5f) continue;
            probe.y = ground.y + 1.f;
            rays.FillIntersectionListStatics(probe, std::max(distance, radius) + 1.f);
            if (rays.TestIntersectionStatics(start, probe, &hit)) continue;
            bool clear = true;
            for (int ray = 0; ray < 16 && clear; ++ray) {
                const float phase = ray * angleStep * .5f;
                for (float height : {1.f, 3.f}) {
                    probe.y = ground.y + height;
                    rmt::Vector end = probe;
                    end.x += radius * std::sin(phase);
                    end.z += radius * std::cos(phase);
                    if (rays.TestIntersectionStatics(probe, end, &hit)) {
                        clear = false;
                        break;
                    }
                }
            }
            if (!clear) continue;
            probe.y = ground.y;
            position = probe;
            LOGI("Aviation takeoff spot offset=%.1f", distance);
            return;
        }
    }
    LOGI("Aviation takeoff spot: protected original locator");
}

bool HasHelicopterFiles()
{
    const char* root = GameRoot();
    if (!root || !*root) return false;

    for (const char* file : {"/art/cars/redheli.p3d", "/scripts/cars/redheli.con"}) {
        auto* stream = std::fopen((std::string(root) + file).c_str(), "rb");
        const bool readable = stream && std::fgetc(stream) != EOF;
        if (stream) std::fclose(stream);
        if (!readable) {
            LOGI("Aviation missing or empty: %s", file);
            return false;
        }
    }
    LOGI("Aviation redheli ready");
    return true;
}

bool IsHelicopterName(const char* name)
{
    return name && std::strcmp(name, "redheli") == 0;
}

void OnVehicleInit(Vehicle* vehicle)
{
    vehicle->mIsHelicopter = IsHelicopterName(vehicle->mName);
}

void ServiceRotorAudio(bool gameplay, bool pause)
{
    if (!audio.owner) return;
    if (!gameplay) { audio.Cut(); return; }
    auto* sound = GetSoundManager();
    const float gain = pause || !sound ? 0.f : sound->GetSfxVolume() * sound->GetMasterVolume();
    audio.Service(pause, gain);
}

void OnVehicleDestroyed(Vehicle* vehicle)
{
    if (audio.owner == vehicle) audio.Cut();
    if (auto* state = Find(vehicle)) *state = Aircraft{};
}

void BeforeVehicleUpdate(Vehicle* vehicle)
{
    if (!vehicle->mIsHelicopter) return;
    auto* state = Find(vehicle);
    if (!state) state = Find(nullptr);
    if (!state) return;
    state->vehicle = vehicle;
    state->piloted = vehicle->IsUserDrivingCar() && !vehicle->IsVehicleDestroyed();
    if (!state->piloted) {
        state->flight.Reset();
        state->controls = {};
        return;
    }
    state->controls = ReadControls();

    vehicle->mGas = vehicle->mLastGas = vehicle->mDeltaGas = 0.f;
    vehicle->mBrake = vehicle->mReverse = vehicle->mEBrake = 0.f;
    vehicle->mWheelTurnAngle = vehicle->mWheelTurnAngleInputValue = 0.f;
    vehicle->mUnmodifiedInputWheelTurnAngle = 0.f;
}

void AfterVehicleUpdate(Vehicle* vehicle, float dt)
{
    auto* state = Find(vehicle);
    if (!state || dt <= 0.f) return;
    dt = std::min(dt, .066f);
    state->destroyed = vehicle->IsVehicleDestroyed();
    UpdateWreck(*state);
    const bool running = state->piloted && vehicle->IsUserDrivingCar() && !state->destroyed;
    const bool starting = running && !state->engineRunning;
    state->SetPower(running, dt);
    const bool ready = UpdateRotors(*state, state->flight.Power(), dt);
    if (starting && audio.owner != vehicle && !audio.Start(vehicle, GameRoot()))
        LOGI("Aviation rotor audio unavailable: check WAV files and OpenAL");
    if (audio.owner == vehicle) {
        const auto& main = state->rotors[0];
        if (state->destroyed) audio.Cut();
        else audio.SetEngine(running, state->engineElapsed, main.rpm, main.broken);
    }
    if (state->destroyed) {
        SyncEngineDamage(vehicle);
        return;
    }
    auto* body = vehicle->GetSimState();
    auto* object = body ? body->GetSimulatedObject() : nullptr;
    if (!object || object->InvMass() == 0.f) return;

    auto& velocity = body->GetLinearVelocity();
    auto& angular = body->GetAngularVelocity();
    heli::FlightFrame frame{Vector(vehicle->GetPosition()), Vector(vehicle->mVehicleUp),
        Vector(vehicle->mVehicleFacing), Vector(velocity), Vector(angular),
        vehicle->GetGroundY(), !vehicle->mAirBorn};
    const bool wasFlying = state->flight.IsFlying();
    // Cached wheel height persists after leaving a loaded sector. Only trust fresh queries.
    auto* physics = vehicle->mPhysicsLocomotion;
    const bool missing = wasFlying && physics && !physics->mFoundPlane[0] && !physics->mFoundPlane[1] &&
                         !physics->mFoundPlane[2] && !physics->mFoundPlane[3];
    if (missing != state->missingGround) {
        state->missingGround = missing;
        LOGI("Aviation terrain available=%d x=%.1f z=%.1f", int(!missing), frame.position.x, frame.position.z);
    }
    frame.onSkids = frame.onSkids && !missing;
    ProcessHullContacts(*state, dt, frame);
    if (running) CheckRotorStrikes(*state, dt, velocity);
    SyncEngineDamage(vehicle);
    if (!running || vehicle->IsVehicleDestroyed()) return;
    auto input = ready ? state->controls : heli::Controls{};
    if (missing && input.collective < 0.f) input.collective = 0.f;
    auto command = state->flight.Step(frame, input, dt,
                                             state->rotors[0].broken, state->rotors[1].broken);
    if (missing && command.active && !state->rotors[0].broken)
        command.velocity.y = std::max(command.velocity.y, heli::kGravity * dt);
    if (command.active || std::abs(state->impactYaw) > .05f) {
        body->SetControl(sim::simSimulationCtrl);
        if (body->GetControl() != sim::simSimulationCtrl) return;
        object->WakeUp();
        if (command.active) {
            velocity.Set(command.velocity.x, command.velocity.y, command.velocity.z);
            angular.Set(command.angularVelocity.x, command.angularVelocity.y, command.angularVelocity.z);
        }
        const float impulse = std::min(1.f, dt * 9.f);
        angular.x += vehicle->mTransform.m[0][0] * state->impactPitch * impulse;
        angular.y += state->impactYaw * impulse;
        angular.z += vehicle->mTransform.m[0][2] * state->impactPitch * impulse;
        object->SyncSimObj(false);
    }
    state->impactYaw = heli::Approach(state->impactYaw, 0.f, 7.f * dt);
    state->impactPitch = heli::Approach(state->impactPitch, 0.f, 4.f * dt);
    state->logElapsed += dt;
    if (state->logElapsed >= 1.f || wasFlying != state->flight.IsFlying()) {
        LOGI("Aviation height=%.2f m speed=%.2f m/s collective=%.2f flying=%d",
             frame.position.y - frame.ground, velocity.Magnitude(),
             state->controls.collective, int(state->flight.IsFlying()));
        state->logElapsed = 0.f;
    }
}

bool UsesHelicopterAttitude(const Vehicle* vehicle)
{
    if (!vehicle || !vehicle->mIsHelicopter || !vehicle->IsUserDrivingCar() ||
        vehicle->IsVehicleDestroyed()) return false;
    const auto* state = Find(vehicle);
    return state && state->flight.IsFlying();
}

Vehicle* FlyingTarget(const ISuperCamTarget* target)
{
    if (target)
        for (const auto& state : aircraft)
            if (state.vehicle == target && UsesHelicopterAttitude(state.vehicle))
                return state.vehicle;
    return nullptr;
}

bool AboveFences(Vehicle* vehicle)
{
    return UsesHelicopterAttitude(vehicle) && vehicle->mAirBorn &&
           vehicle->GetPosition().y - vehicle->GetGroundY() > 4.5f;
}

float ChaseCamera(Vehicle* vehicle, const rmt::Vector& aim, float fov, float aspect, rmt::Vector* rod)
{
    auto* state = Find(vehicle);
    if (!vehicle || !state || !vehicle->mGeometryVehicle) return 0.f;
    if (!state->layoutReady)
        state->layoutReady = ReadRotorLayout(vehicle->mGeometryVehicle->GetP3DPose(), state->layout);
    if (!state->layoutReady) return 0.f;
    const auto& m = vehicle->mTransform.m;
    const heli::ChaseLens lens{Vector(aim), {m[0][1], m[1][1], m[2][1]},
        fov > .7f && fov < 2.1f ? fov : 1.363451f,
        aspect >= 1.f && aspect <= 3.f ? aspect : 16.f / 9.f};
    const auto& layout = state->layout;
    const heli::RotorSweep tail{Vector(layout[1].pivot), layout[1].radius};
    if (!rod) return heli::ChaseFramingRange(tail, lens) + .5f;
    const auto along = [&](int i) {
        return rod->x*m[i][0] + rod->y*m[i][1] + rod->z*m[i][2];
    };
    const heli::RotorSweep main{Vector(layout[0].pivot), layout[0].radius};
    const float scale = heli::ChaseClearanceScale({along(0), along(1), along(2)}, main, tail, lens);
    if (scale > 1.f) rod->Set(rod->x * scale, rod->y * scale, rod->z * scale);
    return 0.f;
}

bool BlocksExit(const Vehicle* vehicle)
{
    return vehicle && vehicle->mIsHelicopter && !vehicle->IsVehicleDestroyed() &&
           (vehicle->mAirBorn || UsesHelicopterAttitude(vehicle));
}
} // namespace aviation
