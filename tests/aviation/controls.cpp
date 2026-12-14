// AVIATION: Limites, signos, gatillos parciales y cancelacion de opuestos.
#include "controls.hpp"
#include <cassert>

int main()
{
    auto c = aviation::FlightAxes(1, -1, 1, 0, .75f, .25f);
    assert(c.pitch == 1 && c.bank == -1 && c.yaw == -1 && c.collective == .5f);
    c = aviation::FlightAxes(-2, 2, 0, 1, 0, 1);
    assert(c.pitch == -1 && c.bank == 1 && c.yaw == 1 && c.collective == -1);
    c = aviation::FlightAxes(0, 0, 1, 1, 1, 1);
    assert(!c.pitch && !c.bank && !c.yaw && !c.collective);
}
