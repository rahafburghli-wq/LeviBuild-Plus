#include "WorldPreview.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <dlfcn.h>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>
#include <sys/uio.h>
#include <unistd.h>

#include <pl/Logger.hpp>
#include <pl/Mod.hpp>
#include <pl/memory/Hook.hpp>
#include <pl/memory/Signature.hpp>

namespace levibuild::android::preview {
namespace {

// The generic tick/world layout references come from the public BedrockTools
// Android SDK (MIT). The 1.26.70.3 renderer and build ABI signatures were cross-
// checked against BE-Matica's public Android ARM64 compatibility data (see notices).
// Resolve signatures dynamically; never use fixed process addresses.
constexpr std::string_view kNormalTickSignature =
    "? ? ? FC ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 ? ? ? D1 54 D0 3B D5 F3 03 00 AA ? ? ? F9 ? ? ? F8 ? ? ? 39";
constexpr std::string_view kLevelHitResultSignature =
    "00 E8 40 F9 C0 03 5F D6 00 E8 40 F9 ? ? ? ? FD 7B BD A9 F6 57 01 A9";
// Android ARM64 signatures checked against the public BE-Matica 1.26.70.3 SDK.
// A tail fallback handles RenderLevel when another mod has already patched its prologue.
constexpr std::string_view kRenderLevelSignature =
    "FF 83 07 D1 EE AB 00 FD ED B3 15 6D EB AB 16 6D E9 A3 17 6D FD FB 18 A9";
constexpr std::string_view kRenderLevelTailSignature =
    "E9 A3 17 6D FD FB 18 A9 FC CF 00 F9 FA 67 1A A9 F8 5F 1B A9 F6 57 1C A9 F4 4F 1D A9 FD 23 06 91 57 D0 3B D5";
constexpr std::uintptr_t kRenderLevelTailOffset = 16;
constexpr std::string_view kTessellatorBeginSignature =
    "FD 7B BC A9 F8 5F 01 A9 F6 57 02 A9 F4 4F 03 A9 FD 03 00 91 08 60 4A 39";
constexpr std::string_view kTessellatorColorSignature =
    "E8 6F A8 52 0C 50 49 39 04 01 27 1E 00 08 24 1E 21 08 24 1E 42 08 24 1E";
constexpr std::string_view kTessellatorVertexSignature =
    "FF C3 02 D1 EA 1B 00 FD E9 23 04 6D FD 7B 05 A9 FC 6F 06 A9 FA 67 07 A9 F8 5F 08 A9 F6 57 09 A9 F4 4F 0A A9 FD 43 01 91 5B D0 3B D5 68 17 40 F9";
constexpr std::string_view kRenderMeshSignature =
    "FD 7B BC A9 FC 5F 01 A9 F6 57 02 A9 F4 4F 03 A9 FD 03 00 91 FF C3 09 D1 57 D0 3B D5 F6 03 00 AA";

// Game-thread-only bulk placement signatures for the same Bedrock ARM64 build.
constexpr std::string_view kServerPlayerTickSignature =
    "FF C3 03 D1 FD 7B 0A A9 F9 5B 00 F9 F8 5F 0C A9 F6 57 0D A9 F4 4F 0E A9 FD 83 02 91 58 D0 3B D5 F3 03 00 AA 00 20 00 91 08 17 40 F9 A8 83 1F F8 ? ? ? ? ? ? ? ? E0 03 13 AA";
constexpr std::string_view kBlockSourceGetBlockSignature =
    "FF 03 01 D1 FD 7B 01 A9 F6 57 02 A9 F4 4F 03 A9 FD 43 00 91 56 D0 3B D5 C8 16 40 F9 E8 07 00 F9 28 04 40 B9 09 84 C0 79 1F 01 09 6B ? ? ? ? 09 80 C0 79 F3 03 00 AA";
constexpr std::string_view kItemBlockTypeSignature =
    "FD 7B BE A9 F3 0B 00 F9 FD 03 00 91 F3 03 00 AA ? ? ? ? ? ? ? ? E0 03 13 AA ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? ? 08 FD DF 08";
constexpr std::string_view kHandItemSignature =
    "28 1C 00 12 1F 05 00 71 ? ? ? ? 08 00 40 F9 01 39 41 F9 20 00 1F D6";
constexpr std::string_view kPlayerGameTypeSignature =
    "FD 7B BE A9 F3 0B 00 F9 FD 03 00 91 F3 03 00 AA 00 20 00 91 ? ? ? ? 1F 14 00 71";
constexpr std::string_view kBlockSourceSetBlockSignature =
    "FF 43 01 D1 FD 7B 02 A9 F5 1B 00 F9 F4 4F 04 A9 FD 83 00 91 55 D0 3B D5 E6 03 05 AA E5 03 04 AA A8 16 40 F9 A8 83 1F F8 FF FF 00 A9 E4 23 00 91 ? ? ? 94 F4 0B 40 F9 F3 03 00 2A";
constexpr std::string_view kDimensionIdentitySignature =
    "FD 7B BE A9 F4 4F 01 A9 FD 03 00 91 09 F4 41 F9 0A 00 40 F9 E8 03 03 AA";
constexpr std::string_view kBlockChangeContextSignature =
    "29 00 80 52 1F A1 00 39 09 91 00 39 69 00 80 52 09 19 00 B9 49 00 80 52 1F E1 00 39 09 21 00 39 00 21 00 B9 C0 03 5F D6";

constexpr std::string_view kMinecraftLibrary = "libminecraftpe.so";

// Android world offsets cross-checked against BedrockTools and BE-Matica 1.26.70.3.
constexpr std::size_t kLevelHitResultVtableOffset = 0xA80;
constexpr std::size_t kHitResultTypeOffset = 24;
constexpr std::size_t kHitResultPositionOffset = 0x20; // BlockPos in Bedrock 1.26.70.3
constexpr std::size_t kLevelRendererPlayerOffset = 0x440;
constexpr std::size_t kCameraPositionOffset = 0x628;
constexpr std::size_t kSelectionBoxMaterialOffset = 0x1090;
constexpr std::size_t kScreenContextColorHolderOffset = 0x30;
constexpr std::size_t kScreenContextTessellatorOffset = 0xB0;
constexpr std::size_t kRenderMeshDataSize = 0x58;
constexpr std::size_t kBlockBlockTypeOffset = 0x68;
constexpr std::size_t kBlockSourceSetBlockVtableOffset = 0xF8;
constexpr std::size_t kDimensionIdentityVtableOffset = 0x28;
constexpr std::size_t kBlockSourceMinHeightOffset = 0x42;
constexpr std::size_t kBlockSourceMaxHeightOffset = 0x40;
constexpr std::size_t kBuildBatchPerTick = 128;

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
using LevelHitResultFn = void* (*)(void*);
using RenderLevelFn = void (*)(void*, void*, void*);
using TessellatorBeginFn = void (*)(void*, void*, int, int, int);
using TessellatorColorFn = void (*)(void*, float, float, float, float);
using TessellatorVertexFn = void (*)(void*, float, float, float);
using RenderMeshFn = void (*)(void*, void*, void*, char*);
using DlopenFn = void* (*)(const char*, int);
using ServerPlayerTickFn = std::uint64_t (*)(void*, void*, void*, void*);
using BlockSourceGetBlockFn = void* (*)(void*, const core::BlockPos&);
struct BlockTypeRef { void* blockType{}; std::uint64_t extra{}; };
using ItemBlockTypeFn = BlockTypeRef (*)(const void*);
using HandItemFn = const void* (*)(void*, std::uint8_t);
using PlayerGameTypeFn = int (*)(void*);
struct BlockChangeContext {
    alignas(8) unsigned char raw[0x40]{};
    ~BlockChangeContext() {}
};
using BlockChangeContextFn = BlockChangeContext (*)(std::uint32_t);
using BlockSourceSetBlockFn =
    bool (*)(void*, const core::BlockPos*, const void*, int, const void*, const void*);

TickFn gTickOriginal = nullptr;
LevelHitResultFn gLevelHitResult = nullptr;
RenderLevelFn gRenderLevelOriginal = nullptr;
TessellatorBeginFn gTessellatorBegin = nullptr;
TessellatorColorFn gTessellatorColor = nullptr;
TessellatorVertexFn gTessellatorVertex = nullptr;
RenderMeshFn gRenderMesh = nullptr;

std::optional<pl::memory::HookHandle> gTickHook;
std::optional<pl::memory::HookHandle> gRenderLevelHook;
std::optional<pl::memory::HookHandle> gServerPlayerTickHook;
std::optional<pl::memory::HookHandle> gDlopenHook;
std::mutex gInstallMutex;
std::mutex gStateMutex;
std::mutex gBuildMutex;

DlopenFn gDlopenOriginal = nullptr;
ServerPlayerTickFn gServerPlayerTickOriginal = nullptr;
BlockSourceGetBlockFn gBlockSourceGetBlock = nullptr;
ItemBlockTypeFn gItemBlockType = nullptr;
HandItemFn gHandItem = nullptr;
PlayerGameTypeFn gPlayerGameType = nullptr;
BlockSourceSetBlockFn gBlockSourceSetBlock = nullptr;
BlockChangeContextFn gBlockChangeContext = nullptr;
std::uintptr_t gDimensionIdentity = 0;

std::atomic_bool gEnabled{false};
std::atomic_bool gAvailable{false}; // block targeting / Mark A/B
std::atomic_bool gRenderAvailable{false}; // optional wireframe renderer
std::atomic_bool gBuildAvailable{false};

struct BuildJob {
    std::vector<core::BlockPos> blocks;
    std::size_t cursor{};
    std::size_t placed{};
    std::size_t skipped{};
    std::size_t failed{};
    const void* block{};
    const void* blockType{};
    void* blockSource{};
    bool queued{};
    bool active{};
    std::chrono::steady_clock::time_point requestedAt{};
};
BuildJob gBuildJob;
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

std::uintptr_t untaggedAddress(const void* pointer) {
    return reinterpret_cast<std::uintptr_t>(pointer) & 0x00FFFFFFFFFFFFFFULL;
}

bool validPointer(const void* pointer) {
    return untaggedAddress(pointer) > 0x10000;
}

bool safeRead(const void* source, void* destination, std::size_t size) {
    if (!validPointer(source) || !destination || size == 0) return false;
    iovec local{destination, size};
    iovec remote{reinterpret_cast<void*>(untaggedAddress(source)), size};
    return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) ==
           static_cast<ssize_t>(size);
}

bool objectHasVtableMethod(const void* object, std::size_t slotOffset,
                            std::uintptr_t expectedMethod) {
    if (!validPointer(object) || !expectedMethod) return false;
    std::uintptr_t vtable = 0;
    if (!safeRead(object, &vtable, sizeof(vtable))) return false;
    vtable &= 0x00FFFFFFFFFFFFFFULL;
    if (vtable <= 0x10000) return false;
    std::uintptr_t method = 0;
    if (!safeRead(reinterpret_cast<const void*>(vtable + slotOffset),
                  &method, sizeof(method))) return false;
    method &= 0x00FFFFFFFFFFFFFFULL;
    return method == (expectedMethod & 0x00FFFFFFFFFFFFFFULL);
}

void* discoverVtableField(void* owner, std::size_t& cachedOffset,
                          std::size_t begin, std::size_t end,
                          std::size_t slotOffset, std::uintptr_t expectedMethod) {
    if (!validPointer(owner) || !expectedMethod) return nullptr;

    const auto testOffset = [&](std::size_t offset) -> void* {
        void* candidate = nullptr;
        if (!safeRead(static_cast<std::byte*>(owner) + offset,
                      &candidate, sizeof(candidate)) ||
            !validPointer(candidate) ||
            !objectHasVtableMethod(candidate, slotOffset, expectedMethod)) {
            return nullptr;
        }
        return candidate;
    };

    if (cachedOffset != std::numeric_limits<std::size_t>::max()) {
        if (void* cached = testOffset(cachedOffset)) return cached;
        cachedOffset = std::numeric_limits<std::size_t>::max();
    }

    for (std::size_t offset = begin; offset + sizeof(void*) <= end;
         offset += sizeof(void*)) {
        if (void* found = testOffset(offset)) {
            cachedOffset = offset;
            return found;
        }
    }
    return nullptr;
}

void* blockSourceForPlayer(void* player) {
    if (!validPointer(player) || !gDimensionIdentity || !gBlockSourceSetBlock)
        return nullptr;

    // Discover the Dimension and BlockSource by their real 1.26.70.3 vtable
    // methods. Cache offsets per server tick thread, but revalidate on every use
    // so world/dimension swaps cannot leave stale pointers behind.
    thread_local std::size_t dimensionOffset =
        std::numeric_limits<std::size_t>::max();
    thread_local std::size_t sourceOffset =
        std::numeric_limits<std::size_t>::max();

    void* dimension = discoverVtableField(
        player, dimensionOffset, 0x100, 0x400,
        kDimensionIdentityVtableOffset, gDimensionIdentity);
    if (!dimension) return nullptr;

    return discoverVtableField(
        dimension, sourceOffset, 0, 0x400,
        kBlockSourceSetBlockVtableOffset,
        reinterpret_cast<std::uintptr_t>(gBlockSourceSetBlock));
}

const void* defaultBlockForType(const void* blockType) {
    if (!validPointer(blockType)) return nullptr;
    for (std::size_t offset = 0; offset < 0x400; offset += sizeof(void*)) {
        const void* candidate = nullptr;
        const void* candidateType = nullptr;
        if (!safeRead(static_cast<const std::byte*>(blockType) + offset,
                      &candidate, sizeof(candidate)) || !validPointer(candidate)) {
            continue;
        }
        if (!safeRead(static_cast<const std::byte*>(candidate) + kBlockBlockTypeOffset,
                      &candidateType, sizeof(candidateType))) {
            continue;
        }
        if (untaggedAddress(candidateType) == untaggedAddress(blockType)) {
            return candidate;
        }
    }
    return nullptr;
}

bool blockSourceSetBlockIsExpected(void* source) {
    if (!validPointer(source) || !gBlockSourceSetBlock) return false;
    std::uintptr_t vtable = 0;
    std::uintptr_t slot = 0;
    if (!safeRead(source, &vtable, sizeof(vtable)) || vtable == 0 ||
        !safeRead(reinterpret_cast<const void*>(
                      (vtable & 0x00FFFFFFFFFFFFFFULL) + kBlockSourceSetBlockVtableOffset),
                  &slot, sizeof(slot))) {
        return false;
    }
    const auto setBlockAddress =
        reinterpret_cast<std::uintptr_t>(gBlockSourceSetBlock) & 0x00FFFFFFFFFFFFFFULL;
    return (slot & 0x00FFFFFFFFFFFFFFULL) == setBlockAddress;
}

void logBuildInfo(std::string_view message, bool warning = false) {
    if (auto* mod = ll::mod::NativeMod::current()) {
        if (warning) mod->getLogger().warn("LeviBuild+: {}", message);
        else mod->getLogger().info("LeviBuild+: {}", message);
    }
}

void checkBuildTimeout() {
    bool expired = false;
    {
        std::lock_guard lock(gBuildMutex);
        if (gBuildJob.queued &&
            std::chrono::steady_clock::now() - gBuildJob.requestedAt >
                std::chrono::seconds(8)) {
            gBuildJob = {};
            expired = true;
        }
    }
    if (expired) {
        logBuildInfo(
            "Build cancelled: no local world-server tick was detected. Bulk building only works in a local Creative world, not on remote servers.",
            true);
    }
}

bool finiteVec(const Vec3& value) {
    return std::isfinite(value.x) && std::isfinite(value.y) &&
           std::isfinite(value.z);
}

bool getBlockTarget(void* player, core::BlockPos& out) {
    if (!validPointer(player)) return false;

    if (!gLevelHitResult) return false;
    thread_local std::size_t levelOffset =
        std::numeric_limits<std::size_t>::max();
    void* level = discoverVtableField(
        player, levelOffset, 0x100, 0x400,
        kLevelHitResultVtableOffset,
        reinterpret_cast<std::uintptr_t>(gLevelHitResult));
    if (!validPointer(level)) return false;

    void* hitResult = gLevelHitResult(level);
    if (!validPointer(hitResult)) return false;

    int hitType = -1;
    core::BlockPos blockPosition{};
    if (!safeRead(static_cast<std::byte*>(hitResult) + kHitResultTypeOffset,
                  &hitType, sizeof(hitType)) ||
        hitType != kBlockHitResultType ||
        !safeRead(static_cast<std::byte*>(hitResult) + kHitResultPositionOffset,
                  &blockPosition, sizeof(blockPosition))) {
        return false;
    }

    out = blockPosition;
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
    if (!gPreviewEnabled) return true;

    // Always outline the saved anchors. This gives immediate visible feedback
    // after Mark A, instead of leaving the user wondering whether the tap worked.
    std::vector<core::BlockPos> anchors;
    anchors.reserve(2);
    if (gHasFirstPoint) anchors.push_back(gFirstPoint);
    if (gHasSecondPoint) anchors.push_back(gSecondPoint);

    if (anchors.size() == 1) {
        return makeSegments(anchors, gPreviewSegments);
    }
    if (anchors.empty()) return true;

    const auto maxBlocks = std::clamp<std::size_t>(gMaxBlocks, 1, kMaxPreviewBlocks);
    const core::ShapeRequest request{
        .mode = gShapeMode,
        .start = gFirstPoint,
        .end = gSecondPoint,
        .hollow = gHollow,
        .max_blocks = maxBlocks
    };
    const auto shape = core::generate_shape(request);
    if (!shape.ok()) {
        // Keep both selected blocks highlighted even when the requested shape
        // is rejected by the safety limit.
        makeSegments(anchors, gPreviewSegments);
        return false;
    }
    return makeSegments(shape.blocks, gPreviewSegments);
}

void tickDetour(void* player) {
    if (gTickOriginal) gTickOriginal(player);

    core::BlockPos target{};
    const bool hasTarget = getBlockTarget(player, target);
    {
        std::lock_guard lock(gStateMutex);
        gHasCurrentTarget = hasTarget;
        if (hasTarget) gCurrentTarget = target;
    }
    checkBuildTimeout();
}

void processBuildJob(void* serverPlayer) {
    std::string report;
    bool warning = false;
    {
        std::lock_guard lock(gBuildMutex);
        if (!gBuildJob.queued && !gBuildJob.active) return;

        if (gBuildJob.queued) {
            if (!gPlayerGameType || gPlayerGameType(serverPlayer) != 1) {
                report = "Build refused: enter Creative mode in a local world.";
                warning = true;
            } else {
                const void* heldStack = gHandItem ? gHandItem(serverPlayer, 0) : nullptr;
                const BlockTypeRef held = validPointer(heldStack)
                    ? gItemBlockType(heldStack)
                    : BlockTypeRef{};
                const void* block = defaultBlockForType(held.blockType);
                void* source = blockSourceForPlayer(serverPlayer);
                if (!validPointer(block) || !validPointer(held.blockType)) {
                    report = "Build refused: hold a placeable block in your main hand first.";
                    warning = true;
                } else if (!source || !blockSourceSetBlockIsExpected(source)) {
                    report = "Build refused: this world’s block-source API did not pass its safety check.";
                    warning = true;
                } else {
                    gBuildJob.block = block;
                    gBuildJob.blockType = held.blockType;
                    gBuildJob.blockSource = source;
                    gBuildJob.queued = false;
                    gBuildJob.active = true;
                    report = "Build started using the block in your main hand. Keep the world open until it finishes.";
                }
            }

            if (warning) gBuildJob = {};
        }

        if (gBuildJob.active) {
            if (!gPlayerGameType || gPlayerGameType(serverPlayer) != 1) {
                report = "Build stopped because the player is no longer in Creative mode.";
                warning = true;
                gBuildJob = {};
            } else {
                void* source = blockSourceForPlayer(serverPlayer);
                if (!source || untaggedAddress(source) != untaggedAddress(gBuildJob.blockSource) ||
                    !blockSourceSetBlockIsExpected(source)) {
                    report = "Build stopped: the world or block-source changed, or its safety check failed.";
                    warning = true;
                    gBuildJob = {};
                } else {
                    std::int16_t minHeight = -64;
                    std::int16_t maxHeight = 320;
                    const bool hasHeightRange =
                        safeRead(static_cast<std::byte*>(source) + kBlockSourceMinHeightOffset,
                                 &minHeight, sizeof(minHeight)) &&
                        safeRead(static_cast<std::byte*>(source) + kBlockSourceMaxHeightOffset,
                                 &maxHeight, sizeof(maxHeight)) &&
                        maxHeight > minHeight &&
                        static_cast<int>(maxHeight) - static_cast<int>(minHeight) < 1024;

                    std::size_t processed = 0;
                    while (processed < kBuildBatchPerTick &&
                           gBuildJob.cursor < gBuildJob.blocks.size()) {
                        const core::BlockPos position = gBuildJob.blocks[gBuildJob.cursor++];
                        ++processed;

                        if (hasHeightRange &&
                            (position.y < minHeight || position.y >= maxHeight)) {
                            ++gBuildJob.failed;
                            continue;
                        }

                        void* current = gBlockSourceGetBlock(source, position);
                        if (!validPointer(current)) {
                            ++gBuildJob.failed;
                            continue;
                        }

                        const void* currentType = nullptr;
                        if (!safeRead(static_cast<std::byte*>(current) + kBlockBlockTypeOffset,
                                      &currentType, sizeof(currentType))) {
                            ++gBuildJob.failed;
                            continue;
                        }
                        if (validPointer(currentType) &&
                            untaggedAddress(currentType) ==
                                untaggedAddress(gBuildJob.blockType)) {
                            ++gBuildJob.skipped;
                            continue;
                        }

                        BlockChangeContext context = gBlockChangeContext(0);
                        const bool changed = gBlockSourceSetBlock(
                            source, &position, gBuildJob.block, 3, nullptr, &context);
                        void* placedBlock = changed
                            ? gBlockSourceGetBlock(source, position)
                            : nullptr;
                        const void* placedType = nullptr;
                        if (changed && validPointer(placedBlock) &&
                            safeRead(static_cast<std::byte*>(placedBlock) + kBlockBlockTypeOffset,
                                     &placedType, sizeof(placedType)) &&
                            untaggedAddress(placedType) ==
                                untaggedAddress(gBuildJob.blockType)) {
                            ++gBuildJob.placed;
                        } else {
                            ++gBuildJob.failed;
                        }
                    }

                    if (gBuildJob.cursor >= gBuildJob.blocks.size()) {
                        report = "Build finished: " + std::to_string(gBuildJob.placed) +
                            " placed, " + std::to_string(gBuildJob.skipped) +
                            " already matched, " + std::to_string(gBuildJob.failed) +
                            " failed. Directional block states use their default orientation.";
                        gBuildJob = {};
                    }
                }
            }
        }
    }
    if (!report.empty()) logBuildInfo(report, warning);
}

std::uint64_t serverPlayerTickDetour(void* player, void* a1, void* a2, void* a3) {
    const auto original = gServerPlayerTickOriginal;
    if (!original) return 0;
    const auto result = original(player, a1, a2, a3);
    processBuildJob(player);
    return result;
}

class ScopedWhiteShaderColor {
public:
    explicit ScopedWhiteShaderColor(void* screenContext) {
        if (!validPointer(screenContext)) return;
        auto* context = static_cast<std::byte*>(screenContext);
        if (!safeRead(context + kScreenContextColorHolderOffset, &mHolder,
                      sizeof(mHolder)) || !validPointer(mHolder) ||
            !safeRead(mHolder, mSaved.data(), sizeof(mSaved))) {
            mHolder = nullptr;
            return;
        }

        // ScreenContext + 0x30 is only a tint colour on some builds. Do not
        // mutate it unless all four values are a plausible [0, 1] colour.
        for (const float channel : mSaved) {
            if (!std::isfinite(channel) || channel < 0.0f || channel > 1.0f) {
                mHolder = nullptr;
                return;
            }
        }

        const std::array<float, 4> white{1.0f, 1.0f, 1.0f, 1.0f};
        std::memcpy(mHolder, white.data(), sizeof(white));
    }

    ~ScopedWhiteShaderColor() {
        if (mHolder) std::memcpy(mHolder, mSaved.data(), sizeof(mSaved));
    }

    ScopedWhiteShaderColor(const ScopedWhiteShaderColor&) = delete;
    ScopedWhiteShaderColor& operator=(const ScopedWhiteShaderColor&) = delete;

private:
    float* mHolder = nullptr;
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
    if (!safeRead(rendererBytes + kLevelRendererPlayerOffset,
                  &playerRenderer, sizeof(playerRenderer)) ||
        !validPointer(playerRenderer)) return;

    const auto* playerRendererBytes = static_cast<const std::byte*>(playerRenderer);
    Vec3 camera{};
    if (!safeRead(playerRendererBytes + kCameraPositionOffset,
                  &camera, sizeof(camera)) || !finiteVec(camera)) return;

    void* materialInner = static_cast<void*>(
        static_cast<std::byte*>(playerRenderer) + kSelectionBoxMaterialOffset);
    void* materialShared = nullptr;
    if (!safeRead(materialInner, &materialShared, sizeof(materialShared)) ||
        !validPointer(materialShared)) return;

    void* tessellator = nullptr;
    if (!safeRead(static_cast<std::byte*>(screenContext) + kScreenContextTessellatorOffset,
                  &tessellator, sizeof(tessellator)) || !validPointer(tessellator)) return;

    // Tint adjustment is optional; the outline still renders when this field
    // is not a valid colour on the current Bedrock build.
    ScopedWhiteShaderColor shaderColor(screenContext);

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

bool installRuntimeHooks() {
    std::lock_guard lock(gInstallMutex);
    if (!gEnabled.load(std::memory_order_acquire)) return false;

    // Target sampling and world rendering are independent capabilities.
    // Previously all six signatures were required before the tick hook was
    // installed. A harmless renderer signature change therefore disabled
    // Mark A/B and, indirectly, Build Shape as well.
    if (!gAvailable.load(std::memory_order_acquire)) {
        const auto normalTick = resolve(kNormalTickSignature);
        const auto levelHitResult = resolve(kLevelHitResultSignature);
        if (normalTick && levelHitResult) {
            gLevelHitResult = reinterpret_cast<LevelHitResultFn>(levelHitResult);
            gTickHook.emplace(reinterpret_cast<void*>(normalTick),
                              reinterpret_cast<void*>(&tickDetour),
                              reinterpret_cast<void**>(&gTickOriginal));
            if (gTickHook->installed()) {
                gAvailable.store(true, std::memory_order_release);
                if (auto* mod = ll::mod::NativeMod::current()) {
                    mod->getLogger().info(
                        "LeviBuild+: block-target tick hook installed.");
                }
            } else {
                gTickHook.reset();
                gTickOriginal = nullptr;
                if (auto* mod = ll::mod::NativeMod::current()) {
                    mod->getLogger().warn(
                        "LeviBuild+: could not install the block-target tick hook.");
                }
            }
        } else if (auto* mod = ll::mod::NativeMod::current()) {
            mod->getLogger().warn(
                "LeviBuild+: block targeting could not initialize (tick={} Level::getHitResult={}); Mark A/B and Build Shape are unavailable on this game binary.",
                normalTick != 0, levelHitResult != 0);
        }
    }

    if (!gRenderAvailable.load(std::memory_order_acquire)) {
        auto renderLevel = resolve(kRenderLevelSignature);
        if (!renderLevel) {
            const auto renderTail = resolve(kRenderLevelTailSignature);
            if (renderTail > kRenderLevelTailOffset) {
                renderLevel = renderTail - kRenderLevelTailOffset;
            }
        }
        const auto tessellatorBegin = resolve(kTessellatorBeginSignature);
        const auto tessellatorColor = resolve(kTessellatorColorSignature);
        const auto tessellatorVertex = resolve(kTessellatorVertexSignature);
        const auto renderMesh = resolve(kRenderMeshSignature);

        if (renderLevel && tessellatorBegin && tessellatorColor &&
            tessellatorVertex && renderMesh) {
            gTessellatorBegin = reinterpret_cast<TessellatorBeginFn>(tessellatorBegin);
            gTessellatorColor = reinterpret_cast<TessellatorColorFn>(tessellatorColor);
            gTessellatorVertex = reinterpret_cast<TessellatorVertexFn>(tessellatorVertex);
            gRenderMesh = reinterpret_cast<RenderMeshFn>(renderMesh);

            gRenderLevelHook.emplace(reinterpret_cast<void*>(renderLevel),
                                     reinterpret_cast<void*>(&renderLevelDetour),
                                     reinterpret_cast<void**>(&gRenderLevelOriginal));
            if (gRenderLevelHook->installed()) {
                gRenderAvailable.store(true, std::memory_order_release);
                if (auto* mod = ll::mod::NativeMod::current()) {
                    mod->getLogger().info(
                        "LeviBuild+: Bedrock 1.26.70 Android wireframe renderer installed.");
                }
            } else {
                gRenderLevelHook.reset();
                gRenderLevelOriginal = nullptr;
                gTessellatorBegin = nullptr;
                gTessellatorColor = nullptr;
                gTessellatorVertex = nullptr;
                gRenderMesh = nullptr;
                if (auto* mod = ll::mod::NativeMod::current()) {
                    mod->getLogger().warn(
                        "LeviBuild+: wireframe renderer hook could not be installed; target selection and Build Shape remain independent.");
                }
            }
        } else if (auto* mod = ll::mod::NativeMod::current()) {
            mod->getLogger().warn(
                "LeviBuild+: wireframe renderer signatures missing (render={} begin={} color={} vertex={} mesh={}); target selection and Build Shape will still be initialized when their own hooks are available.",
                renderLevel != 0, tessellatorBegin != 0, tessellatorColor != 0,
                tessellatorVertex != 0, renderMesh != 0);
        }
    }

    if (!gBuildAvailable.load(std::memory_order_acquire)) {
        const auto serverTick = resolve(kServerPlayerTickSignature);
        const auto getBlock = resolve(kBlockSourceGetBlockSignature);
        const auto itemBlockType = resolve(kItemBlockTypeSignature);
        const auto handItem = resolve(kHandItemSignature);
        const auto gameType = resolve(kPlayerGameTypeSignature);
        const auto setBlock = resolve(kBlockSourceSetBlockSignature);
        const auto changeContext = resolve(kBlockChangeContextSignature);
        const auto dimensionIdentity = resolve(kDimensionIdentitySignature);

        if (serverTick && getBlock && itemBlockType && handItem && gameType &&
            setBlock && changeContext && dimensionIdentity) {
            gBlockSourceGetBlock = reinterpret_cast<BlockSourceGetBlockFn>(getBlock);
            gItemBlockType = reinterpret_cast<ItemBlockTypeFn>(itemBlockType);
            gHandItem = reinterpret_cast<HandItemFn>(handItem);
            gPlayerGameType = reinterpret_cast<PlayerGameTypeFn>(gameType);
            gBlockSourceSetBlock = reinterpret_cast<BlockSourceSetBlockFn>(setBlock);
            gBlockChangeContext = reinterpret_cast<BlockChangeContextFn>(changeContext);
            gDimensionIdentity = dimensionIdentity;

            gServerPlayerTickHook.emplace(
                reinterpret_cast<void*>(serverTick),
                reinterpret_cast<void*>(&serverPlayerTickDetour),
                reinterpret_cast<void**>(&gServerPlayerTickOriginal));
            if (gServerPlayerTickHook->installed()) {
                gBuildAvailable.store(true, std::memory_order_release);
                if (auto* mod = ll::mod::NativeMod::current()) {
                    mod->getLogger().info(
                        "LeviBuild+: guarded Creative build hook installed for local worlds.");
                }
            } else {
                gServerPlayerTickHook.reset();
                gServerPlayerTickOriginal = nullptr;
            }
        } else if (auto* mod = ll::mod::NativeMod::current()) {
            mod->getLogger().warn(
                "LeviBuild+: one or more 1.26.70.3 block-build signatures are unavailable (serverTick={} getBlock={} itemBlockType={} handItem={} gameType={} setBlock={} changeContext={} dimensionIdentity={}); Build Shape is disabled.",
                serverTick != 0, getBlock != 0, itemBlockType != 0, handItem != 0,
                gameType != 0, setBlock != 0, changeContext != 0, dimensionIdentity != 0);
        }
    }

    return gAvailable.load(std::memory_order_acquire);
}

void* dlopenDetour(const char* filename, int flags) {
    const auto original = gDlopenOriginal;
    void* handle = original ? original(filename, flags) : nullptr;
    if (handle && filename && !(flags & RTLD_NOLOAD) &&
        gEnabled.load(std::memory_order_acquire) &&
        std::strstr(filename, "libminecraftpe.so") != nullptr) {
        installRuntimeHooks();
    }
    return handle;
}

bool installDlopenWatcher() {
    std::lock_guard lock(gInstallMutex);
    if (gDlopenHook && gDlopenHook->installed()) return true;

    void* libdl = dlopen("libdl.so", RTLD_NOW);
    if (!libdl) return false;
    void* symbol = dlsym(libdl, "dlopen");
    if (symbol) {
        gDlopenHook.emplace(symbol, reinterpret_cast<void*>(&dlopenDetour),
                             reinterpret_cast<void**>(&gDlopenOriginal));
    }
    dlclose(libdl);
    if (!gDlopenHook || !gDlopenHook->installed()) {
        gDlopenHook.reset();
        gDlopenOriginal = nullptr;
        return false;
    }
    return true;
}

} // namespace

bool initialize() {
    gEnabled.store(true, std::memory_order_release);

    // LeviLauncher can enable a mod before the Bedrock .so is loaded. Try the
    // already-loaded case first; otherwise watch dlopen and install after the
    // game library becomes available.
    void* minecraft = dlopen("libminecraftpe.so", RTLD_NOW | RTLD_NOLOAD);
    if (minecraft) {
        const bool installed = installRuntimeHooks();
        dlclose(minecraft);
        if (installed) return true;
    }

    installDlopenWatcher();
    return gAvailable.load(std::memory_order_acquire);
}

void shutdown() {
    gEnabled.store(false, std::memory_order_release);
    {
        std::lock_guard lock(gInstallMutex);
        gRenderLevelHook.reset();
        gTickHook.reset();
        gServerPlayerTickHook.reset();
        gDlopenHook.reset();
        gDlopenOriginal = nullptr;
        gServerPlayerTickOriginal = nullptr;
        gTickOriginal = nullptr;
        gLevelHitResult = nullptr;
        gRenderLevelOriginal = nullptr;
        gTessellatorBegin = nullptr;
        gTessellatorColor = nullptr;
        gTessellatorVertex = nullptr;
        gRenderMesh = nullptr;
        gBlockSourceGetBlock = nullptr;
        gItemBlockType = nullptr;
        gHandItem = nullptr;
        gPlayerGameType = nullptr;
        gBlockSourceSetBlock = nullptr;
        gBlockChangeContext = nullptr;
        gDimensionIdentity = 0;
        gBuildAvailable.store(false, std::memory_order_release);
        gRenderAvailable.store(false, std::memory_order_release);
        gAvailable.store(false, std::memory_order_release);
    }

    {
        std::lock_guard buildLock(gBuildMutex);
        gBuildJob = {};
    }
    {
        std::lock_guard stateLock(gStateMutex);
        gHasCurrentTarget = false;
        gHasFirstPoint = false;
        gHasSecondPoint = false;
        gPreviewSegments.clear();
    }
}

void setSettings(core::ShapeMode mode, bool hollow,
                 std::size_t maxBlocks, bool enabled) {
    std::lock_guard lock(gStateMutex);
    gShapeMode = mode;
    gHollow = hollow;
    gMaxBlocks = std::clamp<std::size_t>(maxBlocks, 1, kMaxPreviewBlocks);
    gPreviewEnabled = enabled;
    if (gHasFirstPoint || gHasSecondPoint) {
        rebuildPreviewLocked();
    }
}

bool markFirstPoint() {
    std::lock_guard lock(gStateMutex);
    if (!gHasCurrentTarget) return false;
    gFirstPoint = gCurrentTarget;
    gHasFirstPoint = true;
    gHasSecondPoint = false;
    return rebuildPreviewLocked();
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

bool requestBuild() {
    if (!gAvailable.load(std::memory_order_acquire)) initialize();
    if (!gAvailable.load(std::memory_order_acquire)) {
        logBuildInfo("Build unavailable: enter a world so the Bedrock preview hooks can finish loading.", true);
        return false;
    }
    if (!gBuildAvailable.load(std::memory_order_acquire)) {
        initialize();
        if (!gBuildAvailable.load(std::memory_order_acquire)) {
            logBuildInfo("Build Shape is unavailable for this game runtime because the required block APIs did not resolve.", true);
            return false;
        }
    }

    core::ShapeRequest request;
    {
        std::lock_guard lock(gStateMutex);
        if (!gHasFirstPoint || !gHasSecondPoint) {
            logBuildInfo("Mark both point A and point B before building.", true);
            return false;
        }
        request = {
            .mode = gShapeMode,
            .start = gFirstPoint,
            .end = gSecondPoint,
            .hollow = gHollow,
            .max_blocks = std::clamp<std::size_t>(gMaxBlocks, 1, kMaxPreviewBlocks)
        };
    }

    const auto shape = core::generate_shape(request);
    if (!shape.ok() || shape.blocks.empty()) {
        logBuildInfo("Build refused: the shape is empty or exceeds the configured block limit.", true);
        return false;
    }

    {
        std::lock_guard lock(gBuildMutex);
        if (gBuildJob.queued || gBuildJob.active) {
            logBuildInfo("A build is already queued or running.", true);
            return false;
        }
        gBuildJob = {};
        gBuildJob.blocks = shape.blocks;
        gBuildJob.queued = true;
        gBuildJob.requestedAt = std::chrono::steady_clock::now();
    }

    logBuildInfo("Build queued. Hold the block you want to use in your main hand; the build runs only in a local Creative world.");
    return true;
}

bool buildAvailable() {
    return gBuildAvailable.load(std::memory_order_acquire);
}

bool available() {
    return gAvailable.load(std::memory_order_acquire);
}

} // namespace levibuild::android::preview
