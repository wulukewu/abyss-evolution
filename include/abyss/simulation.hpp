#pragma once

#include <cstdint>

namespace abyss {

class Simulation {
public:
    void step() noexcept;
    [[nodiscard]] std::uint64_t tick() const noexcept;

private:
    std::uint64_t tick_ = 0;
};

}  // namespace abyss
