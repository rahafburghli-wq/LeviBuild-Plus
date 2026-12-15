#pragma once

#include "BuildConfig.hpp"

#include <functional>
#include <string_view>

namespace levibuild::android::ui {

struct BuilderMenuCallbacks {
    std::function<void(int)> selectTool;
    std::function<void(bool)> setHollow;
    std::function<void()> markA;
    std::function<void()> markB;
    std::function<void()> clearPreview;
    std::function<void()> buildShape;
    std::function<void()> openSettings;
};

void initialize(std::string_view moduleId, BuilderMenuCallbacks callbacks);
void open(const BuildConfig& config, bool pointASet, bool pointBSet);
void refresh(const BuildConfig& config, bool pointASet, bool pointBSet);
void close();
[[nodiscard]] bool isOpen();

} // namespace levibuild::android::ui
