#pragma once

namespace RadicalMathLibrary { class Vector; }
class Vehicle;
class ISuperCamTarget;
class tCompositeDrawable;

namespace aviation {
#ifdef RAD_ANDROID
bool HasHelicopterFiles();
void ServiceRotorAudio(bool gameplay, bool pause);
Vehicle* FlyingTarget(const ISuperCamTarget* target);
bool AboveFences(Vehicle* vehicle);
float ChaseCamera(Vehicle* vehicle, const RadicalMathLibrary::Vector& aim, float fov,
                  float aspect, RadicalMathLibrary::Vector* rod);
void FindTakeoffSpot(Vehicle* vehicle, RadicalMathLibrary::Vector& position, float facing);
inline float ReducedDamage(float damage) { return damage > 0.f ? damage * .01f : damage; }
void DisplayRotors(Vehicle* vehicle, tCompositeDrawable* model);
void RepairAircraft(Vehicle* vehicle);
void RecordImpact(Vehicle* vehicle, float impulseSpeed, float closingSpeed, bool landing);
bool IsHelicopterName(const char* name);
void OnVehicleInit(Vehicle* vehicle);
void OnVehicleDestroyed(Vehicle* vehicle);
void BeforeVehicleUpdate(Vehicle* vehicle);
void AfterVehicleUpdate(Vehicle* vehicle, float dt);
bool BlocksExit(const Vehicle* vehicle);
bool UsesHelicopterAttitude(const Vehicle* vehicle);
#else
// Only Android links the Aviation module.
inline void OnVehicleInit(Vehicle*) {}
inline void OnVehicleDestroyed(Vehicle*) {}
inline void BeforeVehicleUpdate(Vehicle*) {}
inline void AfterVehicleUpdate(Vehicle*, float) {}
inline bool BlocksExit(const Vehicle*) { return false; }
inline bool UsesHelicopterAttitude(const Vehicle*) { return false; }
#endif
}
