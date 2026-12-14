#pragma once

#include <optional>
#include <string_view>

#include <pl/Config.hpp>

namespace levibuild {

enum class BuildTool {
    Line,
    Wall,
    Floor,
    Cube,
    Circle,
    Cylinder,
    Sphere,
};

struct BuildConfig {
    int version = 1;
    BuildTool selectedTool = BuildTool::Wall;
    bool hollow = false;
    bool previewEnabled = true;
    int maxBlocks = 4096;
};

inline constexpr std::string_view kBuildToolOptions =
    "Line,Wall,Floor,Cube,Circle,Cylinder,Sphere";

} // namespace levibuild

namespace pl::config {

template <> struct Schema<levibuild::BuildConfig> {
    static constexpr std::string_view title = "LeviBuild+";
    static constexpr std::string_view description =
        "Android building-tool preferences.";

    static constexpr FieldSchema field(std::string_view name) {
        if (name == "version")
            return {"Version", "Config schema version.", std::nullopt,
                    std::nullopt, true};
        if (name == "selectedTool")
            return {"Building Tool", "Shape tool selected in LeviBuild+.",
                    std::nullopt, std::nullopt, false};
        if (name == "hollow")
            return {"Hollow", "Use an outline instead of a filled shape.",
                    std::nullopt, std::nullopt, false};
        if (name == "previewEnabled")
            return {"Preview", "Preview a build before confirming placement.",
                    std::nullopt, std::nullopt, false};
        if (name == "maxBlocks")
            return {"Maximum Blocks", "Safety limit for one build operation.",
                    1, 50000, false};
        return {};
    }
};

} // namespace pl::config
