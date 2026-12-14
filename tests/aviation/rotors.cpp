// AVIATION: Arranque, interrupción, rotura y reparación sin motor gráfico.
#include "rotors.hpp"
#include <cassert>
int main()
{
    aviation::RotorDrive drive;
    auto step = [&](bool powered, float power = 0.f) {
        drive.SetPower(powered, .01f);
        return aviation::UpdateRotors(drive, power, .01f);
    };
    auto& main = drive.rotors[0];
    auto& tail = drive.rotors[1];
    for (int i = 0; i < 500; ++i) assert(!step(true));
    assert(step(true) && main.rpm > .38f && tail.rpm > .40f);
    for (int i = 0; i < 300; ++i) step(true, 1.f);
    assert(main.Blur() == 1.f && tail.Blur() == 1.f);
    main.broken = true;
    const float angle = main.angle;
    step(true);
    assert(main.angle == angle);
    drive.Repair();
    assert(!main.broken && main.rpm == 0.f);
    step(true);
    assert(main.rpm > 0.f);
    for (int i = 0; i < 100; ++i) step(false);
    const float rpm = tail.rpm;
    assert(rpm > 0.f && !step(true) && std::abs(tail.rpm - rpm) < .01f);
    for (int i = 0; i < 422; ++i) step(false);
    assert(main.rpm == 0.f && tail.rpm == 0.f);
}
