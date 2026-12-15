#include "WorldPreview.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

#include <pl/Logger.hpp>
#include <pl/Mod.hpp>
#include <pl/memory/Hook.hpp>
#include <pl/memory/Signature.hpp>

namespace levibuild::android::preview {
namespace {

// Runtime signatures and renderer offsets are based on the Android BedrockTools
// v1.5.17 public SDK (MIT licensed). Resolve them dynamically; do not use fixed
// addresses. If a signature cannot be resolved, preview hooks are not installed.
constexpr std::string_view kNormalTickSignature =
    "? ? ? FC ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 ? ? ? D1 54 D0 3B D5 F3 03 00 AA ? ? ? F9 ? ? ? F8 ? ? ? 39";
constexpr std::string_view kRenderLevelSignature =
    "? ? ? D1 ? ? ? FD ? ? ? 6D ? ? ? 6D ? ? ? 6D ? ? ? A9 ? ? ? F9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 57 D0 3B D5 F3 03 00 AA";
constexpr std::string_view kTessellatorBeginSignature =
    "? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 FD 03 00 91 ? ? ? 39 ? ? ? 39 08 01 09 2A";
constexpr std::string_view kTessellatorColorSignature =
    "? ? ? 52 ? ? ? 39 04 01 27 1E 00 08 24 1E 21 08 24 1E 42 08 24 1E 63 08 24 1E 08 00 38 1E";
constexpr std::string_view kTessellatorVertexSignature =
    "? ? ? D1 ? ? ? FD ? ? ? 6D ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 5B D0 3B D5 ? ? ? F9 ? ? ? F9 ? ? ? B9";
constexpr std::string_view kRenderMeshSignature =
    "? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 FD 03 00 91 ? ? ? D1 57 D0 3B D5 F6 03 00 AA E0 03 01 AA ? ? ? F9 F4 03 03 AA F5 03 02 AA";

constexpr std::string_view kMinecraftLibrary = "libminecraftpe.so";

// Android Bedrock renderer/world offsets referenced from BedrockTools v1.5.17.
constexpr std::size_t kActorLevelOffset = 0x1F0;
constexpr std::size_t kLevelHitResultWrapperOffset = 0x1C8;
constexpr std::size_t kHitResultTypeOffset = 24;
constexpr std::size_t kHitResultStartPositionOffset = 0;
constexpr std::size_t kHitResultPositionOffset = 44;
constexpr std::size_t kLevelRendererPlayerOffset = 0x440;
constexpr std::size_t kCameraPositionOffset = 0x61C;
constexpr std::size_t kSelectionBoxMaterialOffset = 0x1090;
constexpr std::size_t kScreenContextColorHolderOffset = 0x30;
constexpr std::size_t kShaderColorDirtyOffset = 0x10;
constexpr std::size_t kScreenContextTessellatorOffset = 0xB0;
constexpr std::size_t kRenderMeshDataSize = 0x58;

constexpr std::size_t kMaxPreviewBlocks = 8192;
constexpr std::size_t kMaxPreviewEdges = 30000;
constexpr std::size_t kEdgesPerBatch = 512;
constexpr int kBlockHitResultType = 0; // HitResultType::TILE

struct Vec3 {
    float x{};
    float y{};
    float z{};
};

struct Segment {
    float x1{};
    float y1{};
    float z1{};
    float x2{};
    float y2{};
    float z2{};
};

struct EdgeKey {
    core::BlockPos first;
    core::BlockPos second;
    friend bool operator==(const EdgeKey&, const EdgeKey&) = default;
};

struct EdgeHash {
    std::size_t operator()(const EdgeKey& edge) const noexcept {
        const auto hashPos = [](const core::BlockPos& p) {
            std::size_t seed = std::hash<std::int32_t>{}(p.x);
            seed ^= std::hash<std::int32_t>{}(p.y) + 0x9e3779b9U + (seed << 6U) + (seed >> 2U);
            seed ^= std::hash<std::int32_t>{}(p.z) + 0x9e3779b9U + (seed << 6U) + (seed >> 2U);
            return seed;
        };
        std::size_t seed = hashPos(edge.first);
        seed ^= hashPos(edge.second) + 0x9e3779b9U + (seed << 6U) + (seed >> 2U);
        return seed;
    }
};

using TickFn = void (*)(void*);
using RenderLevelFn = void (*)(void*, void*, void*);
using TessellatorBeginFn = void (*)(void*, void*, int, int, int);
using TessellatorColorFn = void (*)(void*, float, float, float, float);
using TessellatorVertexFn = void (*)(void*, float, float, float);
using RenderMeshFn = void (*)(void*, void*, void*, char*);

TickFn gTickOriginal = nullptr;
RenderLevelFn gRenderLevelOriginal = nullptr;
TessellatorBeginFn gTessellatorBegin = nullptr;
TessellatorColorFn gTessellatorColor = nullptr;
TessellatorVertexFn gTessellatorVertex = nullptr;
RenderMeshFn gRenderMesh = nullptr;

std::optional<pl::memory::HookHandle> gTickHook;
std::optional<pl::memory::HookHandle> gRenderLevelHook;
std::mutex gInstallMutex;
std::mutex gStateMutex;

bool gAvailable = false;
bool gPreviewEnabled = true;
bool gHollow = false;
std::size_t gMaxBlocks = 4096;
core::ShapeMode gShapeMode = core::ShapeMode::Wall;
bool gHasCurrentTarget = false;
core::BlockPos gCurrentTarget{};
bool gHasFirstPoint = false;
bool gHasSecondPoint = false;
core::BlockPos gFirstPoint{};
core::BlockPos gSecondPoint{};
std::vector<Segment> gPreviewSegments;

bool validPointer(const void* pointer) {
    return reinterpret_cast<std::uintptr_t>(pointer) > 0x10000;
}

bool finiteVec(const Vec3& value) {
    return std::isfinite(value.x) && std::isfinite(value.y) &&
           std::isfinite(value.z);
}

bool getBlockTarget(void* player, core::BlockPos& out) {
    if (!validPointer(player)) return false;

    auto* actorBytes = static_cast<std::byte*>(player);
    void* level = nullptr;
    std::memcpy(&level, actorBytes + kActorLevelOffset, sizeof(level));
    if (!validPointer(level)) return false;

    void* hitWrapper = nullptr;
    std::memcpy(&hitWrapper,
                static_cast<std::byte*>(level) + kLevelHitResultWrapperOffset,
                sizeof(hitWrapper));
    if (!validPointer(hitWrapper)) return false;

    auto* hit = static_cast<std::byte*>(hitWrapper);
    int hitType = -1;
    Vec3 rayStart{};
    Vec3 hitPosition{};
    std::memcpy(&hitType, hit + kHitResultTypeOffset, sizeof(hitType));
    if (hitType != kBlockHitResultType) return false;

    std::memcpy(&rayStart, hit + kHitResultStartPositionOffset, sizeof(rayStart));
    std::memcpy(&hitPosition, hit + kHitResultPositionOffset, sizeof(hitPosition));
    if (!finiteVec(rayStart) || !finiteVec(hitPosition)) return false;

    const float dx = rayStart.x - hitPosition.x;
    const float dy = rayStart.y - hitPosition.y;
    const float dz = rayStart.z - hitPosition.z;
    const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (!std::isfinite(length) || length < 0.001f || length > 16.0f) return false;

    // Move a tiny amount from the hit face toward the ray origin so floor()
    // resolves the block being targeted rather than the adjacent block.
    constexpr float epsilon = 0.002f;
    const float invLength = 1.0f / length;
    const float x = hitPosition.x + dx * invLength * epsilon;
    const float y = hitPosition.y + dy * invLength * epsilon;
    const float z = hitPosition.z + dz * invLength * epsilon;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;

    out = {
        static_cast<std::int32_t>(std::floor(x)),
        static_cast<std::int32_t>(std::floor(y)),
        static_cast<std::int32_t>(std::floor(z))
    };
    return true;
}

EdgeKey canonicalEdge(core::BlockPos a, core::BlockPos b) {
    if (std::tie(b.x, b.y, b.z) < std::tie(a.x, a.y, a.z)) {
        std::swap(a, b);
    }
    return {a, b};
}

bool makeSegments(const std::vector<core::BlockPos>& blocks,
                  std::vector<Segment>& out) {
    std::unordered_set<EdgeKey, EdgeHash> edges;
    edges.reserve(std::min<std::size_t>(blocks.size() * 12, kMaxPreviewEdges));

    const auto add = [&](core::BlockPos a, core::BlockPos b) {
        if (edges.size() >= kMaxPreviewEdges) return false;
        edges.insert(canonicalEdge(a, b));
        return true;
    };

    for (const auto& p : blocks) {
        const core::BlockPos p000{p.x, p.y, p.z};
        const core::BlockPos p100{p.x + 1, p.y, p.z};
        const core::BlockPos p010{p.x, p.y + 1, p.z};
        const core::BlockPos p110{p.x + 1, p.y + 1, p.z};
        const core::BlockPos p001{p.x, p.y, p.z + 1};
        const core::BlockPos p101{p.x + 1, p.y, p.z + 1};
        const core::BlockPos p011{p.x, p.y + 1, p.z + 1};
        const core::BlockPos p111{p.x + 1, p.y + 1, p.z + 1};

        if (!add(p000, p100) || !add(p010, p110) ||
            !add(p001, p101) || !add(p011, p111) ||
            !add(p000, p010) || !add(p100, p110) ||
            !add(p001, p011) || !add(p101, p111) ||
            !add(p000, p001) || !add(p100, p101) ||
            !add(p010, p011) || !add(p110, p111)) {
            return false;
        }
    }

    out.clear();
    out.reserve(edges.size());
    for (const auto& edge : edges) {
        out.push_back({
            static_cast<float>(edge.first.x),
            static_cast<float>(edge.first.y),
            static_cast<float>(edge.first.z),
            static_cast<float>(edge.second.x),
            static_cast<float>(edge.second.y),
            static_cast<float>(edge.second.z)
        });
    }
    return true;
}

bool rebuildPreviewLocked() {
    gPreviewSegments.clear();
    if (!gHasFirstPoint || !gHasSecondPoint || !gPreviewEnabled) return true;

    const auto maxBlocks = std::clamp<std::size_t>(gMaxBlocks, 1, kMaxPreviewBlocks);
    const core::ShapeRequest request{
        .mode = gShapeMode,
        .start = gFirstPoint,
        .end = gSecondPoint,
        .hollow = gHollow,
        .max_blocks = maxBlocks
    };
    const auto shape = core::generate_shape(request);
    if (!shape.ok()) return false;
    return makeSegments(shape.blocks, gPreviewSegments);
}

void tickDetour(void* player) {
    if (gTickOriginal) gTickOriginal(player);

    core::BlockPos target{};
    const bool hasTarget = getBlockTarget(player, target);
    std::lock_guard lock(gStateMutex);
    gHasCurrentTarget = hasTarget;
    if (hasTarget) gCurrentTarget = target;
}

class ScopedWhiteShaderColor {
public:
    explicit ScopedWhiteShaderColor(void* screenContext) {
        if (!validPointer(screenContext)) return;
        auto* context = static_cast<std::byte*>(screenContext);
        std::memcpy(&mHolder, context + kScreenContextColorHolderOffset,
                    sizeof(mHolder));
        if (!validPointer(mHolder)) return;
        std::memcpy(mSaved.data(), mHolder, sizeof(mSaved));
        const std::array<float, 4> white{1.0f, 1.0f, 1.0f, 1.0f};
        std::memcpy(mHolder, white.data(), sizeof(white));
        mHolder[kShaderColorDirtyOffset] = std::byte{1};
    }

    ~ScopedWhiteShaderColor() {
        if (!mHolder) return;
        std::memcpy(mHolder, mSaved.data(), sizeof(mSaved));
        mHolder[kShaderColorDirtyOffset] = std::byte{1};
    }

    [[nodiscard]] bool valid() const noexcept { return mHolder != nullptr; }

    ScopedWhiteShaderColor(const ScopedWhiteShaderColor&) = delete;
    ScopedWhiteShaderColor& operator=(const ScopedWhiteShaderColor&) = delete;

private:
    std::byte* mHolder = nullptr;
    std::array<float, 4> mSaved{};
};

void renderPreview(void* levelRenderer, void* screenContext) {
    std::vector<Segment> segments;
    {
        std::lock_guard lock(gStateMutex);
        if (!gPreviewEnabled || gPreviewSegments.empty()) return;
        segments = gPreviewSegments;
    }

    if (!gTessellatorBegin || !gTessellatorColor ||
        !gTessellatorVertex || !gRenderMesh ||
        !validPointer(levelRenderer) || !validPointer(screenContext)) {
        return;
    }

    auto* rendererBytes = static_cast<std::byte*>(levelRenderer);
    void* playerRenderer = nullptr;
    std::memcpy(&playerRenderer, rendererBytes + kLevelRendererPlayerOffset,
                sizeof(playerRenderer));
    if (!validPointer(playerRenderer)) return;

    const auto* playerRendererBytes = static_cast<const std::byte*>(playerRenderer);
    Vec3 camera{};
    std::memcpy(&camera, playerRendererBytes + kCameraPositionOffset,
                sizeof(camera));
    if (!finiteVec(camera)) return;

    void* materialInner = static_cast<void*>(
        static_cast<std::byte*>(playerRenderer) + kSelectionBoxMaterialOffset);
    void* materialShared = nullptr;
    std::memcpy(&materialShared, materialInner, sizeof(materialShared));
    if (!validPointer(materialShared)) return;

    void* tessellator = nullptr;
    std::memcpy(&tessellator,
                static_cast<std::byte*>(screenContext) + kScreenContextTessellatorOffset,
                sizeof(tessellator));
    if (!validPointer(tessellator)) return;

    ScopedWhiteShaderColor shaderColor(screenContext);
    if (!shaderColor.valid()) return;

    constexpr float red = 0.22f;
    constexpr float green = 1.0f;
    constexpr float blue = 0.48f;
    constexpr float alpha = 0.82f;

    for (std::size_t start = 0; start < segments.size(); start += kEdgesPerBatch) {
        const auto count = std::min(kEdgesPerBatch, segments.size() - start);
        gTessellatorBegin(tessellator, nullptr, 4,
                          static_cast<int>(count * 2), 0);
        gTessellatorColor(tessellator, red, green, blue, alpha);

        for (std::size_t i = 0; i < count; ++i) {
            const auto& line = segments[start + i];
            gTessellatorVertex(tessellator,
                               line.x1 - camera.x,
                               line.y1 - camera.y,
                               line.z1 - camera.z);
            gTessellatorVertex(tessellator,
                               line.x2 - camera.x,
                               line.y2 - camera.y,
                               line.z2 - camera.z);
        }

        alignas(8) std::array<std::byte, kRenderMeshDataSize> meshData{};
        gRenderMesh(screenContext, tessellator, materialInner,
                    reinterpret_cast<char*>(meshData.data()));
    }
}

void renderLevelDetour(void* levelRenderer, void* screenContext, void* view) {
    if (gRenderLevelOriginal) {
        gRenderLevelOriginal(levelRenderer, screenContext, view);
    }
    renderPreview(levelRenderer, screenContext);
}

std::uintptr_t resolve(std::string_view signature) {
    return pl::memory::resolveSignature(signature, kMinecraftLibrary);
}

} // namespace

bool initialize() {
    std::lock_guard lock(gInstallMutex);
    if (gAvailable) return true;

    const auto normalTick = resolve(kNormalTickSignature);
    const auto renderLevel = resolve(kRenderLevelSignature);
    const auto tessellatorBegin = resolve(kTessellatorBeginSignature);
    const auto tessellatorColor = resolve(kTessellatorColorSignature);
    const auto tessellatorVertex = resolve(kTessellatorVertexSignature);
    const auto renderMesh = resolve(kRenderMeshSignature);

    if (!normalTick || !renderLevel || !tessellatorBegin ||
        !tessellatorColor || !tessellatorVertex || !renderMesh) {
        if (auto* mod = ll::mod::NativeMod::current()) {
            mod->getLogger().warn(
                "LeviBuild+: this Minecraft build did not match the preview signatures; "
                "world preview was not installed.");
        }
        return false;
    }

    gTessellatorBegin = reinterpret_cast<TessellatorBeginFn>(tessellatorBegin);
    gTessellatorColor = reinterpret_cast<TessellatorColorFn>(tessellatorColor);
    gTessellatorVertex = reinterpret_cast<TessellatorVertexFn>(tessellatorVertex);
    gRenderMesh = reinterpret_cast<RenderMeshFn>(renderMesh);

    gTickHook.emplace(reinterpret_cast<void*>(normalTick),
                      reinterpret_cast<void*>(&tickDetour),
                      reinterpret_cast<void**>(&gTickOriginal));
    if (!gTickHook->installed()) {
        gTickHook.reset();
        gTickOriginal = nullptr;
        return false;
    }

    gRenderLevelHook.emplace(reinterpret_cast<void*>(renderLevel),
                             reinterpret_cast<void*>(&renderLevelDetour),
                             reinterpret_cast<void**>(&gRenderLevelOriginal));
    if (!gRenderLevelHook->installed()) {
        gRenderLevelHook.reset();
        gTickHook.reset();
        gTickOriginal = nullptr;
        gRenderLevelOriginal = nullptr;
        return false;
    }

    gAvailable = true;
    if (auto* mod = ll::mod::NativeMod::current()) {
        mod->getLogger().info("LeviBuild+: Android world preview hooks installed");
    }
    return true;
}

void shutdown() {
    std::lock_guard lock(gInstallMutex);
    gRenderLevelHook.reset();
    gTickHook.reset();
    gTickOriginal = nullptr;
    gRenderLevelOriginal = nullptr;
    gTessellatorBegin = nullptr;
    gTessellatorColor = nullptr;
    gTessellatorVertex = nullptr;
    gRenderMesh = nullptr;
    gAvailable = false;

    std::lock_guard stateLock(gStateMutex);
    gHasCurrentTarget = false;
    gHasFirstPoint = false;
    gHasSecondPoint = false;
    gPreviewSegments.clear();
}

void setSettings(core::ShapeMode mode, bool hollow,
                 std::size_t maxBlocks, bool enabled) {
    std::lock_guard lock(gStateMutex);
    gShapeMode = mode;
    gHollow = hollow;
    gMaxBlocks = std::clamp<std::size_t>(maxBlocks, 1, kMaxPreviewBlocks);
    gPreviewEnabled = enabled;
    if (gHasFirstPoint && gHasSecondPoint) {
        if (!rebuildPreviewLocked()) gPreviewSegments.clear();
    }
}

bool markFirstPoint() {
    std::lock_guard lock(gStateMutex);
    if (!gHasCurrentTarget) return false;
    gFirstPoint = gCurrentTarget;
    gHasFirstPoint = true;
    gHasSecondPoint = false;
    gPreviewSegments.clear();
    return true;
}

bool markSecondPoint() {
    std::lock_guard lock(gStateMutex);
    if (!gHasCurrentTarget || !gHasFirstPoint) return false;
    gSecondPoint = gCurrentTarget;
    gHasSecondPoint = true;
    return rebuildPreviewLocked();
}

void clearSelection() {
    std::lock_guard lock(gStateMutex);
    gHasFirstPoint = false;
    gHasSecondPoint = false;
    gPreviewSegments.clear();
}

bool available() {
    std::lock_guard lock(gInstallMutex);
    return gAvailable;
}

} // namespace levibuild::android::preview
