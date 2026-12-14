#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace levibuild::core {

struct BlockPos {
    std::int32_t x{};
    std::int32_t y{};
    std::int32_t z{};
    friend bool operator==(const BlockPos&, const BlockPos&) = default;
};

enum class ShapeMode { Line, Wall, Floor, Cube, Circle, Cylinder, Sphere };

struct ShapeRequest {
    ShapeMode mode{ShapeMode::Line};
    BlockPos start{};
    BlockPos end{};
    bool hollow{false};
    std::size_t max_blocks{100'000};
};

struct ShapeResult {
    std::vector<BlockPos> blocks;
    std::string error;
    [[nodiscard]] bool ok() const noexcept { return error.empty(); }
};

// Pure geometry only. This function never reads or modifies a Minecraft world.
[[nodiscard]] ShapeResult generate_shape(const ShapeRequest& request);

} // namespace levibuild::core
