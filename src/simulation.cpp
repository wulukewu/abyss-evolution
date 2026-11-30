#include "abyss/simulation.hpp"

namespace abyss {

void Simulation::step() noexcept {
    ++tick_;
}

std::uint64_t Simulation::tick() const noexcept {
    return tick_;
}

}  // namespace abyss
