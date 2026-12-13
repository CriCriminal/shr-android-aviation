#include "aviation.h"
#include "flight_model.hpp"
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
#include <worldsim/vehiclecentral.h>
#include <worldsim/redbrick/vehiclecontroller/vehiclecontroller.h>
#include <simcommon/simstate.hpp>
#include <simcommon/simulatedobject.hpp>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SimpsonsHitAndRun", __VA_ARGS__)

namespace aviation {
namespace {
struct Aircraft {
    Vehicle* vehicle = nullptr;
    heli::FlightModel flight;
    heli::Controls controls{};
    float logElapsed = 0;
    bool piloted = false;
};

std::array<Aircraft, 30> aircraft{};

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
heli::Controls ReadControls(Vehicle* vehicle)
{
    auto* central = GetVehicleCentral();
    auto* controller = central->GetVehicleController(central->GetVehicleId(vehicle, false));
    if (!controller) return {};

    bool wheel = false;
    float yaw = controller->GetSteering(wheel);
    const float buttons = controller->GetSteerRight() - controller->GetSteerLeft();
    if (std::abs(buttons) > std::abs(yaw)) yaw = buttons;
    const float throttle = controller->GetThrottle();
    const float forward = std::max(controller->GetGas(), throttle);
    const float back = std::max({controller->GetBrake(), controller->GetReverse(), -throttle});
    return {std::clamp(forward - back, -1.f, 1.f), 0.f, std::clamp(yaw, -1.f, 1.f),
            std::clamp(controller->GetHandBrake() - controller->GetHorn(), -1.f, 1.f)};
}
} // namespace

bool HasHelicopterFiles()
{
    const char* mode = SDL_getenv("SHAR_STORAGE_MODE");
    const char* root = mode && std::strcmp(mode, "shared") == 0
        ? radGetAndroidSharedStoragePath() : SDL_AndroidGetExternalStoragePath();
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

void OnVehicleDestroyed(Vehicle* vehicle)
{
    if (auto* state = Find(vehicle)) *state = Aircraft{};
}

void BeforeVehicleUpdate(Vehicle* vehicle)
{
    if (!vehicle->mIsHelicopter) return;
    if (!vehicle->IsUserDrivingCar() || vehicle->IsVehicleDestroyed()) {
        OnVehicleDestroyed(vehicle);
        return;
    }
    auto* state = Find(vehicle);
    if (!state) state = Find(nullptr);
    if (!state) return;
    state->vehicle = vehicle;
    state->piloted = true;
    state->controls = ReadControls(vehicle);

    vehicle->mGas = vehicle->mLastGas = vehicle->mDeltaGas = 0.f;
    vehicle->mBrake = vehicle->mReverse = vehicle->mEBrake = 0.f;
    vehicle->mWheelTurnAngle = vehicle->mWheelTurnAngleInputValue = 0.f;
    vehicle->mUnmodifiedInputWheelTurnAngle = 0.f;
}

void AfterVehicleUpdate(Vehicle* vehicle, float dt)
{
    auto* state = Find(vehicle);
    if (!state || !state->piloted || !vehicle->IsUserDrivingCar() ||
        vehicle->IsVehicleDestroyed() || dt <= 0.f) return;
    auto* body = vehicle->GetSimState();
    auto* object = body ? body->GetSimulatedObject() : nullptr;
    if (!object || object->InvMass() == 0.f) return;

    auto& velocity = body->GetLinearVelocity();
    auto& angular = body->GetAngularVelocity();
    const heli::FlightFrame frame{Vector(vehicle->GetPosition()), Vector(vehicle->mVehicleUp),
        Vector(vehicle->mVehicleFacing), Vector(velocity), Vector(angular),
        vehicle->GetGroundY(), !vehicle->mAirBorn};
    const bool wasFlying = state->flight.IsFlying();
    const auto command = state->flight.Step(frame, state->controls, dt);
    if (command.active) {
        body->SetControl(sim::simSimulationCtrl);
        if (body->GetControl() != sim::simSimulationCtrl) return;
        object->WakeUp();
        velocity.Set(command.velocity.x, command.velocity.y, command.velocity.z);
        angular.Set(command.angularVelocity.x, command.angularVelocity.y, command.angularVelocity.z);
        object->SyncSimObj(false);
    }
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

bool BlocksExit(const Vehicle* vehicle)
{
    return vehicle && vehicle->mIsHelicopter && !vehicle->IsVehicleDestroyed() &&
           (vehicle->mAirBorn || UsesHelicopterAttitude(vehicle));
}
} // namespace aviation
