#include "BuildMenuUi.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <pl/Input.hpp>
#include <pl/ModMenu.hpp>

namespace levibuild::android::ui {
namespace {

constexpr int kActionUp = 1;
constexpr float kPi = 3.14159265358979323846f;
constexpr std::array<const char*, 7> kToolNames{
    "LINE", "WALL", "FLOOR", "CUBE", "CIRCLE", "CYLINDER", "SPHERE"
};
constexpr std::array<const char*, 7> kToolDescriptions{
    "A straight line between two points.",
    "A vertical rectangular wall.",
    "A flat rectangular floor.",
    "A three-dimensional rectangular shape.",
    "A round outline or filled disk.",
    "A round column or solid cylinder.",
    "A spherical shell or solid sphere."
};

constexpr std::uint32_t kBackdrop = 0xB9000000;
constexpr std::uint32_t kPanel = 0xF0182028;
constexpr std::uint32_t kPanelTop = 0xFF202B35;
constexpr std::uint32_t kCard = 0xFF121A21;
constexpr std::uint32_t kCardRaised = 0xFF202B34;
constexpr std::uint32_t kBorder = 0xFF34434E;
constexpr std::uint32_t kText = 0xFFF4F7F9;
constexpr std::uint32_t kMuted = 0xFF9AAAB5;
constexpr std::uint32_t kAccent = 0xFF4AE0A0;
constexpr std::uint32_t kAccentDim = 0x553FDEA0;
constexpr std::uint32_t kAccentDark = 0xFF173F32;
constexpr std::uint32_t kGreenSoft = 0xFFB8F6D8;
constexpr std::uint32_t kButton = 0xFF293640;
constexpr std::uint32_t kButtonBorder = 0xFF43535F;
constexpr std::uint32_t kWarning = 0xFFFFC66D;

struct Rect {
    float x{};
    float y{};
    float w{};
    float h{};

    [[nodiscard]] bool contains(float px, float py) const {
        return px >= x && py >= y && px <= x + w && py <= y + h;
    }
};

struct Layout {
    float width{};
    float height{};
    float scale{1.0f};
    float wheelX{};
    float wheelY{};
    float wheelRadius{};
    bool portrait{};
    Rect panel;
    Rect card;
    Rect close;
    Rect fill;
    Rect hollow;
    Rect markA;
    Rect markB;
    Rect clear;
    Rect buildShape;
    Rect settings;
};

std::mutex gMutex;
std::string gModuleId;
BuilderMenuCallbacks gCallbacks;
BuildConfig gConfig;
bool gPointASet = false;
bool gPointBSet = false;
bool gOpen = false;
bool gTouchRegistered = false;

float clampFloat(float value, float low, float high) {
    return std::max(low, std::min(value, high));
}

Layout makeLayout(float width, float height) {
    if (width <= 0.0f) width = 1920.0f;
    if (height <= 0.0f) height = 1080.0f;

    Layout layout;
    layout.width = width;
    layout.height = height;
    layout.portrait = height > width * 1.10f;
    layout.scale = clampFloat(std::min(width / 1600.0f, height / 900.0f), 0.72f, 1.12f);

    if (!layout.portrait) {
        const float panelW = std::min(width * 0.92f, 1510.0f * layout.scale);
        const float panelH = std::min(height * 0.90f, 880.0f * layout.scale);
        layout.panel = {(width - panelW) * 0.5f, (height - panelH) * 0.5f, panelW, panelH};
        layout.wheelX = layout.panel.x + panelW * 0.285f;
        layout.wheelY = layout.panel.y + panelH * 0.555f;
        layout.wheelRadius = std::min(panelH * 0.335f, panelW * 0.215f);

        const float cardX = layout.panel.x + panelW * 0.555f;
        const float cardY = layout.panel.y + 104.0f * layout.scale;
        const float cardW = panelW * 0.405f;
        const float cardH = layout.panel.h - 138.0f * layout.scale;
        layout.card = {cardX, cardY, cardW, cardH};

        const float pad = 25.0f * layout.scale;
        const float innerX = cardX + pad;
        const float innerW = cardW - pad * 2.0f;
        const float top = cardY;
        const float gap = 12.0f * layout.scale;
        const float halfW = (innerW - gap) * 0.5f;

        layout.fill = {innerX, top + 165.0f * layout.scale, halfW, 49.0f * layout.scale};
        layout.hollow = {innerX + halfW + gap, top + 165.0f * layout.scale,
                         halfW, 49.0f * layout.scale};
        layout.markA = {innerX, top + 266.0f * layout.scale, halfW, 60.0f * layout.scale};
        layout.markB = {innerX + halfW + gap, top + 266.0f * layout.scale,
                        halfW, 60.0f * layout.scale};
        layout.clear = {innerX, top + 344.0f * layout.scale, innerW, 48.0f * layout.scale};
        layout.buildShape = {innerX, top + 402.0f * layout.scale, innerW, 48.0f * layout.scale};
        layout.settings = {innerX, cardY + cardH - 66.0f * layout.scale,
                           innerW, 48.0f * layout.scale};
        layout.close = {layout.panel.x + panelW - 62.0f * layout.scale,
                        layout.panel.y + 22.0f * layout.scale,
                        38.0f * layout.scale, 38.0f * layout.scale};
    } else {
        const float panelW = width * 0.94f;
        const float panelH = std::min(height * 0.92f, 1660.0f);
        layout.panel = {(width - panelW) * 0.5f, (height - panelH) * 0.5f, panelW, panelH};
        layout.wheelX = width * 0.5f;
        layout.wheelY = layout.panel.y + panelH * 0.315f;
        layout.wheelRadius = std::min(panelW * 0.295f, panelH * 0.17f);

        const float cardX = layout.panel.x + 24.0f * layout.scale;
        const float cardY = layout.panel.y + panelH * 0.535f;
        const float cardW = panelW - 48.0f * layout.scale;
        const float cardH = layout.panel.y + panelH - cardY - 24.0f * layout.scale;
        layout.card = {cardX, cardY, cardW, cardH};

        const float pad = 24.0f * layout.scale;
        const float innerX = cardX + pad;
        const float innerW = cardW - pad * 2.0f;
        const float gap = 12.0f * layout.scale;
        const float halfW = (innerW - gap) * 0.5f;

        layout.fill = {innerX, cardY + 126.0f * layout.scale, halfW, 46.0f * layout.scale};
        layout.hollow = {innerX + halfW + gap, cardY + 126.0f * layout.scale,
                         halfW, 46.0f * layout.scale};
        layout.markA = {innerX, cardY + 204.0f * layout.scale, halfW, 55.0f * layout.scale};
        layout.markB = {innerX + halfW + gap, cardY + 204.0f * layout.scale,
                        halfW, 55.0f * layout.scale};
        layout.clear = {innerX, cardY + 274.0f * layout.scale, innerW, 46.0f * layout.scale};
        layout.buildShape = {innerX, cardY + 332.0f * layout.scale, innerW, 48.0f * layout.scale};
        layout.settings = {innerX, cardY + cardH - 62.0f * layout.scale,
                           innerW, 44.0f * layout.scale};
        layout.close = {layout.panel.x + panelW - 58.0f * layout.scale,
                        layout.panel.y + 20.0f * layout.scale,
                        36.0f * layout.scale, 36.0f * layout.scale};
    }

    return layout;
}

void addRect(std::vector<pl::modmenu::DrawCommand>& out,
             pl::modmenu::DrawCommandType type,
             const Rect& rect, std::uint32_t color, float radius = 0.0f) {
    pl::modmenu::DrawCommand command;
    command.type = type;
    command.x = rect.x;
    command.y = rect.y;
    command.w = rect.w;
    command.h = rect.h;
    command.x3 = radius;
    command.color = color;
    out.push_back(std::move(command));
}

void addText(std::vector<pl::modmenu::DrawCommand>& out,
             float x, float y, float w, float h,
             std::string text, float size, std::uint32_t color) {
    pl::modmenu::DrawCommand command;
    command.type = pl::modmenu::DrawCommandType::Text;
    command.x = x;
    command.y = y;
    command.w = w;
    command.h = h;
    command.size = size;
    command.color = color;
    command.text = std::move(text);
    out.push_back(std::move(command));
}

void addLine(std::vector<pl::modmenu::DrawCommand>& out,
             float x1, float y1, float x2, float y2,
             std::uint32_t color, float thickness) {
    pl::modmenu::DrawCommand command;
    command.type = pl::modmenu::DrawCommandType::Line;
    command.x = x1;
    command.y = y1;
    command.w = x2 - x1;
    command.h = y2 - y1;
    command.size = thickness;
    command.color = color;
    out.push_back(std::move(command));
}

void addCircle(std::vector<pl::modmenu::DrawCommand>& out,
               float x, float y, float radius, std::uint32_t color) {
    pl::modmenu::DrawCommand command;
    command.type = pl::modmenu::DrawCommandType::CircleFilled;
    command.x = x;
    command.y = y;
    command.size = radius;
    command.color = color;
    out.push_back(std::move(command));
}

void addTriangle(std::vector<pl::modmenu::DrawCommand>& out,
                 float x1, float y1, float x2, float y2,
                 float x3, float y3, std::uint32_t color) {
    pl::modmenu::DrawCommand command;
    command.type = pl::modmenu::DrawCommandType::TriangleFilled;
    command.x = x1;
    command.y = y1;
    command.w = x2;
    command.h = y2;
    command.x3 = x3;
    command.y3 = y3;
    command.color = color;
    out.push_back(std::move(command));
}

void drawWheel(std::vector<pl::modmenu::DrawCommand>& out,
               const Layout& layout, int selectedTool) {
    const float cx = layout.wheelX;
    const float cy = layout.wheelY;
    const float radius = layout.wheelRadius;
    const float inner = radius * 0.36f;
    const float outer = radius * 0.96f;
    const float step = 2.0f * kPi / 7.0f;

    addCircle(out, cx, cy, outer + 10.0f * layout.scale, 0x553E5260);
    for (int i = 0; i < 7; ++i) {
        const float centerAngle = -kPi * 0.5f + static_cast<float>(i) * step;
        const float half = step * 0.465f;
        const float a1 = centerAngle - half;
        const float a2 = centerAngle + half;

        const float ix1 = cx + std::cos(a1) * inner;
        const float iy1 = cy + std::sin(a1) * inner;
        const float ix2 = cx + std::cos(a2) * inner;
        const float iy2 = cy + std::sin(a2) * inner;
        const float ox1 = cx + std::cos(a1) * outer;
        const float oy1 = cy + std::sin(a1) * outer;
        const float ox2 = cx + std::cos(a2) * outer;
        const float oy2 = cy + std::sin(a2) * outer;
        const bool active = i == selectedTool;
        const std::uint32_t wedge = active ? 0xFF245E47 : 0xFF25323C;
        addTriangle(out, ix1, iy1, ox1, oy1, ox2, oy2, wedge);
        addTriangle(out, ix1, iy1, ox2, oy2, ix2, iy2, wedge);

        addLine(out, ix1, iy1, ox1, oy1, active ? kAccent : kBorder,
                active ? 2.5f * layout.scale : 1.5f * layout.scale);

        const float labelRadius = radius * 0.69f;
        const float lx = cx + std::cos(centerAngle) * labelRadius;
        const float ly = cy + std::sin(centerAngle) * labelRadius;
        const Rect label{lx - 43.0f * layout.scale, ly - 16.0f * layout.scale,
                         86.0f * layout.scale, 32.0f * layout.scale};
        if (active) {
            addRect(out, pl::modmenu::DrawCommandType::RectFilled, label,
                    0xFF2E7659, 10.0f * layout.scale);
            addRect(out, pl::modmenu::DrawCommandType::Rect, label,
                    0xFF7BF0B5, 10.0f * layout.scale);
        }
        addText(out, label.x, label.y, label.w, label.h, kToolNames[i],
                15.0f * layout.scale, active ? kText : 0xFFE0E7EB);
        addCircle(out,
                  cx + std::cos(centerAngle) * (radius * 0.88f),
                  cy + std::sin(centerAngle) * (radius * 0.88f),
                  3.0f * layout.scale, active ? kAccent : 0xFF73818B);
    }

    addCircle(out, cx, cy, inner - 6.0f * layout.scale, 0xFF11191F);
    addCircle(out, cx, cy, inner - 9.0f * layout.scale, 0xFF1E2A33);
    addText(out, cx - inner + 4.0f * layout.scale,
            cy - 22.0f * layout.scale, (inner - 4.0f * layout.scale) * 2.0f,
            25.0f * layout.scale, "ACTIVE TOOL",
            11.0f * layout.scale, kMuted);
    addText(out, cx - inner + 4.0f * layout.scale,
            cy + 2.0f * layout.scale, (inner - 4.0f * layout.scale) * 2.0f,
            30.0f * layout.scale, kToolNames[std::clamp(selectedTool, 0, 6)],
            20.0f * layout.scale, kAccent);
}

void drawButton(std::vector<pl::modmenu::DrawCommand>& out,
                const Rect& rect, std::string label,
                bool active, bool accent, float scale) {
    const std::uint32_t background = active ? kAccentDark
        : (accent ? 0xFF243C34 : kButton);
    const std::uint32_t border = active ? kAccent
        : (accent ? 0xFF3B8064 : kButtonBorder);
    addRect(out, pl::modmenu::DrawCommandType::RectFilled, rect, background, 12.0f * scale);
    addRect(out, pl::modmenu::DrawCommandType::Rect, rect, border, 12.0f * scale);
    addText(out, rect.x + 5.0f * scale, rect.y, rect.w - 10.0f * scale,
            rect.h, std::move(label), 18.0f * scale,
            active ? kGreenSoft : kText);
}

void render() {
    std::string moduleId;
    BuildConfig config;
    bool pointA = false;
    bool pointB = false;
    bool openState = false;
    {
        std::lock_guard lock(gMutex);
        moduleId = gModuleId;
        config = gConfig;
        pointA = gPointASet;
        pointB = gPointBSet;
        openState = gOpen;
    }
    if (!openState || moduleId.empty()) return;

    const auto surface = pl::modmenu::getHudSurfaceSize();
    const Layout layout = makeLayout(surface.width, surface.height);
    const int selected = std::clamp(static_cast<int>(config.selectedTool), 0, 6);
    const float s = layout.scale;
    std::vector<pl::modmenu::DrawCommand> commands;
    commands.reserve(100);

    addRect(commands, pl::modmenu::DrawCommandType::RectFilled,
            {0.0f, 0.0f, layout.width, layout.height}, kBackdrop);
    addRect(commands, pl::modmenu::DrawCommandType::RectFilled,
            layout.panel, kPanel, 24.0f * s);
    addRect(commands, pl::modmenu::DrawCommandType::Rect,
            layout.panel, kBorder, 24.0f * s);
    addRect(commands, pl::modmenu::DrawCommandType::RectFilled,
            {layout.panel.x + 2.0f * s, layout.panel.y + 2.0f * s,
             layout.panel.w - 4.0f * s, 5.0f * s}, kAccent, 3.0f * s);

    addText(commands, layout.panel.x + 36.0f * s, layout.panel.y + 23.0f * s,
            layout.panel.w - 160.0f * s, 34.0f * s,
            "LEVIBUILD+", 27.0f * s, kText);
    addText(commands, layout.panel.x + 38.0f * s, layout.panel.y + 57.0f * s,
            layout.panel.w - 170.0f * s, 26.0f * s,
            "SHAPE BUILDER  /  TOUCH EDITION", 13.0f * s, kMuted);

    addRect(commands, pl::modmenu::DrawCommandType::RectFilled,
            layout.close, kCardRaised, 12.0f * s);
    addRect(commands, pl::modmenu::DrawCommandType::Rect,
            layout.close, kBorder, 12.0f * s);
    addLine(commands, layout.close.x + 12.0f * s, layout.close.y + 12.0f * s,
            layout.close.x + layout.close.w - 12.0f * s,
            layout.close.y + layout.close.h - 12.0f * s, kText, 2.5f * s);
    addLine(commands, layout.close.x + layout.close.w - 12.0f * s,
            layout.close.y + 12.0f * s, layout.close.x + 12.0f * s,
            layout.close.y + layout.close.h - 12.0f * s, kText, 2.5f * s);

    drawWheel(commands, layout, selected);
    addText(commands, layout.panel.x + 40.0f * s,
            layout.panel.y + layout.panel.h - 52.0f * s,
            layout.panel.w - 80.0f * s, 24.0f * s,
            "TAP A SHAPE  \u2022  MARK A  \u2022  MARK B TO PREVIEW",
            12.0f * s, kMuted);

    addRect(commands, pl::modmenu::DrawCommandType::RectFilled,
            layout.card, kCard, 18.0f * s);
    addRect(commands, pl::modmenu::DrawCommandType::Rect,
            layout.card, kBorder, 18.0f * s);

    const float pad = 25.0f * s;
    const float innerX = layout.card.x + pad;
    const float innerW = layout.card.w - pad * 2.0f;
    addText(commands, innerX, layout.card.y + 25.0f * s,
            innerW, 29.0f * s, "CURRENT SHAPE", 12.0f * s, kAccent);
    addText(commands, innerX, layout.card.y + 55.0f * s,
            innerW, 38.0f * s, kToolNames[selected], 29.0f * s, kText);
    addText(commands, innerX, layout.card.y + 94.0f * s,
            innerW, 44.0f * s, kToolDescriptions[selected],
            14.0f * s, kMuted);

    addText(commands, innerX, layout.card.y + 143.0f * s,
            innerW, 22.0f * s, "FILL STYLE", 12.0f * s, kMuted);
    drawButton(commands, layout.fill, "FILLED", !config.hollow, false, s);
    drawButton(commands, layout.hollow, "HOLLOW", config.hollow, false, s);

    addText(commands, innerX, layout.card.y + 238.0f * s,
            innerW, 22.0f * s, "ANCHOR POINTS", 12.0f * s, kMuted);
    drawButton(commands, layout.markA, pointA ? "A  SET" : "MARK  A",
                pointA, true, s);
    drawButton(commands, layout.markB, pointB ? "B  SET" : "MARK  B",
                pointB, true, s);
    drawButton(commands, layout.clear, "CLEAR SELECTION",
                false, false, s);
    drawButton(commands, layout.buildShape, "BUILD SHAPE",
                pointA && pointB, true, s);

    const std::string status = std::string("POINT A  ") + (pointA ? "READY" : "NOT SET")
        + "     \u2022     POINT B  " + (pointB ? "READY" : "NOT SET");
    addText(commands, innerX, layout.card.y + (layout.portrait ? 390.0f : 462.0f) * s,
            innerW, 25.0f * s, status, 12.0f * s,
            (pointA && pointB) ? kAccent : kMuted);

    if (layout.portrait) {
        addText(commands, innerX, layout.card.y + 430.0f * s,
                innerW, 40.0f * s, "Hold a block in Creative, then Build Shape.",
                13.0f * s, kMuted);
    } else {
        addText(commands, innerX, layout.card.y + 504.0f * s,
                innerW, 40.0f * s, "Hold a block in Creative. Build Shape works in local worlds.",
                13.0f * s, kMuted);
    }
    drawButton(commands, layout.settings, "MORE SETTINGS",
                false, false, s);

    pl::modmenu::submitDrawCommands(moduleId, commands);
}

int radialSelection(const Layout& layout, float x, float y) {
    const float dx = x - layout.wheelX;
    const float dy = y - layout.wheelY;
    const float distance = std::sqrt(dx * dx + dy * dy);
    if (distance < layout.wheelRadius * 0.34f ||
        distance > layout.wheelRadius * 1.08f) {
        return -1;
    }

    float angle = std::atan2(dy, dx) + kPi * 0.5f;
    while (angle < 0.0f) angle += 2.0f * kPi;
    while (angle >= 2.0f * kPi) angle -= 2.0f * kPi;
    const float step = 2.0f * kPi / 7.0f;
    const int index = static_cast<int>(std::floor((angle + step * 0.5f) / step)) % 7;
    return index;
}

bool handleTouch(const pl::input::TouchEvent& event) {
    BuilderMenuCallbacks callbacks;
    Layout layout;
    bool openState = false;
    {
        std::lock_guard lock(gMutex);
        openState = gOpen;
        if (!openState) return false;
        callbacks = gCallbacks;
    }

    const int action = event.action & 0xFF;
    if (action != kActionUp) return true;

    const auto surface = pl::modmenu::getHudSurfaceSize();
    layout = makeLayout(surface.width, surface.height);
    const float x = event.x;
    const float y = event.y;

    if (layout.close.contains(x, y)) {
        close();
        return true;
    }
    if (layout.settings.contains(x, y)) {
        close();
        if (callbacks.openSettings) callbacks.openSettings();
        return true;
    }
    if (layout.fill.contains(x, y)) {
        if (callbacks.setHollow) callbacks.setHollow(false);
        return true;
    }
    if (layout.hollow.contains(x, y)) {
        if (callbacks.setHollow) callbacks.setHollow(true);
        return true;
    }
    if (layout.markA.contains(x, y)) {
        if (callbacks.markA) callbacks.markA();
        return true;
    }
    if (layout.markB.contains(x, y)) {
        if (callbacks.markB) callbacks.markB();
        return true;
    }
    if (layout.clear.contains(x, y)) {
        if (callbacks.clearPreview) callbacks.clearPreview();
        return true;
    }
    if (layout.buildShape.contains(x, y)) {
        if (callbacks.buildShape) callbacks.buildShape();
        return true;
    }

    const int tool = radialSelection(layout, x, y);
    if (tool >= 0) {
        if (callbacks.selectTool) callbacks.selectTool(tool);
        return true;
    }

    if (!layout.panel.contains(x, y)) {
        close();
        return true;
    }

    // Consume world touches while the modal builder is open so they cannot
    // break/place blocks behind the menu.
    return true;
}

} // namespace

void initialize(std::string_view moduleId, BuilderMenuCallbacks callbacks) {
    bool registerTouch = false;
    {
        std::lock_guard lock(gMutex);
        gModuleId.assign(moduleId);
        gCallbacks = std::move(callbacks);
        if (!gTouchRegistered) {
            gTouchRegistered = true;
            registerTouch = true;
        }
    }
    if (registerTouch) {
        pl::input::registerTouchCallback(handleTouch);
    }
}

void open(const BuildConfig& config, bool pointASet, bool pointBSet) {
    {
        std::lock_guard lock(gMutex);
        gConfig = config;
        gPointASet = pointASet;
        gPointBSet = pointBSet;
        gOpen = true;
    }
    render();
}

void refresh(const BuildConfig& config, bool pointASet, bool pointBSet) {
    bool shouldRender = false;
    {
        std::lock_guard lock(gMutex);
        gConfig = config;
        gPointASet = pointASet;
        gPointBSet = pointBSet;
        shouldRender = gOpen;
    }
    if (shouldRender) render();
}

void close() {
    std::string moduleId;
    {
        std::lock_guard lock(gMutex);
        gOpen = false;
        moduleId = gModuleId;
    }
    if (!moduleId.empty()) {
        const std::vector<pl::modmenu::DrawCommand> empty;
        pl::modmenu::submitDrawCommands(moduleId, empty);
    }
}

bool isOpen() {
    std::lock_guard lock(gMutex);
    return gOpen;
}

} // namespace levibuild::android::ui
