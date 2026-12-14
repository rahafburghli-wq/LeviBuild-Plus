#include "BuildConfig.hpp"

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

int toolToIndex(BuildTool tool) {
    return static_cast<int>(tool);
}

BuildTool toolFromIndex(int index, BuildTool fallback) {
    if (index < 0 || index > 6) return fallback;
    return static_cast<BuildTool>(index);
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
        getSelf().getLogger().info("LeviBuild+ loaded; Android native menu is ready");
        return true;
    }

    bool enable() {
        const auto config = configSnapshot();

        const bool registered =
            pl::modmenu::ModuleBuilder(std::string(kModuleId), "LeviBuild+")
                .modId(getSelf().getId())
                .description(
                    "Android building tools. Shape preview and world placement "
                    "are still under development.")
                .defaultEnabled(true)
                .config("selectedTool", "Building Tool",
                        pl::modmenu::ConfigType::Radio,
                        std::to_string(toolToIndex(config.selectedTool)),
                        std::string(levibuild::kBuildToolOptions))
                .config("hollow", "Hollow Shapes",
                        pl::modmenu::ConfigType::Toggle,
                        boolValue(config.hollow))
                .config("previewEnabled", "Preview Before Building",
                        pl::modmenu::ConfigType::Toggle,
                        boolValue(config.previewEnabled))
                .config("maxBlocks", "Maximum Blocks",
                        pl::modmenu::ConfigType::SliderInt,
                        std::to_string(config.maxBlocks), "1", "50000")
                .onConfigChanged(onConfigChanged)
                .onToggle(onModuleToggle)
                .registerModule();

        if (registered) {
            getSelf().getLogger().info("Registered LeviBuild+ builder settings");
        } else {
            getSelf().getLogger().error("Failed to register LeviBuild+ settings");
        }
        return registered;
    }

    bool disable() {
        pl::modmenu::unregisterModule(kModuleId);
        getSelf().getLogger().info("LeviBuild+ menu disabled");
        return true;
    }

    bool unload() {
        pl::modmenu::unregisterModule(kModuleId);
        std::lock_guard lock(mConfigMutex);
        mConfig.reset();
        getSelf().getLogger().info("LeviBuild+ unloaded");
        return true;
    }

private:
    ll::mod::NativeMod& mSelf;
    mutable std::mutex mConfigMutex;
    std::optional<pl::config::ConfigFile<BuildConfig>> mConfig;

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
            config.maxBlocks = std::clamp(parseInteger(value, config.maxBlocks), 1, 50000);
        } else {
            return;
        }

        if (!mConfig->save()) {
            getSelf().getLogger().warn("Could not save LeviBuild+ settings");
        }
    }
};

} // namespace

PL_REGISTER_MOD(LeviBuildMod, LeviBuildMod::instance())
