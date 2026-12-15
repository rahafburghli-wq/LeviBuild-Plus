#include "BuildConfig.hpp"
#include "BuildMenuUi.hpp"
#include "WorldPreview.hpp"

#include <algorithm>
#include <atomic>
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
constexpr std::string_view kOpenMenuButtonId = "levibuild_plus.open_menu";
constexpr std::string_view kPointAButtonId = "levibuild_plus.mark_a";
constexpr std::string_view kPointBButtonId = "levibuild_plus.mark_b";
constexpr std::string_view kClearButtonId = "levibuild_plus.clear";

constexpr std::string_view kBuildIcon = R"svg(
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">
  <path d="M4 20h4l10.7-10.7a2.1 2.1 0 0 0-4-1.6L4 18.4V20Z" fill="none" stroke="#FFFFFF" stroke-width="1.8" stroke-linejoin="round"/>
  <path d="m13.8 6.4 3.8 3.8M4 4h6v6H4z" fill="none" stroke="#FFFFFF" stroke-width="1.8" stroke-linejoin="round"/>
</svg>)svg";

constexpr std::string_view kMarkAIcon = R"svg(
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">
  <circle cx="12" cy="12" r="7.5" fill="none" stroke="#FFFFFF" stroke-width="1.8"/>
  <path d="M12 2.5v4M12 17.5v4M2.5 12h4M17.5 12h4" fill="none" stroke="#FFFFFF" stroke-width="1.8" stroke-linecap="round"/>
  <circle cx="12" cy="12" r="2" fill="#FFFFFF"/>
</svg>)svg";

constexpr std::string_view kMarkBIcon = R"svg(
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">
  <path d="M12 21s7-6.1 7-12a7 7 0 1 0-14 0c0 5.9 7 12 7 12Z" fill="none" stroke="#FFFFFF" stroke-width="1.8" stroke-linejoin="round"/>
  <circle cx="12" cy="9" r="2.4" fill="none" stroke="#FFFFFF" stroke-width="1.8"/>
</svg>)svg";

constexpr std::string_view kClearIcon = R"svg(
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">
  <path d="m6 6 12 12M18 6 6 18" fill="none" stroke="#FFFFFF" stroke-width="2" stroke-linecap="round"/>
</svg>)svg";

constexpr std::string_view kBuilderMenuSchema = R"json({
  "version": 2,
  "default_category": "builder",
  "categories": [
    {
      "id": "builder",
      "title": "Builder",
      "description": "Choose a shape, set its fill style and mark the two points for your preview."
    },
    {
      "id": "preview",
      "title": "Preview & Safety",
      "description": "Control the ghost preview and keep large shapes within a safe block limit."
    },
    {
      "id": "guide",
      "title": "Quick Guide",
      "description": "A simple touch-first workflow for building in your world."
    }
  ],
  "nodes": [
    {
      "id": "shape-section",
      "category": "builder",
      "type": "section",
      "title": "Build mode",
      "section": "Shape"
    },
    {
      "id": "selected-tool",
      "key": "selectedTool",
      "category": "builder",
      "type": "choice",
      "title": "Shape",
      "description": "Choose the shape to preview between point A and point B.",
      "style": "chips",
      "default_value": "1",
      "options": [
        {"value": "0", "label": "Line", "description": "A straight row of blocks."},
        {"value": "1", "label": "Wall", "description": "A vertical rectangular wall."},
        {"value": "2", "label": "Floor", "description": "A flat rectangular floor."},
        {"value": "3", "label": "Cube", "description": "A 3D rectangular volume."},
        {"value": "4", "label": "Circle", "description": "A circular outline or filled disk."},
        {"value": "5", "label": "Cylinder", "description": "A cylindrical outline or solid."},
        {"value": "6", "label": "Sphere", "description": "A spherical outline or solid."}
      ]
    },
    {
      "id": "fill-style",
      "key": "hollow",
      "category": "builder",
      "type": "choice",
      "title": "Fill style",
      "description": "Filled creates a solid shape. Hollow creates its outer shell.",
      "style": "segmented",
      "default_value": "false",
      "options": [
        {"value": "false", "label": "Filled"},
        {"value": "true", "label": "Hollow"}
      ]
    },
    {
      "id": "anchor-section",
      "category": "builder",
      "type": "section",
      "title": "Set your anchors",
      "section": "Anchors"
    },
    {
      "id": "mark-a",
      "key": "markA",
      "category": "builder",
      "type": "button",
      "title": "Mark point A",
      "description": "Aim at the first block, then tap to save the starting point.",
      "action_value": "true"
    },
    {
      "id": "mark-b",
      "key": "markB",
      "category": "builder",
      "type": "button",
      "title": "Mark point B",
      "description": "Aim at the second block, then tap to update the shape preview.",
      "action_value": "true"
    },
    {
      "id": "clear-preview",
      "key": "clearPreview",
      "category": "builder",
      "type": "button",
      "title": "Clear preview",
      "description": "Remove both saved points and hide the current shape preview.",
      "action_value": "true"
    },
    {
      "id": "build-shape",
      "key": "buildShape",
      "category": "builder",
      "type": "button",
      "title": "Build Shape",
      "description": "Place the preview with the block in your main hand. Requires Creative mode in a local world; directional blocks use their default orientation.",
      "action_value": "true"
    },
    {
      "id": "preview-section",
      "category": "preview",
      "type": "section",
      "title": "Preview",
      "section": "Preview"
    },
    {
      "id": "preview-enabled",
      "key": "previewEnabled",
      "category": "preview",
      "type": "toggle",
      "title": "Show shape preview",
      "description": "Render the green wireframe before any build action.",
      "default_value": "true"
    },
    {
      "id": "max-blocks",
      "key": "maxBlocks",
      "category": "preview",
      "type": "slider_int",
      "title": "Preview block limit",
      "description": "Reject preview shapes that exceed this limit.",
      "default_value": "4096",
      "min_value": "1",
      "max_value": "8192",
      "step": "64",
      "unit": "blocks"
    },
    {
      "id": "preview-note",
      "category": "preview",
      "type": "info",
      "title": "Build requirements",
      "description": "Build Shape places the selected shape with the block in your main hand. It is restricted to Creative mode in a local single-player/host world, runs in small batches, and cannot be undone. Remote servers, survival inventory handling and directional block-state rotation are not supported yet."
    },
    {
      "id": "how-to",
      "category": "guide",
      "type": "info",
      "title": "Build in four steps",
      "description": "1. Enter a local Creative world and hold the block you want to place. 2. Pick a shape. 3. Aim at blocks and press Mark point A, then Mark point B. 4. Check the green preview, then press Build Shape. Use Clear preview to start again."
    },
    {
      "id": "touch-tip",
      "category": "guide",
      "type": "info",
      "title": "Touch controls",
      "description": "The Build button opens this panel. The A, B and Clear floating buttons are quick shortcuts and can be repositioned with LeviLauncher HUD editing."
    }
  ]
})json";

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
        getSelf().getLogger().info("LeviBuild+: configuration loaded");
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
                    "A touch-first shape builder inspired by Java building mods. "
                    "Choose a shape, mark two blocks and inspect the preview.")
                .defaultEnabled(true)
                .config("selectedTool", "Building Shape",
                        pl::modmenu::ConfigType::Radio,
                        std::to_string(toolToIndex(config.selectedTool)),
                        std::string(levibuild::kBuildToolOptions))
                .config("hollow", "Hollow Shape",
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

        if (!pl::modmenu::setConfigSchemaJson(kModuleId, kBuilderMenuSchema)) {
            getSelf().getLogger().warn(
                "LeviBuild+: modern Builder menu schema was rejected; using basic settings.");
        }

        levibuild::android::ui::initialize(kModuleId, {
            [](int index) {
                instance().handleConfigChanged(
                    kModuleId, "selectedTool", std::to_string(index));
            },
            [](bool hollow) {
                instance().handleConfigChanged(
                    kModuleId, "hollow", hollow ? "true" : "false");
            },
            [] {
                onBuilderButtonEvent(
                    kPointAButtonId, pl::modmenu::ButtonEvent::Click, 1.0f);
            },
            [] {
                onBuilderButtonEvent(
                    kPointBButtonId, pl::modmenu::ButtonEvent::Click, 1.0f);
            },
            [] {
                onBuilderButtonEvent(
                    kClearButtonId, pl::modmenu::ButtonEvent::Click, 1.0f);
            },
            [] {
                if (!levibuild::android::preview::requestBuild()) {
                    instance().getSelf().getLogger().warn(
                        "LeviBuild+: Build Shape was not queued; check the in-game log for details.");
                }
            },
            [] {
                pl::modmenu::requestOpenMenu();
            }
        });

        const bool openRegistered =
            pl::modmenu::ButtonBuilder(std::string(kOpenMenuButtonId), "LeviBuild+ Builder")
                .moduleId(std::string(kModuleId))
                .modId(getSelf().getId())
                .label("Build")
                .behavior(pl::modmenu::ButtonBehavior::Click)
                .defaultVisible(true)
                .stylePreset(pl::modmenu::ButtonStylePreset::Accent)
                .styleColors(0xCC20282C, 0xFF4AE0A0, 0x994AE0A0)
                .textColor(0xFFFFFFFF)
                .activeTextColor(0xFF101010)
                .sizeScale(1.05f, 1.0f)
                .svgIcon(std::string(kBuildIcon), false)
                .onEvent(onBuilderButtonEvent)
                .registerButton();

        const bool aRegistered =
            pl::modmenu::ButtonBuilder(std::string(kPointAButtonId), "LeviBuild+ Mark A")
                .moduleId(std::string(kModuleId))
                .modId(getSelf().getId())
                .label("A")
                .behavior(pl::modmenu::ButtonBehavior::Click)
                .defaultVisible(true)
                .stylePreset(pl::modmenu::ButtonStylePreset::Accent)
                .styleColors(0xCC20282C, 0xFF4AE0A0, 0x994AE0A0)
                .textColor(0xFFFFFFFF)
                .activeTextColor(0xFF101010)
                .sizeScale(0.9f, 0.95f)
                .svgIcon(std::string(kMarkAIcon), false)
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
                .styleColors(0xCC20282C, 0xFF4AE0A0, 0x994AE0A0)
                .textColor(0xFFFFFFFF)
                .activeTextColor(0xFF101010)
                .sizeScale(0.9f, 0.95f)
                .svgIcon(std::string(kMarkBIcon), false)
                .onEvent(onBuilderButtonEvent)
                .registerButton();

        const bool clearRegistered =
            pl::modmenu::ButtonBuilder(std::string(kClearButtonId), "LeviBuild+ Clear Preview")
                .moduleId(std::string(kModuleId))
                .modId(getSelf().getId())
                .label("Clear")
                .behavior(pl::modmenu::ButtonBehavior::Click)
                .defaultVisible(true)
                .stylePreset(pl::modmenu::ButtonStylePreset::Keycap)
                .styleColors(0xCC30343A, 0xFF626D78, 0xAA89939D)
                .textColor(0xFFFFFFFF)
                .activeTextColor(0xFFFFFFFF)
                .sizeScale(1.0f, 0.95f)
                .svgIcon(std::string(kClearIcon), false)
                .onEvent(onBuilderButtonEvent)
                .registerButton();

        if (!openRegistered || !aRegistered || !bRegistered || !clearRegistered) {
            getSelf().getLogger().warn(
                "LeviBuild+: one or more touch buttons failed to register");
        }

        getSelf().getLogger().info(
            "LeviBuild+: Builder panel and touch shortcuts registered");
        return true;
    }

    bool disable() {
        levibuild::android::ui::close();
        pl::modmenu::unregisterButton(kOpenMenuButtonId);
        pl::modmenu::unregisterButton(kPointAButtonId);
        pl::modmenu::unregisterButton(kPointBButtonId);
        pl::modmenu::unregisterButton(kClearButtonId);
        pl::modmenu::unregisterModule(kModuleId);
        levibuild::android::preview::shutdown();
        getSelf().getLogger().info("LeviBuild+ disabled");
        return true;
    }

    bool unload() {
        levibuild::android::ui::close();
        pl::modmenu::unregisterButton(kOpenMenuButtonId);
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
    std::atomic_bool mPointASet{false};
    std::atomic_bool mPointBSet{false};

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
            if (!enabled) {
                levibuild::android::ui::close();
            }
            instance().getSelf().getLogger().info(
                "LeviBuild+ settings module {}", enabled ? "enabled" : "disabled");
        }
    }

    void refreshBuilderUi() {
        levibuild::android::ui::refresh(
            configSnapshot(),
            mPointASet.load(std::memory_order_relaxed),
            mPointBSet.load(std::memory_order_relaxed));
    }

    static void onBuilderButtonEvent(std::string_view buttonId,
                                     pl::modmenu::ButtonEvent event,
                                     float) {
        if (event != pl::modmenu::ButtonEvent::Click) return;
        auto& self = instance();

        if (buttonId == kOpenMenuButtonId) {
            levibuild::android::ui::open(
                self.configSnapshot(),
                self.mPointASet.load(std::memory_order_relaxed),
                self.mPointBSet.load(std::memory_order_relaxed));
            return;
        }

        if (buttonId == kClearButtonId) {
            levibuild::android::preview::clearSelection();
            self.mPointASet.store(false, std::memory_order_relaxed);
            self.mPointBSet.store(false, std::memory_order_relaxed);
            self.getSelf().getLogger().info("LeviBuild+: preview cleared");
            self.refreshBuilderUi();
            return;
        }

        if (!levibuild::android::preview::available()) {
            levibuild::android::preview::initialize();
        }
        if (!levibuild::android::preview::available()) {
            self.getSelf().getLogger().warn(
                "LeviBuild+: world hooks are still unavailable; enter a world and try again.");
            return;
        }

        if (buttonId == kPointAButtonId) {
            if (levibuild::android::preview::markFirstPoint()) {
                self.mPointASet.store(true, std::memory_order_relaxed);
                self.mPointBSet.store(false, std::memory_order_relaxed);
                self.getSelf().getLogger().info("LeviBuild+: point A marked");
                self.refreshBuilderUi();
            } else {
                self.getSelf().getLogger().warn(
                    "LeviBuild+: aim at a block before pressing A.");
            }
        } else if (buttonId == kPointBButtonId) {
            if (levibuild::android::preview::markSecondPoint()) {
                self.mPointBSet.store(true, std::memory_order_relaxed);
                self.getSelf().getLogger().info(
                    "LeviBuild+: point B marked; wireframe preview updated");
                self.refreshBuilderUi();
            } else {
                self.getSelf().getLogger().warn(
                    "LeviBuild+: mark A first, aim at a block, then press B. "
                    "The shape may also exceed the preview safety limit.");
            }
        }
    }

    void handleConfigChanged(std::string_view moduleId,
                             std::string_view key,
                             std::string_view value) {
        if (moduleId != kModuleId) return;

        if (key == "markA") {
            onBuilderButtonEvent(kPointAButtonId, pl::modmenu::ButtonEvent::Click, 1.0f);
            return;
        }
        if (key == "markB") {
            onBuilderButtonEvent(kPointBButtonId, pl::modmenu::ButtonEvent::Click, 1.0f);
            return;
        }
        if (key == "clearPreview") {
            onBuilderButtonEvent(kClearButtonId, pl::modmenu::ButtonEvent::Click, 1.0f);
            return;
        }
        if (key == "buildShape") {
            if (!levibuild::android::preview::requestBuild()) {
                getSelf().getLogger().warn(
                    "LeviBuild+: Build Shape could not be queued. Check the in-game log for the reason.");
            }
            return;
        }

        BuildConfig updated;
        bool saved = true;
        {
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

            updated = config;
            saved = mConfig->save();
        }

        applyPreviewSettings(updated);
        levibuild::android::ui::refresh(
            updated,
            mPointASet.load(std::memory_order_relaxed),
            mPointBSet.load(std::memory_order_relaxed));
        if (!saved) {
            getSelf().getLogger().warn("Could not save LeviBuild+ settings");
        }
    }
};

} // namespace

PL_REGISTER_MOD(LeviBuildMod, LeviBuildMod::instance())
