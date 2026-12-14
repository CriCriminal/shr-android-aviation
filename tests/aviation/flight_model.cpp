// AVIATION: Cabeceras del port disponibles mediante -Icode/aviation.
#include "chase_camera.hpp"
#include "mission_flight.hpp"

#include <array>
#include <cmath>
#include <cstdio>

#define CHECK(expression) do { \
    if (!(expression)) { \
        std::fprintf(stderr, "Flight test failed at line %d: %s\n", __LINE__, #expression); \
        return 1; \
    } \
} while (false)

using namespace heli;

namespace {

constexpr float tick = 1.0f / 60.0f;

Vec3 Rotate(Vec3 value, Vec3 angularVelocity, float seconds)
{
    const float magnitude = std::sqrt(Dot(angularVelocity, angularVelocity));
    if (magnitude < .0001f) return value;

    const Vec3 axis{angularVelocity.x / magnitude, angularVelocity.y / magnitude, angularVelocity.z / magnitude};
    const Vec3 normal{axis.y * value.z - axis.z * value.y,
                      axis.z * value.x - axis.x * value.z,
                      axis.x * value.y - axis.y * value.x};
    const float angle = magnitude * seconds;
    const float cosine = std::cos(angle);
    const float sine = std::sin(angle);
    const float parallel = Dot(axis, value) * (1.0f - cosine);
    return {value.x * cosine + normal.x * sine + axis.x * parallel,
            value.y * cosine + normal.y * sine + axis.y * parallel,
            value.z * cosine + normal.z * sine + axis.z * parallel};
}

void Integrate(FlightFrame& frame, const FlightCommand& command, float seconds)
{
    frame.velocity = command.velocity;
    frame.velocity.y -= kGravity * seconds;
    frame.angularVelocity = command.angularVelocity;
    frame.up = Rotate(frame.up, frame.angularVelocity, seconds);
    frame.forward = Rotate(frame.forward, frame.angularVelocity, seconds);
    frame.position.x += frame.velocity.x * seconds;
    frame.position.y += frame.velocity.y * seconds;
    frame.position.z += frame.velocity.z * seconds;
}

void Fly(FlightModel& model, FlightFrame& frame, Controls input, int steps, float seconds = tick)
{
    for (int i = 0; i < steps; ++i) Integrate(frame, model.Step(frame, input, seconds), seconds);
}

FlightFrame FlightAtHeight()
{
    return {{0, 20, 0}, {0, 1, 0}, {0, 0, 1}, {}, {}, 0, false};
}

} // namespace

int main()
{
    // AVIATION: Mantener el ascenso pulsado sin rebasar el techo ni perder el control.
    for (float dt : {1.f/20, 1.f/30, 1.f/60, 1.f/120}) {
        FlightModel flight;
        auto airborne = FlightAtHeight();
        const float top = airborne.position.y + 90.f;
        float peak = airborne.position.y;
        for (int i = 0; i < int(30.f/dt); ++i) {
            Fly(flight, airborne, {1,0,0,1}, 1, dt);
            peak = std::max(peak, airborne.position.y);
        }
        std::printf("dt %.4f peak %.4f target %.4f end %.4f\n", dt, peak, top, airborne.position.y);
        CHECK(peak <= top && airborne.position.y > top - .01f);
        CHECK(std::abs(airborne.velocity.y) < .01f && airborne.velocity.z > 5.f);
        Fly(flight, airborne, {0,0,1,1}, int(1.f/dt), dt);
        CHECK(airborne.angularVelocity.y > .5f && airborne.position.y <= top);
        Fly(flight, airborne, {0,0,0,-1}, int(1.f/dt), dt);
        CHECK(airborne.position.y < top - 1.f);
    }
    constexpr RotorSweep mainRotor{{0.0f, 2.201f, -.537f}, 5.893f};
    constexpr RotorSweep tailRotor{{.304f, 1.209f, -6.772f}, .990f};
    constexpr ChaseLens widescreen{{0.0f, .55f, -.931f}, {0, 1, 0}, 1.363451f, 16.0f / 9.0f};
    const auto cameraFor = [&](Vec3 rod) {
        return CameraVectorScale(rod, ChaseClearanceScale(rod, mainRotor, tailRotor, widescreen));
    };
    // The live maximum zoom was a 6.70 m rod at 13.4° elevation. The
    // earlier 8.54 m clearance put the camera outside the blades but cropped the fin.
    CHECK(!TailFitsChaseFrame({0, 1.98f, -8.30f}, tailRotor, widescreen));
    const Vec3 rear = cameraFor({0, 1.55f, -6.52f});
    CHECK(CameraVectorLength(rear) > 11.6f && CameraVectorLength(rear) < 13.0f);
    CHECK(TailFitsChaseFrame(rear, tailRotor, widescreen));
    auto standardLens = widescreen;
    standardLens.aspect = 4.0f / 3.0f;
    const Vec3 standardRod{0, 1.55f, -6.52f};
    const float standardScale = ChaseClearanceScale(standardRod, mainRotor, tailRotor, standardLens);
    const auto standardRear = CameraVectorScale(standardRod, standardScale);
    CHECK(CameraVectorLength(standardRear) >= 11.6f && CameraVectorLength(standardRear) < CameraVectorLength(rear));
    CHECK(TailFitsChaseFrame(standardRear, tailRotor, standardLens));
    for (float side : {-1.0f, 1.0f}) {
        const Vec3 oblique = cameraFor({side * 4.28f, 1.55f, -4.92f});
        CHECK(TailFitsChaseFrame(oblique, tailRotor, widescreen));
        const Vec3 ramp = cameraFor({side * 6.0f, 1.55f, -2.6f});
        CHECK(CameraVectorLength(ramp) < CameraVectorLength(oblique));
        CHECK(CameraVectorLength(ramp) > CameraVectorLength(cameraFor({side * 6.4f, 1.55f, 0})));
    }
    const Vec3 steep = cameraFor({0, 4.75f, -4.75f});
    CHECK(TailFitsChaseFrame(steep, tailRotor, widescreen));
    CHECK(CameraVectorLength(steep) < ChaseFramingRange(tailRotor, widescreen));
    CHECK(ChaseClearanceScale({0, 0, 6.10f}, mainRotor, tailRotor, widescreen) == 1.0f);
    CHECK(ChaseClearanceScale({0, 9, 0}, mainRotor, tailRotor, widescreen) == 1.0f);
    constexpr float larger = 1.4f;
    const RotorSweep largerMain{CameraVectorScale(mainRotor.pivot, larger), mainRotor.radius * larger};
    const RotorSweep largerTail{CameraVectorScale(tailRotor.pivot, larger), tailRotor.radius * larger};
    auto largerLens = widescreen;
    largerLens.aim = CameraVectorScale(widescreen.aim, larger);
    const auto largerRod = CameraVectorScale(standardRod, larger);
    const float largerScale = ChaseClearanceScale(largerRod, largerMain, largerTail, largerLens);
    CHECK(std::abs(CameraVectorLength(largerRod) * largerScale - larger * CameraVectorLength(rear)) < .03f);

    FlightModel model;
    FlightFrame frame{{0, .83f, 0}, {0, 1, 0}, {0, 0, 1}, {}, {}, 0, true};
    CHECK(!model.Step(frame, {}, tick).active);
    CHECK(!model.Step(frame, {0, 0, 0, 1}, tick, true).active);
    auto command = model.Step(frame, {0, 0, 0, 1}, tick);
    CHECK(command.active && command.velocity.y > 0 && command.velocity.y < .30f);
    for (int i = 0; i < 180; ++i) {
        if (i > 15) frame.onSkids = false;
        command = model.Step(frame, {1, 0, 0, 1}, tick);
        Integrate(frame, command, tick);
    }
    CHECK(frame.position.y > 14 && frame.up.z > .30f && frame.velocity.z > 8);
    for (int i = 0; i < 60; ++i) {
        command = model.Step(frame, {0, 0, 1, 0}, tick, false, true);
        frame.angularVelocity = command.angularVelocity;
    }
    CHECK(command.angularVelocity.y < -.9f && command.active);
    frame.velocity.y = -3.f;
    command = model.Step(frame, {0, 0, 1, 1}, tick, true, false);
    CHECK(command.velocity.y == -3.0f && model.IsFlying());
    frame.position.y = .90f;
    frame.onSkids = true;
    for (int i = 0; i < 14; ++i) command = model.Step(frame, {}, tick, true, false);
    CHECK(!command.active && !model.IsFlying());
    frame.velocity = {};
    frame.angularVelocity = {};
    frame.up = {0, 1, 0};
    CHECK(model.Step(frame, {0, 0, 0, 1}, tick).active);
    for (int i = 0; i < 14; ++i) command = model.Step(frame, {0, 0, 0, -1}, tick);
    CHECK(!command.active && !model.IsFlying());

    // AVIATION: Aterrizaje en pendiente y proteccion al faltar contacto.
    {
        FlightModel landing;
        auto slope = FlightAtHeight();
        slope.ground = 19.3f;
        landing.Step(slope, {0,0,0,1}, tick);
        slope.position.y = 13.3f;
        slope.ground = 12.f;
        for (int i = 0; i < 30; ++i) landing.Step(slope, {}, tick);
        CHECK(landing.IsFlying());
        slope.onSkids = true;
        for (int i = 0; i < 15; ++i) landing.Step(slope, {}, tick);
        CHECK(!landing.IsFlying());
    }

    // Start a fresh vertical cycle and integrate the same gravity
    // compensation and skid contact used by the vehicle runtime.
    model.Reset();
    frame = {{0, .83f, 0}, {0, 1, 0}, {0, 0, 1}, {}, {}, 0, true};
    for (int i = 0; i < 170; ++i) {
        command = model.Step(frame, {0, 0, 0, 1}, tick);
        Integrate(frame, command, tick);
        frame.onSkids = frame.position.y <= .84f;
    }
    CHECK(frame.position.y > 13.0f);
    float touchdownSpeed = 10.0f;
    for (int i = 0; i < 780 && model.IsFlying(); ++i) {
        command = model.Step(frame, {0, 0, 0, -1}, tick);
        Integrate(frame, command, tick);
        if (frame.position.y <= .83f) {
            if (!frame.onSkids) touchdownSpeed = std::abs(frame.velocity.y);
            frame.onSkids = true;
            frame.position.y = .83f;
            frame.velocity.y = 0.0f;
        }
    }
    CHECK(touchdownSpeed < 1.1f && !model.IsFlying());

    // Let the commanded angular velocity rotate the body, then check that
    // the new attitude actually directs horizontal travel on the next step.
    frame = FlightAtHeight();
    CHECK(model.Step(frame, {0, 0, 0, 1}, tick).active);
    Fly(model, frame, {-1, 0, 0, 0}, 120);
    CHECK(frame.up.z < -.18f && frame.position.z < -3.0f && frame.velocity.z < -3.0f);
    Fly(model, frame, {}, 180);
    CHECK(std::abs(frame.up.z) < .025f);

    for (float input : {-1.0f, 1.0f}) {
        model.Reset();
        frame = FlightAtHeight();
        CHECK(model.Step(frame, {0, 0, 0, 1}, tick).active);
        Fly(model, frame, {0, input, 0, 0}, 120);
        CHECK(frame.up.x * input > .30f && frame.position.x * input > 6.0f);
        CHECK(frame.velocity.x * input > 6.0f && std::abs(frame.velocity.z) < .1f);

        model.Reset();
        frame = FlightAtHeight();
        CHECK(model.Step(frame, {0, 0, 0, 1}, tick).active);
        Fly(model, frame, {0, 0, input, 0}, 120);
        CHECK(frame.forward.x * input > .95f && frame.up.y > .99f);
        CHECK(std::hypot(frame.velocity.x, frame.velocity.z) < .1f);
        Fly(model, frame, {1, 0, 0, 0}, 120);
        CHECK(frame.position.x * input > 6.0f && frame.velocity.x * input > 6.0f);
    }

    FlightModel slowerModel;
    FlightFrame slowerFrame = FlightAtHeight();
    model.Reset();
    frame = FlightAtHeight();
    CHECK(model.Step(frame, {0, 0, 0, 1}, tick).active);
    CHECK(slowerModel.Step(slowerFrame, {0, 0, 0, 1}, tick).active);
    Fly(model, frame, {1, 1, 1, 0}, 120);
    Fly(slowerModel, slowerFrame, {1, 1, 1, 0}, 60, 2.0f * tick);
    CHECK(std::abs(frame.up.y - slowerFrame.up.y) < .02f && frame.up.y < .90f);
    CHECK(std::abs(frame.velocity.x - slowerFrame.velocity.x) < .20f);
    CHECK(std::abs(frame.velocity.z - slowerFrame.velocity.z) < .20f);

    // Fly the example's east, north and east legs through the same physics
    // as the player, braking at both junctions and the last marker.
    model.Reset();
    frame = {{231.5f, 4.63f, -158.2f}, {0, 1, 0}, {1, 0, 0}, {}, {}, 3.8f, true};
    constexpr std::array route{
        Vec3{245.0f, 13, -158.2f}, Vec3{271.1f, 15, -158.2f}, Vec3{305.0f, 16, -158.2f},
        Vec3{341.1f, 17, -158.2f}, Vec3{341.1f, 17, -124.0f}, Vec3{341.1f, 18, -88.0f},
        Vec3{341.1f, 18, -50.1f}, Vec3{365.0f, 17, -50.1f}, Vec3{387.0f, 15, -50.1f},
    };
    CHECK(!FlightWaypointReached(frame, route[0], false));
    CHECK(!FlightTurnNeedsBraking(route[0], route[1], route[2]));
    CHECK(FlightTurnNeedsBraking(route[2], route[3], route[4]));
    CHECK(FlightTurnNeedsBraking(route[5], route[6], route[7]));
    const Vec3 spawn = frame.position;
    std::size_t waypoint = 0;
    float leftBank = 0.0f;
    float rightBank = 0.0f;
    for (int i = 0; i < 60 * 75 && waypoint < route.size(); ++i) {
        const Vec3 start = waypoint == 0 ? spawn : route[waypoint - 1];
        const bool takeoff = waypoint == 0 && frame.position.y < spawn.y + 3.0f;
        const bool brake = waypoint + 1 == route.size() || FlightTurnNeedsBraking(start, route[waypoint], route[waypoint + 1]);
        const auto input = FlyToWaypoint(frame, route[waypoint], start, takeoff);
        const auto step = model.Step(frame, input, tick);
        CHECK(step.active);
        Integrate(frame, step, tick);
        frame.onSkids = frame.position.y <= spawn.y;
        const float bank = frame.up.x * frame.forward.z - frame.up.z * frame.forward.x;
        if (waypoint == 4) leftBank = std::min(leftBank, bank);
        if (waypoint == 7) rightBank = std::max(rightBank, bank);
        if (FlightWaypointReached(frame, route[waypoint], brake)) {
            if (waypoint == 4) CHECK(frame.forward.z > .95f);
            if (waypoint == 7) CHECK(frame.forward.x > .95f);
            ++waypoint;
        }
    }
    CHECK(waypoint == route.size());
    CHECK(leftBank < -.12f && rightBank > .12f);
    CHECK(frame.position.y > 10 && std::hypot(frame.velocity.x, frame.velocity.z) < 3.6f);

    // When the finished mission releases an actor that still updates, it
    // stays airborne for the result transition and then lands under power.
    const Vec3 lastWaypoint = route.back();
    const Vec3 finalApproach = route[route.size() - 2];
    for (int i = 0; i < 60 * 18 && model.IsFlying(); ++i) {
        const float elapsed = i * tick;
        const auto input = FinishMissionFlight(frame, lastWaypoint, finalApproach, elapsed);
        const auto step = model.Step(frame, input, tick);
        if (elapsed < 1.5f) CHECK(step.active && frame.position.y >= lastWaypoint.y - 2.5f);
        if (!step.active) break;
        Integrate(frame, step, tick);
        frame.onSkids = frame.position.y <= spawn.y;
        if (frame.onSkids) {
            CHECK(frame.velocity.y > -1.0f);
            frame.position.y = spawn.y;
            frame.velocity.y = 0.0f;
        }
    }
    CHECK(!model.IsFlying() && frame.onSkids);

    RotorState rotor60;
    RotorState rotor30;
    CHECK(StartupRpmFraction(0.0f) == 0.0f);
    CHECK(StartupRpmFraction(.10f) > 0.0f && StartupRpmFraction(.10f) < .10f);
    CHECK(StartupRpmFraction(.50f) > StartupRpmFraction(.10f));
    CHECK(StartupRpmFraction(1.0f) == 1.0f);
    CHECK(rotor60.Blur() == 0);
    for (int i = 0; i < 40; ++i) rotor60.Step(1.0f, 1.35f, 6.2f, tick);
    CHECK(rotor60.Blur() > 0 && rotor60.Blur() < 1);
    for (int i = 0; i < 20; ++i) rotor30.Step(1.0f, 1.35f, 6.2f, 2.0f * tick);
    CHECK(std::abs(rotor60.rpm - rotor30.rpm) < .0001f);
    for (int i = 0; i < 220; ++i) rotor60.Step(1.0f, 1.35f, 6.2f, tick);
    CHECK(rotor60.Blur() == 1);
    rotor60.broken = true;
    for (int i = 0; i < 240; ++i) rotor60.Step(1.0f, 1.35f, 6.2f, tick);
    CHECK(rotor60.Blur() == 0 && rotor60.rpm < .20f);
}
