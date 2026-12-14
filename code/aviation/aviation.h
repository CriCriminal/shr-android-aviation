#pragma once

class Vehicle;
class tCompositeDrawable;

namespace aviation {
#ifdef RAD_ANDROID
bool HasHelicopterFiles();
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
