#include "levibuild/ShapeGenerator.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <tuple>
#include <unordered_set>
#include <utility>

namespace levibuild::core {
namespace {

using I64 = std::int64_t;
constexpr std::size_t kHardBlockLimit = 1'000'000;

struct PosHash {
    std::size_t operator()(const BlockPos& p) const noexcept {
        std::size_t seed = std::hash<std::int32_t>{}(p.x);
        seed ^= std::hash<std::int32_t>{}(p.y) + 0x9e3779b9U + (seed << 6U) + (seed >> 2U);
        seed ^= std::hash<std::int32_t>{}(p.z) + 0x9e3779b9U + (seed << 6U) + (seed >> 2U);
        return seed;
    }
};

class Emitter {
public:
    explicit Emitter(std::size_t limit)
        : limit_(limit), scan_limit_(std::max<std::size_t>(10'000, limit * 32)) {}

    bool consider(I64 x, I64 y, I64 z) {
        if (++scans_ > scan_limit_) {
            fail("Shape calculation exceeded the scan safety limit.");
            return false;
        }
        constexpr I64 low = std::numeric_limits<std::int32_t>::min();
        constexpr I64 high = std::numeric_limits<std::int32_t>::max();
        if (x < low || x > high || y < low || y > high || z < low || z > high) {
            fail("Calculated coordinates are outside the supported block range.");
            return false;
        }

        const BlockPos pos{static_cast<std::int32_t>(x),
                           static_cast<std::int32_t>(y),
                           static_cast<std::int32_t>(z)};
        if (positions_.contains(pos)) return true;
        if (positions_.size() >= limit_) {
            fail("Shape exceeds the configured block limit.");
            return false;
        }
        positions_.insert(pos);
        blocks_.push_back(pos);
        return true;
    }

    [[nodiscard]] bool failed() const noexcept { return failed_; }

    ShapeResult finish() {
        if (failed_) return {{}, error_};
        std::sort(blocks_.begin(), blocks_.end(), [](const BlockPos& a, const BlockPos& b) {
            return std::tie(a.x, a.y, a.z) < std::tie(b.x, b.y, b.z);
        });
        return {std::move(blocks_), {}};
    }

private:
    void fail(const char* message) {
        failed_ = true;
        error_ = message;
    }

    std::size_t limit_;
    std::size_t scan_limit_;
    std::size_t scans_{0};
    bool failed_{false};
    std::string error_;
    std::unordered_set<BlockPos, PosHash> positions_;
    std::vector<BlockPos> blocks_;
};

I64 abs_diff(std::int32_t a, std::int32_t b) {
    return std::llabs(static_cast<I64>(a) - static_cast<I64>(b));
}

bool on_box_shell(I64 x, I64 y, I64 z,
                  I64 min_x, I64 max_x, I64 min_y, I64 max_y,
                  I64 min_z, I64 max_z) {
    return x == min_x || x == max_x || y == min_y || y == max_y ||
           z == min_z || z == max_z;
}

void generate_line(const ShapeRequest& r, Emitter& out) {
    const I64 dx = static_cast<I64>(r.end.x) - r.start.x;
    const I64 dy = static_cast<I64>(r.end.y) - r.start.y;
    const I64 dz = static_cast<I64>(r.end.z) - r.start.z;
    const I64 steps = std::max({std::llabs(dx), std::llabs(dy), std::llabs(dz)});
    if (steps == 0) {
        out.consider(r.start.x, r.start.y, r.start.z);
        return;
    }
    for (I64 i = 0; i <= steps && !out.failed(); ++i) {
        const long double t = static_cast<long double>(i) / static_cast<long double>(steps);
        out.consider(std::llround(r.start.x + dx * t),
                     std::llround(r.start.y + dy * t),
                     std::llround(r.start.z + dz * t));
    }
}

void generate_wall(const ShapeRequest& r, Emitter& out) {
    const I64 dx = abs_diff(r.start.x, r.end.x);
    const I64 dz = abs_diff(r.start.z, r.end.z);
    const I64 min_y = std::min(r.start.y, r.end.y);
    const I64 max_y = std::max(r.start.y, r.end.y);

    if (dx >= dz) {
        const I64 min_x = std::min(r.start.x, r.end.x);
        const I64 max_x = std::max(r.start.x, r.end.x);
        const I64 z = std::llround((static_cast<long double>(r.start.z) + r.end.z) / 2.0L);
        for (I64 y = min_y; y <= max_y && !out.failed(); ++y) {
            for (I64 x = min_x; x <= max_x && !out.failed(); ++x) {
                if (!r.hollow || x == min_x || x == max_x || y == min_y || y == max_y)
                    out.consider(x, y, z);
            }
        }
    } else {
        const I64 min_z = std::min(r.start.z, r.end.z);
        const I64 max_z = std::max(r.start.z, r.end.z);
        const I64 x = std::llround((static_cast<long double>(r.start.x) + r.end.x) / 2.0L);
        for (I64 y = min_y; y <= max_y && !out.failed(); ++y) {
            for (I64 z = min_z; z <= max_z && !out.failed(); ++z) {
                if (!r.hollow || z == min_z || z == max_z || y == min_y || y == max_y)
                    out.consider(x, y, z);
            }
        }
    }
}

void generate_floor(const ShapeRequest& r, Emitter& out) {
    const I64 min_x = std::min(r.start.x, r.end.x);
    const I64 max_x = std::max(r.start.x, r.end.x);
    const I64 min_z = std::min(r.start.z, r.end.z);
    const I64 max_z = std::max(r.start.z, r.end.z);
    for (I64 z = min_z; z <= max_z && !out.failed(); ++z) {
        for (I64 x = min_x; x <= max_x && !out.failed(); ++x) {
            if (!r.hollow || x == min_x || x == max_x || z == min_z || z == max_z)
                out.consider(x, r.start.y, z);
        }
    }
}

void generate_cube(const ShapeRequest& r, Emitter& out) {
    const I64 min_x = std::min(r.start.x, r.end.x);
    const I64 max_x = std::max(r.start.x, r.end.x);
    const I64 min_y = std::min(r.start.y, r.end.y);
    const I64 max_y = std::max(r.start.y, r.end.y);
    const I64 min_z = std::min(r.start.z, r.end.z);
    const I64 max_z = std::max(r.start.z, r.end.z);
    for (I64 y = min_y; y <= max_y && !out.failed(); ++y) {
        for (I64 z = min_z; z <= max_z && !out.failed(); ++z) {
            for (I64 x = min_x; x <= max_x && !out.failed(); ++x) {
                if (!r.hollow || on_box_shell(x, y, z, min_x, max_x, min_y, max_y, min_z, max_z))
                    out.consider(x, y, z);
            }
        }
    }
}

void generate_circle(const ShapeRequest& r, Emitter& out) {
    const I64 radius = std::max(abs_diff(r.start.x, r.end.x), abs_diff(r.start.z, r.end.z));
    const long double outer2 = static_cast<long double>(radius) * radius;
    const long double inner_radius = std::max<I64>(0, radius - 1);
    const long double inner2 = inner_radius * inner_radius;
    for (I64 z = -radius; z <= radius && !out.failed(); ++z) {
        for (I64 x = -radius; x <= radius && !out.failed(); ++x) {
            const long double d2 = static_cast<long double>(x) * x + static_cast<long double>(z) * z;
            if (d2 <= outer2 && (!r.hollow || d2 >= inner2))
                out.consider(static_cast<I64>(r.start.x) + x, r.start.y,
                             static_cast<I64>(r.start.z) + z);
        }
    }
}

void generate_cylinder(const ShapeRequest& r, Emitter& out) {
    const I64 radius = std::max(abs_diff(r.start.x, r.end.x), abs_diff(r.start.z, r.end.z));
    const I64 min_y = std::min(r.start.y, r.end.y);
    const I64 max_y = std::max(r.start.y, r.end.y);
    const long double outer2 = static_cast<long double>(radius) * radius;
    const long double inner_radius = std::max<I64>(0, radius - 1);
    const long double inner2 = inner_radius * inner_radius;
    for (I64 y = min_y; y <= max_y && !out.failed(); ++y) {
        for (I64 z = -radius; z <= radius && !out.failed(); ++z) {
            for (I64 x = -radius; x <= radius && !out.failed(); ++x) {
                const long double d2 = static_cast<long double>(x) * x + static_cast<long double>(z) * z;
                const bool shell = d2 >= inner2 || y == min_y || y == max_y;
                if (d2 <= outer2 && (!r.hollow || shell))
                    out.consider(static_cast<I64>(r.start.x) + x, y,
                                 static_cast<I64>(r.start.z) + z);
            }
        }
    }
}

void generate_sphere(const ShapeRequest& r, Emitter& out) {
    const I64 dx = abs_diff(r.start.x, r.end.x);
    const I64 dy = abs_diff(r.start.y, r.end.y);
    const I64 dz = abs_diff(r.start.z, r.end.z);
    const long double radius = std::sqrt(static_cast<long double>(dx) * dx +
                                         static_cast<long double>(dy) * dy +
                                         static_cast<long double>(dz) * dz);
    const I64 bound = static_cast<I64>(std::ceil(radius));
    const long double outer2 = radius * radius;
    const long double inner_radius = std::max(0.0L, radius - 1.0L);
    const long double inner2 = inner_radius * inner_radius;
    for (I64 y = -bound; y <= bound && !out.failed(); ++y) {
        for (I64 z = -bound; z <= bound && !out.failed(); ++z) {
            for (I64 x = -bound; x <= bound && !out.failed(); ++x) {
                const long double d2 = static_cast<long double>(x) * x +
                                       static_cast<long double>(y) * y +
                                       static_cast<long double>(z) * z;
                if (d2 <= outer2 && (!r.hollow || d2 >= inner2))
                    out.consider(static_cast<I64>(r.start.x) + x,
                                 static_cast<I64>(r.start.y) + y,
                                 static_cast<I64>(r.start.z) + z);
            }
        }
    }
}

} // namespace

ShapeResult generate_shape(const ShapeRequest& request) {
    if (request.max_blocks == 0) return {{}, "The block limit must be greater than zero."};
    if (request.max_blocks > kHardBlockLimit)
        return {{}, "The block limit cannot exceed 1,000,000."};

    Emitter out(request.max_blocks);
    switch (request.mode) {
    case ShapeMode::Line:     generate_line(request, out); break;
    case ShapeMode::Wall:     generate_wall(request, out); break;
    case ShapeMode::Floor:    generate_floor(request, out); break;
    case ShapeMode::Cube:     generate_cube(request, out); break;
    case ShapeMode::Circle:   generate_circle(request, out); break;
    case ShapeMode::Cylinder: generate_cylinder(request, out); break;
    case ShapeMode::Sphere:   generate_sphere(request, out); break;
    }
    return out.finish();
}

} // namespace levibuild::core
