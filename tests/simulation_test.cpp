#include "abyss/simulation.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>

int main() {
    abyss::Simulation simulation;
    for (std::uint64_t expected_tick = 1; expected_tick <= 120; ++expected_tick) {
        simulation.step();
        if (simulation.tick() != expected_tick) {
            std::cerr << "Expected tick " << expected_tick << ", got " << simulation.tick() << '\n';
            return EXIT_FAILURE;
        }
    }

    const abyss::Simulation fresh_simulation;
    if (fresh_simulation.tick() != 0) {
        std::cerr << "A new simulation must start at tick 0\n";
        return EXIT_FAILURE;
    }

    std::cout << "Simulation tick smoke test passed (0 through 120)\n";
}
