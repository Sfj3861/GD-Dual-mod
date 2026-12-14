#include "dual/SecondarySimulation.hpp"

#include <cassert>
#include <cmath>

int main() {
    using namespace gddual;

    // Both instances receive the same input but keep independent state.
    DualSimulationPair sharedInput;
    assert(sharedInput.load(
        "1,999,2,900,3,900;",
        "1,999,2,900,3,900;"
    ));
    sharedInput.setJumpHeld(true);
    sharedInput.update(.1f);
    assert(sharedInput.first().snapshot().playerY >
           sharedInput.second().snapshot().grounded ? 0.f : -1.f);
    assert(std::fabs(sharedInput.first().snapshot().playerY -
                     sharedInput.second().snapshot().playerY) < .001f);

    // A hazard in the second level must not kill the first simulation.
    DualSimulationPair independentDeath;
    assert(independentDeath.load(
        "1,999,2,900,3,900;",
        "1,8,2,120,3,120;"
    ));
    independentDeath.update(.5f);
    assert(!independentDeath.first().snapshot().dead);
    assert(independentDeath.second().snapshot().dead);
    assert(independentDeath.first().snapshot().elapsed >
           independentDeath.second().snapshot().elapsed);

    return 0;
}
