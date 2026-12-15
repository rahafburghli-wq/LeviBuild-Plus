#pragma once

#include <cstddef>

#include "levibuild/ShapeGenerator.hpp"

namespace levibuild::android::preview {

bool initialize();
void shutdown();

void setSettings(core::ShapeMode mode, bool hollow,
                 std::size_t maxBlocks, bool enabled);

bool markFirstPoint();
bool markSecondPoint();
void clearSelection();

bool requestBuild();
[[nodiscard]] bool buildAvailable();
[[nodiscard]] bool available();

} // namespace levibuild::android::preview
