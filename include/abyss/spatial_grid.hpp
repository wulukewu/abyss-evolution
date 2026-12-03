#pragma once

#include "abyss/vec2.hpp"

#include <algorithm>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

namespace abyss {

// A range of original indices; a brute-force range does not allocate or copy.
struct Candidates {
    std::span<const std::size_t> indices{};
    std::size_t count = 0;
    [[nodiscard]] std::size_t operator[](std::size_t i) const noexcept {
        return indices.empty() ? i : indices[i];
    }
};

class SpatialGrid {
public:
    void configure(Vec2 world, float cell_size) {
        if (!is_finite(world) || world.x <= 0 || world.y <= 0 ||
            !std::isfinite(cell_size) || cell_size < 1.0F) {
            throw std::invalid_argument("Invalid grid dimensions");
        }
        // An exact world edge belongs to the last cell, even at a cell multiple.
        const double columns = std::ceil(static_cast<double>(world.x) / cell_size);
        const double rows = std::ceil(static_cast<double>(world.y) / cell_size);
        if (columns * rows > 1'000'000) throw std::invalid_argument("Grid exceeds one million cells");
        columns_ = static_cast<std::size_t>(columns);
        rows_ = static_cast<std::size_t>(rows);
        cell_size_ = cell_size;
        offsets_.assign(columns_ * rows_ + 1, 0);
        write_.resize(offsets_.size());
    }

    template<class T>
    void rebuild(const std::vector<T>& objects) {
        if (objects.empty()) {
            indices_.clear();
            return;
        }
        std::ranges::fill(offsets_, 0);
        for (const auto& object : objects) ++offsets_[cell(object.position) + 1];
        for (std::size_t i = 1; i < offsets_.size(); ++i) offsets_[i] += offsets_[i - 1];
        write_ = offsets_;
        indices_.resize(objects.size());
        for (std::size_t i = 0; i < objects.size(); ++i) indices_[write_[cell(objects[i].position)]++] = i;
    }

    [[nodiscard]] Candidates query(Vec2 center, double radius, std::vector<std::size_t>& scratch) const {
        if (indices_.empty() || !is_finite(center) || !std::isfinite(radius) || radius < 0) return {};
        if (radius >= std::numeric_limits<float>::max()) return {{}, indices_.size()};
        // Exact filters subtract float coordinates; include the rounding fringe at cell boundaries.
        const double reach = std::nextafter(static_cast<float>(radius), std::numeric_limits<float>::infinity());
        const auto x0 = axis(center.x - reach, columns_);
        const auto x1 = axis(center.x + reach, columns_);
        const auto y0 = axis(center.y - reach, rows_);
        const auto y1 = axis(center.y + reach, rows_);
        if (x0 == 0 && x1 + 1 == columns_ && y0 == 0 && y1 + 1 == rows_) return {{}, indices_.size()};
        const auto contents = [&](std::size_t begin, std::size_t end) {
            return std::span<const std::size_t>(indices_).subspan(offsets_[begin], offsets_[end] - offsets_[begin]);
        };
        std::span<const std::size_t> single;
        scratch.clear();
        for (auto y = y0; y <= y1; ++y) {
            const auto row = contents(y * columns_ + x0, y * columns_ + x1 + 1);
            if (row.empty()) continue;
            if (single.empty()) {
                single = row;
            } else {
                if (scratch.empty()) scratch.insert(scratch.end(), single.begin(), single.end());
                scratch.insert(scratch.end(), row.begin(), row.end());
            }
        }
        if (scratch.empty() && x0 == x1) return {single, single.size()};
        if (scratch.empty() && single.size() <= 1) return {single, single.size()};
        if (scratch.empty()) scratch.assign(single.begin(), single.end());
        if (scratch.size() == indices_.size()) return {{}, scratch.size()};
        std::ranges::sort(scratch);  // Each original index occurs in exactly one bin.
        return {scratch, scratch.size()};
    }

private:
    [[nodiscard]] std::size_t axis(double coordinate, std::size_t count) const noexcept {
        return static_cast<std::size_t>(std::clamp(coordinate / cell_size_, 0.0, static_cast<double>(count - 1)));
    }
    [[nodiscard]] std::size_t cell(Vec2 point) const noexcept {
        return axis(point.y, rows_) * columns_ + axis(point.x, columns_);
    }

    float cell_size_ = 1;
    std::size_t columns_ = 0;
    std::size_t rows_ = 0;
    std::vector<std::size_t> offsets_;
    std::vector<std::size_t> write_;
    std::vector<std::size_t> indices_;
};

[[nodiscard]] inline Candidates candidates(const SpatialGrid* grid, std::size_t count, Vec2 center,
                                           double radius, std::vector<std::size_t>& scratch) {
    return grid ? grid->query(center, radius, scratch) : Candidates{{}, count};
}

}  // namespace abyss
