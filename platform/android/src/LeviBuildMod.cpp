#include "BuildConfig.hpp"
#include "WorldPreview.hpp"

#include <algorithm>
#include <charconv>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

namespace {

using levibuild::BuildConfig;
using levibuild::BuildTool;

constexpr std::string_view kModuleId = "levibuild_plus.builder";
constexpr std::string_view kPointAButtonId = "levibuild_plus.mark_a";
constexpr std::string_view kPointBButtonId = "levibuild_plus.mark_b";
constexpr std::string_view kClearButtonId = "levibuild_plus.clear";

int toolToIndex(BuildTool tool) {
    return static_cast<int>(tool);
}

BuildTool toolFromIndex(int index, BuildTool fallback) {
    if (index < 0 || index > 6) return fallback;
    return static_cast<BuildTool>(index);
}

levibuild::core::ShapeMode toShapeMode(BuildTool tool) {
    using levibuild::core::ShapeMode;
    switch (tool) {
    case BuildTool::Line: return ShapeMode::Line;
    case BuildTool::Wall: return ShapeMode::Wall;
    case BuildTool::Floor: return ShapeMode::Floor;
    case BuildTool::Cube: return ShapeMode::Cube;
    case BuildTool::Circle: return ShapeMode::Circle;
    case BuildTool::Cylinder: return ShapeMode::Cylinder;
    case BuildTool::Sphere: return ShapeMode::Sphere;
    }
    return ShapeMode::Wall;
}

std::string boolValue(bool value) {
    return value ? "true" : "false";
}

int parseInteger(std::string_view value, int fallback) {
    int parsed{};
    const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (result.ec != std::errc{} || result.ptr != value.data() + value.size())
        return fallback;
    return parsed;
}

bool parseBoolean(std::string_view value, bool fallback) {
    if (value == "true" || value == "1" || value == "on") return true;
    if (value == "false" || value == "0" || value == "off") return false;
    return fallback;
}

class LeviBuildMod {
public:
    static LeviBuildMod& instance() {
        static LeviBuildMod mod;
        return mod;
    }

    LeviBuildMod() : mSelf(*ll::mod::NativeMod::current()) {}

    [[nodiscard]] ll::mod::NativeMod& getSelf() const {
        return mSelf;
    }

    bool load() {
        std::lock_guard lock(mConfigMutex);
        mConfig.emplace();
        if (!mConfig->load()) {
            getSelf().getLogger().error("LeviBuild+: failed to load configuration");
            mConfig.reset();
            return false;
        }
        applyPreviewSettings(mConfig->value());
        getSelf().getLogger().info("LeviBuild+ loaded; Android settings are ready");
        return true;
    }

    bool enable() {
        const auto config = configSnapshot();
        applyPreviewSettings(config);

        if (!levibuild::android::preview::initialize()) {
            getSelf().getLogger().warn(
                "LeviBuild+: world preview hooks are unavailable for this Minecraft build.");
        }

        const bool moduleRegistered =
            pl::modmenu::ModuleBuilder(std::string(kModuleId), "LeviBuild+")
                .modId(getSelf().getId())
                .description(
                    "Touch building preview: mark two blocks to see a wireframe "
                    "for the selected shape. Placement is not implemented yet.")
                .defaultEnabled(true)
                .config("selectedTool", "Building Tool",
                        pl::modmenu::ConfigType::Radio,
                        std::to_string(toolToIndex(config.selectedTool)),
                        std::string(levibuild::kBuildToolOptions))
                .config("hollow", "Hollow Shapes",
                        pl::modmenu::ConfigType::Toggle,
                        boolValue(config.hollow))
                .config("previewEnabled", "Preview Enabled",
                        pl::modmenu::ConfigType::Toggle,
                        boolValue(config.previewEnabled))
                .config("maxBlocks", "Preview Block Limit",
                        pl::modmenu::ConfigType::SliderInt,
                        std::to_string(config.maxBlocks), "1", "8192")
                .onConfigChanged(onConfigChanged)
                .onToggle(onModuleToggle)
                .registerModule();

        if (!moduleRegistered) {
            getSelf().getLogger().error("Failed to register LeviBuild+ settings");
            levibuild::android::preview::shutdown();
            return false;
        }

        const bool aRegistered =
            pl::modmenu::ButtonBuilder(std::string(kPointAButtonId), "LeviBuild+ Mark A")
                .moduleId(std::string(kModuleId))
                .modId(getSelf().getId())
                .label("A")
                .behavior(pl::modmenu::ButtonBehavior::Click)
                .defaultVisible(true)
                .stylePreset(pl::modmenu::ButtonStylePreset::Accent)
                .onEvent(onBuilderButtonEvent)
                .registerButton();

        const bool bRegistered =
            pl::modmenu::ButtonBuilder(std::string(kPointBButtonId), "LeviBuild+ Mark B")
                .moduleId(std::string(kModuleId))
                .modId(getSelf().getId())
                .label("B")
                .behavior(pl::modmenu::ButtonBehavior::Click)
                .defaultVisible(true)
                .stylePreset(pl::modmenu::ButtonStylePreset::Accent)
                .onEvent(onBuilderButtonEvent)
                .registerButton();

        const bool clearRegistered =
            pl::modmenu::ButtonBuilder(std::string(kClearButtonId), "LeviBuild+ Clear Preview")
                .moduleId(std::string(kModuleId))
                .modId(getSelf().getId())
                .label("Clear")
                .behavior(pl::modmenu::ButtonBehavior::Click)
                .defaultVisible(true)
                .onEvent(onBuilderButtonEvent)
                .registerButton();

        if (!aRegistered || !bRegistered || !clearRegistered) {
            getSelf().getLogger().warn("LeviBuild+: one or more touch buttons failed to register");
        }
        getSelf().getLogger().info("LeviBuild+ settings and touch preview controls registered");
        return true;
    }

    bool disable() {
        pl::modmenu::unregisterButton(kPointAButtonId);
        pl::modmenu::unregisterButton(kPointBButtonId);
        pl::modmenu::unregisterButton(kClearButtonId);
        pl::modmenu::unregisterModule(kModuleId);
        levibuild::android::preview::shutdown();
        getSelf().getLogger().info("LeviBuild+ disabled");
        return true;
    }

    bool unload() {
        pl::modmenu::unregisterButton(kPointAButtonId);
        pl::modmenu::unregisterButton(kPointBButtonId);
        pl::modmenu::unregisterButton(kClearButtonId);
        pl::modmenu::unregisterModule(kModuleId);
        levibuild::android::preview::shutdown();
        std::lock_guard lock(mConfigMutex);
        mConfig.reset();
        getSelf().getLogger().info("LeviBuild+ unloaded");
        return true;
    }

private:
    ll::mod::NativeMod& mSelf;
    mutable std::mutex mConfigMutex;
    std::optional<pl::config::ConfigFile<BuildConfig>> mConfig;

    static void applyPreviewSettings(const BuildConfig& config) {
        levibuild::android::preview::setSettings(
            toShapeMode(config.selectedTool),
            config.hollow,
            static_cast<std::size_t>(std::clamp(config.maxBlocks, 1, 8192)),
            config.previewEnabled);
    }

    BuildConfig configSnapshot() const {
        std::lock_guard lock(mConfigMutex);
        return mConfig ? mConfig->value() : BuildConfig{};
    }

    static void onConfigChanged(std::string_view moduleId,
                                std::string_view key,
                                std::string_view value) {
        instance().handleConfigChanged(moduleId, key, value);
    }

    static void onModuleToggle(std::string_view moduleId, bool enabled) {
        if (moduleId == kModuleId) {
            instance().getSelf().getLogger().info(
                "LeviBuild+ settings module {}", enabled ? "enabled" : "disabled");
        }
    }

    static void onBuilderButtonEvent(std::string_view buttonId,
                                     pl::modmenu::ButtonEvent event,
                                     float) {
        if (event != pl::modmenu::ButtonEvent::Click) return;
        auto& self = instance();
        if (!levibuild::android::preview::available()) {
            self.getSelf().getLogger().warn(
                "LeviBuild+: preview is unavailable on this runtime; no point was marked.");
            return;
        }

        if (buttonId == kPointAButtonId) {
            if (levibuild::android::preview::markFirstPoint()) {
                self.getSelf().getLogger().info("LeviBuild+: point A marked");
            } else {
                self.getSelf().getLogger().warn(
                    "LeviBuild+: aim at a block before pressing A.");
            }
        } else if (buttonId == kPointBButtonId) {
            if (levibuild::android::preview::markSecondPoint()) {
                self.getSelf().getLogger().info(
                    "LeviBuild+: point B marked; wireframe preview updated");
            } else {
                self.getSelf().getLogger().warn(
                    "LeviBuild+: mark A first, aim at a block, then press B. "
                    "The shape may also exceed the preview safety limit.");
            }
        } else if (buttonId == kClearButtonId) {
            levibuild::android::preview::clearSelection();
            self.getSelf().getLogger().info("LeviBuild+: preview cleared");
        }
    }

    void handleConfigChanged(std::string_view moduleId,
                             std::string_view key,
                             std::string_view value) {
        if (moduleId != kModuleId) return;

        std::lock_guard lock(mConfigMutex);
        if (!mConfig) return;

        auto& config = mConfig->value();
        if (key == "selectedTool") {
            config.selectedTool =
                toolFromIndex(parseInteger(value, toolToIndex(config.selectedTool)),
                              config.selectedTool);
        } else if (key == "hollow") {
            config.hollow = parseBoolean(value, config.hollow);
        } else if (key == "previewEnabled") {
            config.previewEnabled = parseBoolean(value, config.previewEnabled);
        } else if (key == "maxBlocks") {
            config.maxBlocks = std::clamp(parseInteger(value, config.maxBlocks), 1, 8192);
        } else {
            return;
        }

        applyPreviewSettings(config);
        if (!mConfig->save()) {
            getSelf().getLogger().warn("Could not save LeviBuild+ settings");
        }
    }
};

} // namespace

PL_REGISTER_MOD(LeviBuildMod, LeviBuildMod::instance())
