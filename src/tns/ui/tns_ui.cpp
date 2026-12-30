// See tns_ui.hpp. This file only sees Aurora's headers.
//
// The settings go through tns::config by their names in tns.ini. Whoever needs one reads it there;
// aurora_host::applySettings passes on those that Aurora and SDL have to be told.

#include "tns_ui.hpp"
#include "ui_font.hpp"

#include "../../../include/tns/config.hpp"
#include "../../../include/tns/graphics_presets.hpp"
#include "../../../include/tns/net_status.hpp"
#include "../gfx_aurora/aurora_host.hpp"
#include "../gfx_aurora/input_aurora.hpp"
#include "../gfx_aurora/screenshot.hpp"
#include "../recording/recorder.hpp"
#include "../update/update_checker.hpp"

#include <tns_version.h>

#include <imgui.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_misc.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace host = tns::aurora_host;
namespace input_aurora = tns::input_aurora;

namespace tns {
namespace ui {
namespace {

using Clock = std::chrono::steady_clock;

// Changes are written this long after the last one, so that dragging a slider writes once.
constexpr std::chrono::milliseconds kSaveDelay{800};
constexpr std::chrono::milliseconds kFpsWindow{1000};
constexpr std::chrono::milliseconds kFpsUpdate{250};
// How long the end of a video is shown
constexpr std::chrono::seconds kRecordingNoteTime{6};
// How long the banner of a new version is shown
constexpr std::chrono::seconds kBannerTime{20};

constexpr float kTextSize = 17.5f;
constexpr float kSmallTextSize = 15.0f;
constexpr float kHeadingSize = 20.0f;
constexpr float kTitleSize = 23.0f;
constexpr float kRowHeight = 36.0f;

constexpr const char* kVersion = "The Next Story v" TNS_VERSION_STRING " (" TNS_GIT_HASH ")";

// Warm stone and bronze frames, parchment text, and a lime cursor, as in MonadoPC
constexpr ImVec4 kText = {0.96f, 0.94f, 0.89f, 1.00f};
constexpr ImVec4 kDim = {0.68f, 0.65f, 0.58f, 1.00f};
constexpr ImVec4 kGold = {0.86f, 0.75f, 0.48f, 1.00f};
constexpr ImVec4 kGoldSoft = {0.72f, 0.63f, 0.42f, 1.00f};
constexpr ImVec4 kLime = {0.48f, 0.89f, 0.24f, 1.00f};
constexpr ImVec4 kLimeGlow = {0.58f, 0.96f, 0.32f, 1.00f};
constexpr ImVec4 kRed = {0.82f, 0.22f, 0.22f, 1.00f};
constexpr ImVec4 kRedHovered = {0.93f, 0.31f, 0.30f, 1.00f};
constexpr ImVec4 kCyan = {0.45f, 0.86f, 0.95f, 1.00f};
constexpr ImVec4 kPanelBg = {0.11f, 0.10f, 0.09f, 0.92f};
constexpr ImVec4 kInnerBg = {0.07f, 0.07f, 0.06f, 0.78f};
constexpr ImVec4 kBronzeBorder = {0.62f, 0.54f, 0.38f, 0.85f};

ImFont* s_smallFont = nullptr;
ImFont* s_headingFont = nullptr;
ImFont* s_titleFont = nullptr;

std::atomic<bool> s_open{false};
bool s_visible = false;
bool s_menuBarShown = false;
bool s_quit = false;
int s_activeTab = 0;
bool s_focusFirstRow = false;
bool s_usesGamepad = false; // the button prompts are for the device used last
int s_lastFrame = -1; // of ImGui

Clock::time_point s_lastChange;
bool s_saveFailed = false;
bool s_savePending = false; // with the next applyChanges

std::string s_infoTitle;
std::string s_infoDesc;

std::deque<Clock::time_point> s_gameFrames;
Clock::time_point s_fpsUpdated;
float s_fps = 0.0f;
float s_frameMs = 0.0f;

uint32_t s_recordingsEnded = 0;
std::optional<Clock::time_point> s_recordingEnded; // while that is shown

bool s_updateDismissed = false;
std::optional<Clock::time_point> s_bannerShown; // for the first time

ImVec4 withAlpha(ImVec4 color, float alpha) {
    color.w = alpha;
    return color;
}

ImU32 toU32(const ImVec4& color) { return ImGui::ColorConvertFloat4ToU32(color); }

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

// Changes from the settings window, until applyChanges. The game draws the rest of this frame with the old values:
// more memory for drawing is only there with the next one.
std::vector<std::function<void()>> s_changes;

void change(const char* key, const std::string& value) {
    s_changes.push_back([key = std::string(key), value] { config::change(key, value); });
    s_lastChange = Clock::now();
    s_saveFailed = false;
}

void save() {
    if (config::hasUnsavedChanges() && !s_saveFailed && !config::save()) {
        s_saveFailed = true; // until the next change, not again with every frame
        std::fprintf(stderr, "[config] cannot write '%s'\n", config::getFilePath().c_str());
    }
}

void reset() {
    s_changes.push_back(config::resetToVanilla);
    host::requestFullscreen(false);
    s_lastChange = Clock::now();
    s_saveFailed = false;
}

void changeFullscreen(bool fullscreen) {
    change("fullscreen", fullscreen ? "true" : "false");
    host::requestFullscreen(fullscreen);
}

// Only pages with releases of this project: an address may come from the network.
void openUrl(const std::string& url) {
    if (url != update::kReleasesPage && !update::isReleasePage(url)) {
        std::fprintf(stderr, "[ui] not a page of this project: %s\n", url.c_str());
        return;
    }
    if (!SDL_OpenURL(url.c_str())) {
        std::fprintf(stderr, "[ui] cannot open %s: %s\n", url.c_str(), SDL_GetError());
    }
}

// ---------------------------------------------------------------------------
// Drawing helpers
// ---------------------------------------------------------------------------

void drawArrowIcon(ImDrawList* dl, ImVec2 center, float height, bool left, ImU32 tint) {
    const float r = height * 0.38f;
    if (left) {
        dl->AddTriangleFilled({center.x - r, center.y}, {center.x + r * 0.6f, center.y - r},
                              {center.x + r * 0.6f, center.y + r}, tint);
    } else {
        dl->AddTriangleFilled({center.x + r, center.y}, {center.x - r * 0.6f, center.y - r},
                              {center.x - r * 0.6f, center.y + r}, tint);
    }
}

// A button, drawn like a key.
void drawPrompt(const char* keyboard, const char* gamepad, float height) {
    const char* label = s_usesGamepad ? gamepad : keyboard;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 tsz = ImGui::CalcTextSize(label);
    const float padX = 7.0f;
    const float pillW = tsz.x + padX * 2.0f;
    const float pillH = height;
    ImGui::Dummy({pillW, pillH});
    dl->AddRectFilled(pos, {pos.x + pillW, pos.y + pillH}, toU32({0.18f, 0.16f, 0.13f, 0.95f}), 4.0f);
    dl->AddRect(pos, {pos.x + pillW, pos.y + pillH}, toU32(kGold), 4.0f, 0, 1.0f);
    dl->AddText({pos.x + padX, pos.y + (pillH - tsz.y) * 0.5f}, toU32(kGold), label);
}

// Follows the device that was used last.
void updatePrompts() {
    for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; key++) {
        if (ImGui::IsKeyPressed(static_cast<ImGuiKey>(key), false)) {
            s_usesGamepad = key >= ImGuiKey_GamepadStart && key <= ImGuiKey_GamepadRStickDown;
        }
    }
}

// ---------------------------------------------------------------------------
// Rows
// ---------------------------------------------------------------------------

void setInfo(const char* title, const char* description) {
    s_infoTitle = title != nullptr ? title : "";
    s_infoDesc = description != nullptr ? description : "";
}

void heading(const char* text) {
    ImGui::Dummy({0.0f, 6.0f});
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float availW = ImGui::GetContentRegionAvail().x;

    ImGui::PushFont(s_headingFont);
    ImGui::TextColored(kGold, "%s", text);
    ImGui::PopFont();

    const float lineY = ImGui::GetCursorScreenPos().y - 2.0f;
    dl->AddLine({pos.x, lineY + 1.0f}, {pos.x + availW, lineY + 1.0f},
                toU32(withAlpha(kGold, 0.45f)), 1.5f);
    ImGui::Dummy({0.0f, 4.0f});
}

struct RowInteraction {
    bool focused = false;
    bool hovered = false;
    bool active = false;
    bool stepLeft = false;
    bool stepRight = false;
    bool activate = false;
    ImVec2 min{};
    ImVec2 max{};
    ImVec2 ctrlMin{};
    ImVec2 ctrlMax{};
};

// Base unified focusable row: Up/Down moves between rows, Left/Right adjusts value, A/Enter/Click activates.
RowInteraction beginSettingRow(const char* id, const char* name, const char* description, bool changed,
                               bool disabled = false) {
    RowInteraction out;
    ImGui::PushID(id);
    if (disabled) {
        ImGui::BeginDisabled();
    }

    const float availW = ImGui::GetContentRegionAvail().x;
    const float rowH = kRowHeight;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    out.min = pos;
    out.max = {pos.x + availW, pos.y + rowH};

    const float ctrlW = std::min(340.0f, availW * 0.44f);
    out.ctrlMin = {out.max.x - ctrlW - 10.0f, pos.y + 4.0f};
    out.ctrlMax = {out.max.x - 10.0f, out.max.y - 4.0f};

    if (s_focusFirstRow && !disabled) {
        ImGui::SetWindowFocus();
        ImGui::SetKeyboardFocusHere();
        ImGui::SetNavCursorVisible(true);
        s_focusFirstRow = false;
    }

    const bool clicked = ImGui::InvisibleButton("##row", {availW, rowH}, ImGuiButtonFlags_EnableNav);
    if (ImGui::IsItemFocused()) {
        ImGui::SetItemDefaultFocus();
    }
    out.hovered = ImGui::IsItemHovered();
    out.focused = ImGui::IsItemFocused();
    out.active = out.focused || out.hovered;

    if (out.active && !disabled) {
        setInfo(name, description);
    }

    if (!disabled) {
        if (out.focused) {
            if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true) ||
                ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, true) ||
                ImGui::IsKeyPressed(ImGuiKey_GamepadLStickLeft, true)) {
                out.stepLeft = true;
            }
            if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, true) ||
                ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, true) ||
                ImGui::IsKeyPressed(ImGuiKey_GamepadLStickRight, true)) {
                out.stepRight = true;
            }
            if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_Space, false) ||
                ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false)) {
                out.activate = true;
            }
        }
        if (clicked) {
            out.activate = true;
        }
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Subtle alternating row backdrop
    const bool highlight = out.active && !disabled;
    if (highlight) {
        const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 5.0f);
        const ImVec4 bg = withAlpha(kLime, 0.10f + 0.05f * pulse);
        const ImVec4 border = withAlpha(kLimeGlow, 0.78f + 0.22f * pulse);
        dl->AddRectFilled(out.min, out.max, toU32(bg), 5.0f);
        dl->AddRect(out.min, out.max, toU32(border), 5.0f, 0, 2.0f);
    } else {
        dl->AddRectFilled(out.min, out.max, toU32({1.0f, 1.0f, 1.0f, 0.025f}), 4.0f);
        dl->AddLine({out.min.x + 8.0f, out.max.y}, {out.max.x - 8.0f, out.max.y},
                    toU32({0.62f, 0.54f, 0.38f, 0.14f}), 1.0f);
    }

    // Label on the left
    const ImVec4 labelColor = disabled ? withAlpha(kDim, 0.55f)
                              : changed ? kCyan
                              : highlight ? ImVec4{1.0f, 1.0f, 0.96f, 1.0f}
                                          : kText;
    const float textY = pos.y + (rowH - ImGui::GetTextLineHeight()) * 0.5f;
    dl->AddText({pos.x + 14.0f, textY}, toU32(labelColor), name);

    if (disabled) {
        ImGui::EndDisabled();
    }
    ImGui::PopID();
    return out;
}

void drawValueBox(ImDrawList* dl, const RowInteraction& row, const char* valueText, bool showArrows,
                  bool disabled) {
    const bool highlight = row.active && !disabled;
    const ImVec4 boxBg = highlight ? ImVec4{0.08f, 0.11f, 0.07f, 0.88f} : ImVec4{0.06f, 0.06f, 0.05f, 0.65f};
    const ImVec4 boxBorder = highlight ? withAlpha(kLime, 0.65f) : withAlpha(kBronzeBorder, 0.45f);
    dl->AddRectFilled(row.ctrlMin, row.ctrlMax, toU32(boxBg), 4.0f);
    dl->AddRect(row.ctrlMin, row.ctrlMax, toU32(boxBorder), 4.0f, 0, 1.2f);

    const float midY = (row.ctrlMin.y + row.ctrlMax.y) * 0.5f;
    if (showArrows) {
        const ImU32 arrowCol = toU32(disabled ? withAlpha(kDim, 0.35f)
                                     : highlight ? kLimeGlow
                                                 : withAlpha(kGold, 0.65f));
        drawArrowIcon(dl, {row.ctrlMin.x + 16.0f, midY}, 16.0f, true, arrowCol);
        drawArrowIcon(dl, {row.ctrlMax.x - 16.0f, midY}, 16.0f, false, arrowCol);
    }

    const ImVec2 sz = ImGui::CalcTextSize(valueText);
    const float tx = (row.ctrlMin.x + row.ctrlMax.x - sz.x) * 0.5f;
    const float ty = midY - sz.y * 0.5f;
    const ImU32 textCol = toU32(disabled ? withAlpha(kDim, 0.55f) : kText);
    dl->AddText({tx, ty}, textCol, valueText);
}

// Checks if the user clicked the left or right half of the value box with the mouse.
void applyMouseArrowClick(RowInteraction& row) {
    if (!row.activate || !row.hovered || !ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        return;
    }
    const float mx = ImGui::GetIO().MousePos.x;
    const float midX = (row.ctrlMin.x + row.ctrlMax.x) * 0.5f;
    if (mx >= row.ctrlMin.x && mx < midX) {
        row.stepLeft = true;
        row.activate = false;
    } else if (mx >= midX && mx <= row.ctrlMax.x) {
        row.stepRight = true;
        row.activate = false;
    }
}

// Returns the new value.
int sliderRow(const char* id, const char* label, const char* help, int value, int min, int max, int vanilla,
              int step = 5, bool disabled = false) {
    RowInteraction row = beginSettingRow(id, label, help, value != vanilla, disabled);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    int newValue = value;
    const ImVec2 barMin{row.ctrlMin.x + 32.0f, row.ctrlMin.y + 6.0f};
    const ImVec2 barMax{row.ctrlMax.x - 76.0f, row.ctrlMax.y - 6.0f};
    if (!disabled && row.hovered && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        const float mx = ImGui::GetIO().MousePos.x;
        if (mx >= barMin.x && mx <= barMax.x) {
            const float t = std::clamp((mx - barMin.x) / std::max(1.0f, barMax.x - barMin.x), 0.0f, 1.0f);
            newValue = static_cast<int>(std::lround(min + t * (max - min)));
        }
    }
    if (!disabled) {
        if (row.stepLeft) {
            newValue = std::max(min, value - step);
        } else if (row.stepRight) {
            newValue = std::min(max, value + step);
        }
        if (row.activate && row.hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            const float mx = ImGui::GetIO().MousePos.x;
            if (mx >= row.ctrlMin.x && mx < barMin.x) {
                newValue = std::max(min, value - step);
            } else if (mx > barMax.x && mx <= row.ctrlMax.x) {
                newValue = std::min(max, value + step);
            }
        }
    }

    const bool highlight = row.active && !disabled;
    const ImVec4 boxBg = highlight ? ImVec4{0.08f, 0.11f, 0.07f, 0.88f} : ImVec4{0.06f, 0.06f, 0.05f, 0.65f};
    const ImVec4 boxBorder = highlight ? withAlpha(kLime, 0.65f) : withAlpha(kBronzeBorder, 0.45f);
    dl->AddRectFilled(row.ctrlMin, row.ctrlMax, toU32(boxBg), 4.0f);
    dl->AddRect(row.ctrlMin, row.ctrlMax, toU32(boxBorder), 4.0f, 0, 1.2f);

    const float midY = (row.ctrlMin.y + row.ctrlMax.y) * 0.5f;
    const ImU32 arrowCol = toU32(disabled ? withAlpha(kDim, 0.35f) : highlight ? kLimeGlow : withAlpha(kGold, 0.65f));
    drawArrowIcon(dl, {row.ctrlMin.x + 15.0f, midY}, 15.0f, true, arrowCol);
    drawArrowIcon(dl, {row.ctrlMax.x - 15.0f, midY}, 15.0f, false, arrowCol);

    const float frac = max > min ? std::clamp(static_cast<float>(newValue - min) / static_cast<float>(max - min), 0.0f, 1.0f) : 0.0f;
    dl->AddRectFilled(barMin, barMax, toU32({0.18f, 0.17f, 0.15f, 0.90f}), 3.0f);
    const float fillX = barMin.x + (barMax.x - barMin.x) * frac;
    if (fillX > barMin.x) {
        dl->AddRectFilled(barMin, {fillX, barMax.y},
                          toU32(disabled ? withAlpha(kDim, 0.4f) : highlight ? kLime : kGold), 3.0f);
    }
    dl->AddRect(barMin, barMax, toU32(withAlpha(kBronzeBorder, 0.5f)), 3.0f);

    char pct[16];
    std::snprintf(pct, sizeof(pct), "%d%%", newValue);
    const ImVec2 sz = ImGui::CalcTextSize(pct);
    dl->AddText({barMax.x + 8.0f, midY - sz.y * 0.5f}, toU32(disabled ? withAlpha(kDim, 0.55f) : kText), pct);
    return newValue;
}

void percentRow(const char* label, const char* help, const char* key, int value, int max, int min = 0,
                int vanilla = 0, int step = 5, bool disabled = false) {
    const int next = sliderRow(key, label, help, value, min, max, vanilla, step, disabled);
    if (next != value) {
        change(key, std::to_string(next));
    }
}

void drawToggleVisual(ImDrawList* dl, const RowInteraction& row, bool value, bool disabled) {
    const bool highlight = row.active && !disabled;
    const ImVec4 boxBg = highlight ? ImVec4{0.08f, 0.11f, 0.07f, 0.88f} : ImVec4{0.06f, 0.06f, 0.05f, 0.65f};
    const ImVec4 boxBorder = highlight ? withAlpha(kLime, 0.65f) : withAlpha(kBronzeBorder, 0.45f);
    dl->AddRectFilled(row.ctrlMin, row.ctrlMax, toU32(boxBg), 4.0f);
    dl->AddRect(row.ctrlMin, row.ctrlMax, toU32(boxBorder), 4.0f, 0, 1.2f);

    const float midY = (row.ctrlMin.y + row.ctrlMax.y) * 0.5f;
    const float boxSize = 18.0f;
    const ImVec2 cbMin{row.ctrlMin.x + 14.0f, midY - boxSize * 0.5f};
    const ImVec2 cbMax{cbMin.x + boxSize, cbMin.y + boxSize};
    dl->AddRectFilled(cbMin, cbMax, toU32(value ? kLime : ImVec4{0.18f, 0.17f, 0.15f, 1.0f}), 3.0f);
    dl->AddRect(cbMin, cbMax, toU32(kGold), 3.0f);

    const char* label = value ? "On" : "Off";
    const ImVec2 sz = ImGui::CalcTextSize(label);
    const ImU32 textCol = toU32(disabled ? withAlpha(kDim, 0.55f) : value ? kLimeGlow : kDim);
    dl->AddText({(row.ctrlMin.x + row.ctrlMax.x - sz.x) * 0.5f, midY - sz.y * 0.5f}, textCol, label);
}

// Whether the player has switched it. `value` is the new one then.
bool switchRow(const char* id, const char* name, const char* description, bool& value, bool vanilla) {
    RowInteraction row = beginSettingRow(id, name, description, value != vanilla);
    const bool isSwitched = row.activate || row.stepLeft || row.stepRight;
    value = value != isSwitched;
    drawToggleVisual(ImGui::GetWindowDrawList(), row, value, false);
    return isSwitched;
}

void toggleRow(const char* name, const char* description, const char* key, bool value, bool vanilla) {
    if (switchRow(key, name, description, value, vanilla)) {
        change(key, value ? "true" : "false");
    }
}

struct Choice {
    const char* label;
    const char* value; // in tns.ini
};

template <size_t COUNT>
void cycleRow(const char* name, const char* description, const char* key,
              const Choice (&choices)[COUNT], int selected, bool disabled = false,
              std::optional<bool> isChanged = std::nullopt) {
    // The first choice is the default unless the caller says otherwise
    RowInteraction row =
        beginSettingRow(key, name, description, isChanged.value_or(selected != 0), disabled);
    applyMouseArrowClick(row);
    const int count = static_cast<int>(COUNT);
    int next = selected;
    if (!disabled) {
        if (row.stepLeft) {
            next = (selected <= 0 ? count - 1 : selected - 1);
        } else if (row.stepRight || row.activate) {
            next = (selected < 0 || selected >= count - 1) ? 0 : selected + 1;
        }
        if (next != selected && next >= 0 && next < count) {
            change(key, choices[next].value);
            selected = next;
        }
    }
    const char* text = (selected >= 0 && selected < count) ? choices[selected].label : "Custom";
    drawValueBox(ImGui::GetWindowDrawList(), row, text, true, disabled);
}

bool actionRow(const char* id, const char* name, const char* description, const char* buttonLabel,
               bool danger = false, bool disabled = false) {
    RowInteraction row = beginSettingRow(id, name, description, false, disabled);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool highlight = row.active && !disabled;
    const ImVec4 bg = disabled ? ImVec4{0.10f, 0.10f, 0.09f, 0.45f}
                      : danger ? (highlight ? kRedHovered : kRed)
                               : (highlight ? withAlpha(kLime, 0.28f) : ImVec4{0.18f, 0.16f, 0.13f, 0.85f});
    const ImVec4 border = disabled ? withAlpha(kDim, 0.3f)
                          : danger ? kRedHovered
                                   : (highlight ? kLimeGlow : kBronzeBorder);
    dl->AddRectFilled(row.ctrlMin, row.ctrlMax, toU32(bg), 4.0f);
    dl->AddRect(row.ctrlMin, row.ctrlMax, toU32(border), 4.0f, 0, 1.4f);

    const ImVec2 sz = ImGui::CalcTextSize(buttonLabel);
    const float midY = (row.ctrlMin.y + row.ctrlMax.y) * 0.5f;
    dl->AddText({(row.ctrlMin.x + row.ctrlMax.x - sz.x) * 0.5f, midY - sz.y * 0.5f},
                toU32(disabled ? withAlpha(kDim, 0.55f) : kText), buttonLabel);
    return !disabled && row.activate;
}

void infoValueRow(const char* id, const char* name, const char* description, const char* valueText,
                  const ImVec4& valueColor = kText) {
    RowInteraction row = beginSettingRow(id, name, description, false, false);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float midY = (row.ctrlMin.y + row.ctrlMax.y) * 0.5f;
    const ImVec2 sz = ImGui::CalcTextSize(valueText);
    dl->AddText({row.ctrlMax.x - sz.x - 6.0f, midY - sz.y * 0.5f}, toU32(valueColor), valueText);
}

// A text that a small window asks for.
void textRow(const char* name, const char* description, const char* key, const std::string& value,
             const char* emptyText, bool changed, ImGuiInputTextFlags flags, bool disabled = false) {
    static char s_text[256];
    const RowInteraction row = beginSettingRow(key, name, description, changed, disabled);
    drawValueBox(ImGui::GetWindowDrawList(), row, value.empty() ? emptyText : value.c_str(), false, disabled);
    ImGui::PushID(key);
    if (row.activate) {
        std::snprintf(s_text, sizeof(s_text), "%s", value.c_str());
        ImGui::OpenPopup("edit");
        ImGui::SetNextWindowPos({row.ctrlMin.x, row.ctrlMax.y + 4.0f});
    }
    if (ImGui::BeginPopup("edit")) {
        ImGui::TextColored(kGold, "%s", name);
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(320.0f);
        const bool isEntered =
            ImGui::InputText("##text", s_text, sizeof(s_text), flags | ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (ImGui::Button("OK") || isEntered) {
            change(key, s_text); // one that makes no sense changes nothing
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

// ---------------------------------------------------------------------------
// Tabs
// ---------------------------------------------------------------------------

// The first of each is the default
constexpr struct {
    const char* label;
    int width, height;
} kWindowSizes[] = {{"1280 x 720", 1280, 720},          {"1600 x 900", 1600, 900},
                    {"1920 x 1080", 1920, 1080},        {"2560 x 1440", 2560, 1440},
                    {"3440 x 1440 (21:9)", 3440, 1440}, {"3840 x 2160 (4K)", 3840, 2160}};
constexpr Choice kResolutions[] = {
    {"1x (Vanilla)", "1"}, {"2x", "2"}, {"3x", "3"}, {"4x", "4"}, {"Auto", "auto"}};
constexpr Choice kAspects[] = {{"Vanilla (16:9)", "vanilla"},
                               {"Auto (Window)", "auto"},
                               {"Ultrawide (21:9)", "ultrawide"},
                               {"Standard (4:3)", "standard"}};
constexpr Choice kFrameRates[] = {{"Vanilla (30)", "vanilla"}, {"60", "60"}, {"Uncapped", "uncapped"}};
constexpr Choice kRecordingHeights[] = {{"720p", "720"}, {"1080p", "1080"}, {"1440p", "1440"}};
constexpr Choice kRecordingQualities[] = {{"Normal", "normal"}, {"High", "high"}};
constexpr Choice kMultiplayerModes[] = {{"Off (Vanilla)", "off"}, {"Local Network", "lan"}, {"Direct", "direct"},
                                           {"WFC Server", "wfc"}, {"Wiimmfi", "wiimmfi"}};
constexpr Choice kCoopLayouts[] = {
    {"Off (Vanilla)", "off"}, {"Side by Side", "left_right"}, {"Top / Bottom", "top_bottom"}};
constexpr Choice kCoopDevices[] = {
    {"Automatic", "auto"}, {"Keyboard", "keyboard"}, {"Gamepad 1", "gamepad1"}, {"Gamepad 2", "gamepad2"}};
constexpr Choice kCorners[] = {{"Off", "off"},
                               {"Top Left", "top-left"},
                               {"Top Right", "top-right"},
                               {"Bottom Left", "bottom-left"},
                               {"Bottom Right", "bottom-right"}};
constexpr Choice kControllers[] = {{"Classic Controller", "classic"},
                                   {"Wii Remote + Nunchuk", "nunchuk"}};

constexpr Choice kButtonPrompts[] = {{"Original (Vanilla)", "original"}, {"Automatic", "auto"},
                                     {"Xbox", "xbox"},                   {"PlayStation", "playstation"},
                                     {"Switch", "switch"},               {"Keyboard", "keyboard"}};

void windowSizeRow(const config::Config& c) {
    const config::Config vanilla;
    const bool isFullscreen = host::isFullscreen();
    RowInteraction row = beginSettingRow(
        "window_size", "Window Size",
        isFullscreen ? "Fullscreen always has the size of the display." : "Of the window, also when the game starts.",
        c.windowWidth != vanilla.windowWidth || c.windowHeight != vanilla.windowHeight, isFullscreen);
    char text[48];
    if (isFullscreen) {
        const host::PictureSize size = host::getPictureSize();
        std::snprintf(text, sizeof(text), "Fullscreen: %u x %u", size.windowWidth, size.windowHeight);
        drawValueBox(ImGui::GetWindowDrawList(), row, text, false, true);
        return;
    }

    constexpr int count = static_cast<int>(std::size(kWindowSizes));
    int selected = -1;
    for (int i = 0; i < count; i++) {
        if (kWindowSizes[i].width == c.windowWidth && kWindowSizes[i].height == c.windowHeight) {
            selected = i;
        }
    }
    applyMouseArrowClick(row);
    int next = selected;
    if (row.stepLeft) {
        next = selected <= 0 ? count - 1 : selected - 1;
    } else if (row.stepRight || row.activate) {
        next = selected >= count - 1 ? 0 : selected + 1;
    }
    if (next != selected) {
        change("window_width", std::to_string(kWindowSizes[next].width));
        change("window_height", std::to_string(kWindowSizes[next].height));
        selected = next;
    }
    if (selected >= 0) {
        std::snprintf(text, sizeof(text), "%s", kWindowSizes[selected].label);
    } else {
        std::snprintf(text, sizeof(text), "Custom: %d x %d", c.windowWidth, c.windowHeight);
    }
    drawValueBox(ImGui::GetWindowDrawList(), row, text, true, false);
}

void drawDisplay(const config::Config& c) {
    heading("Picture");
    const int resolution = c.resScale == config::AUTO_RESOLUTION_SCALE
                               ? static_cast<int>(std::size(kResolutions)) - 1
                               : c.resScale - 1;
    cycleRow("Resolution Scale",
             "Draws the picture larger than the window and scales it down, which smooths edges. Auto takes "
             "the largest scale up to about 4K.",
             "res_scale", kResolutions, resolution);
    const host::PictureSize size = host::getPictureSize();
    char text[64];
    std::snprintf(text, sizeof(text), "%u x %u", size.width, size.height);
    infoValueRow("picture_size", "Picture Size", "In pixels, before it is scaled to the window.", text, kDim);
    cycleRow("Aspect Ratio",
             "Auto and Ultrawide show more of the world at the sides, while menus stay in the middle. "
             "Standard squeezes the picture to 4:3.",
             "aspect", kAspects, static_cast<int>(c.aspect));
    cycleRow("Frame Rate",
             "Pictures per second. More make motion smoother, while the game keeps its speed. Uncapped draws as many "
             "as the computer can, or as the display shows with VSync. Movies always have 30.",
             "frame_rate", kFrameRates, static_cast<int>(c.frameRate));

    heading("Window");
    bool isFullscreen = host::isFullscreen(); // F11 changes it without the setting
    if (switchRow("fullscreen", "Fullscreen", "Also F11, which does not change the setting.", isFullscreen,
                  false)) {
        changeFullscreen(isFullscreen);
    }
    windowSizeRow(c);
    toggleRow("VSync", "Shows each picture with a refresh of the display. Avoids tearing.", "vsync", c.vsync,
              true);

    heading("Shaders and Textures");
    toggleRow("Async Shaders",
              "New objects can show up a moment late, but do not make the game stutter. Off waits for them, so "
              "that none is ever missing from the picture.",
              "async_shaders", c.asyncShaders, true);
    toggleRow("Texture Packs", "Replaces textures with .png and .dds files that are named as in Dolphin (tex1_...).",
              "texture_packs", c.texturePacks, false);
    const std::string directory = host::getTexturePackDir();
    if (c.texturePacks) {
        const size_t count = host::getTexturePackSize();
        std::snprintf(text, sizeof(text), count == 1 ? "%zu texture" : "%zu textures", count);
    } else {
        std::snprintf(text, sizeof(text), "Off");
    }
    infoValueRow("texture_pack_size", "Loaded Textures",
                 directory.empty() ? "There is no folder for them." : directory.c_str(), text, kDim);
    if (actionRow("texture_pack_reload", "Reload Texture Packs", "Looks for new and removed files in the folder.",
                  "Reload", false, directory.empty() || !c.texturePacks)) {
        host::requestTexturePackReload();
    }

    heading("Overlay");
    percentRow("HUD Size", "Of the displays over the field and in battles. Menus keep their size.", "hud_scale",
               c.hudScale, config::MAX_HUD_SCALE, config::MIN_HUD_SCALE, config::VANILLA_HUD_SCALE);
    cycleRow("FPS Overlay", "Shows how many pictures the game finishes per second.", "fps_overlay", kCorners,
             static_cast<int>(c.fpsOverlay));
}

constexpr Choice kAntiAliasing[] = {{"Off (Vanilla)", "off"}, {"FXAA", "fxaa"}, {"SMAA", "smaa"}};
constexpr Choice kAnisotropicFiltering[] = {{"Off (Vanilla)", "off"}, {"8x", "8x"}, {"16x", "16x"}};
constexpr Choice kAmbientOcclusion[] = {{"Off (Vanilla)", "off"}, {"Standard", "standard"}, {"GTAO", "gtao"}};
constexpr Choice kLodDistances[] = {{"1x (Vanilla)", "1.0"}, {"1.5x", "1.5"}, {"2x", "2.0"},
                                    {"3x", "3.0"},           {"4x", "4.0"},   {"8x", "8.0"}};
constexpr Choice kDrawDistances[] = {
    {"1x (Vanilla)", "1.0"}, {"1.5x", "1.5"}, {"2x", "2.0"}, {"3x", "3.0"}, {"4x", "4.0"}};

// -1 for a factor that is only in the file.
template <size_t COUNT>
int findFactor(const Choice (&choices)[COUNT], float value) {
    for (size_t i = 0; i < COUNT; i++) {
        // Digits, a point and a digit
        const int tenths = (choices[i].value[0] - '0') * 10 + (choices[i].value[2] - '0');
        if (std::abs(value * 10.0f - static_cast<float>(tenths)) < 0.05f) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void presetRow(const config::Config& c) {
    Choice choices[config::GRAPHICS_PRESET_COUNT];
    for (int i = 0; i < config::GRAPHICS_PRESET_COUNT; i++) {
        choices[i] = {config::getGraphicsPresetName(i), config::getGraphicsPresetKey(i)};
    }
    cycleRow("Graphics Preset",
             "Sets the resolution scale and what is under Quality and Distance. Custom: they fit no preset.",
             config::GRAPHICS_PRESET_KEY, choices, config::findGraphicsPreset(c));
}

void drawGraphics(const config::Config& c) {
    heading("Preset");
    presetRow(c);

    heading("Quality");
    cycleRow("Anti-Aliasing",
             "Smooths the edges of the world, not of the menus. FXAA is fast and a little soft, SMAA keeps more detail.",
             "anti_aliasing", kAntiAliasing, static_cast<int>(c.antiAliasing));
    cycleRow("Anisotropic Filtering", "Keeps floors and walls sharp that you see at a low angle.",
             "anisotropic_filtering", kAnisotropicFiltering, static_cast<int>(c.anisotropicFiltering));
    cycleRow("Ambient Occlusion",
             "Darkens corners, creases and the ground under things. GTAO is more exact and takes more power.",
             "ambient_occlusion", kAmbientOcclusion, static_cast<int>(c.ambientOcclusion));
    toggleRow("Per-Pixel Lighting",
              "Lights each pixel of characters and scenery, instead of only the corners of their triangles.",
              "per_pixel_lighting", c.perPixelLighting, false);

    heading("Distance");
    cycleRow("Model Detail", "How much further away models change to simpler ones.", "lod_distance", kLodDistances,
             findFactor(kLodDistances, c.lodDistance));
    cycleRow("Draw Distance", "How much further the world and the people in it are drawn. Fog stays where it is.",
             "draw_distance", kDrawDistances, findFactor(kDrawDistances, c.drawDistance));

    heading("Picture Finish");
    const config::PictureFinish& finish = c.pictureFinish;
    percentRow("Glow", "A soft glow around lamps, flames and other lights in dark places.", "glow", finish.glow,
               config::MAX_GLOW);
    percentRow("Sharpening", "Of the world, not of the menus.", "sharpening", finish.sharpening,
               config::MAX_SHARPENING);
    const auto colorRow = [](const char* label, const char* help, const char* key, int value) {
        percentRow(label, help, key, value, config::MAX_PICTURE_COLOR, config::MIN_PICTURE_COLOR,
                   config::VANILLA_PICTURE_COLOR);
    };
    colorRow("Brightness", "Of the world, not of the menus.", "picture_brightness", finish.brightness);
    colorRow("Contrast", "Of the world, not of the menus.", "picture_contrast", finish.contrast);
    colorRow("Saturation", "How strong the colors of the world are.", "picture_saturation", finish.saturation);
}

struct Mapping {
    const char* action;
    const char* keyboard;
    const char* gamepad;
};

// See input_aurora.hpp
constexpr Mapping kClassicMappings[] = {
    {"Left stick", "W A S D", "Left stick"},
    {"Right stick", "I J K L", "Right stick"},
    {"+Control Pad", "Arrow keys", "D-pad"},
    {"A", "Enter, Z", "B"},
    {"B", "Escape, X", "A"},
    {"X / Y", "C / V", "Y / X"},
    {"L / R", "Q / E", "LT / RT"},
    {"ZL / ZR", "1 / 3", "LB / RB"},
    {"+", "Space, Tab", "Start"},
    {"-", "Minus, Left Shift", "Back"},
    {"HOME", "Backspace", "-"},
};
constexpr Mapping kNunchukMappings[] = {
    {"Stick", "W A S D", "Left stick"},
    {"Pointer", "Mouse", "Right stick"},
    {"+Control Pad", "Arrow keys", "D-pad"},
    {"A", "Enter, Z, Left click", "A"},
    {"B", "Escape, X, Right click", "B, RT"},
    {"1 / 2", "C / V", "X / Y"},
    {"C / Z", "Q / E", "LB / LT"},
    {"+", "Space, Tab", "Start"},
    {"-", "Minus, Left Shift", "Back"},
    {"HOME", "Backspace", "-"},
    {"Shake the remote", "F, Middle click", "Left stick button"},
    {"Shake the Nunchuk", "G", "RB"},
};

template <size_t COUNT>
void drawMappings(const Mapping (&mappings)[COUNT]) {
    if (!ImGui::BeginTable("mappings", 3,
                           ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter |
                               ImGuiTableFlags_SizingStretchSame)) {
        return;
    }
    ImGui::TableSetupColumn("Game");
    ImGui::TableSetupColumn("Keyboard & Mouse");
    ImGui::TableSetupColumn("Gamepad (Xbox names)");
    ImGui::TableHeadersRow();
    for (const Mapping& mapping : mappings) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextColored(kGold, "%s", mapping.action);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(mapping.keyboard);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(mapping.gamepad);
    }
    ImGui::EndTable();
}

void drawInput(const config::Config& c) {
    heading("Controller");
    cycleRow("Controller", "Which controller the game sees. Takes effect at once, as if it was plugged in.",
             "controller", kControllers, static_cast<int>(c.controller));
    cycleRow("Button Prompts",
             "Whose buttons menus and hints show. Automatic follows the device that you used last.",
             "button_prompts", kButtonPrompts, static_cast<int>(c.buttonPrompts));

    heading("Mapping");
    if (c.controller == config::Controller::Nunchuk) {
        drawMappings(kNunchukMappings);
    } else {
        drawMappings(kClassicMappings);
    }
    ImGui::Dummy({0.0f, 4.0f});
    ImGui::PushStyleColor(ImGuiCol_Text, kDim);
    ImGui::TextWrapped("F1 or the Home button of a gamepad: settings, F9: video, F11: fullscreen, F12: screenshot. "
                       "The game gets no input while this window is open.");
    ImGui::PopStyleColor();
}

void drawAudio(const config::Config& c) {
    heading("Sound");
    const config::Config vanilla;
    percentRow("Volume", "Of everything: music, voices and effects.", "volume", c.volume, config::MAX_VOLUME,
               0, vanilla.volume);
    toggleRow("Mute", "Turns all sound off and keeps the volume.", "mute", c.mute, vanilla.mute);
}

void drawRecording(const config::Config& c) {
    heading("Video Recording");
    if (!recording::isSupported()) {
        ImGui::TextColored(kDim, "Not available on this system yet.");
        return;
    }
    const recording::State state = recording::getStatus().state;
    const bool isBusy = state != recording::State::Idle;
    const config::Config vanilla;
    cycleRow("Video Size", "Lines of the video. Never more than the game's picture has.", "recording_height",
             kRecordingHeights, c.recordingHeight == 720 ? 0 : c.recordingHeight == 1080 ? 1 : 2, isBusy,
             c.recordingHeight != vanilla.recordingHeight);
    cycleRow("Video Quality", "High makes files twice as large.", "recording_quality", kRecordingQualities,
             static_cast<int>(c.recordingQuality), isBusy);
    if (actionRow("record", "Record",
                  "Picture and sound of the game, without this window. The volume and Mute do not change it.",
                  state == recording::State::Recording ? "Stop (F9)" : "Start (F9)", false,
                  state == recording::State::Saving)) {
        host::toggleRecording();
    }
    const std::string directory = host::getRecordingDir();
    infoValueRow("recording_dir", "Folder", directory.empty() ? "There is no folder for them." : directory.c_str(),
                 "recordings", kDim);
}

void drawCoop(const config::Config& c) {
    const bool isOff = c.coop == config::Coop::Off;
    heading("Split Screen");
    cycleRow("Story Co-op",
             "Player 2 plays an ally in the story, with a camera and displays of their own. The screen is split while an "
             "ally is there to play. Menus, events and dialogues have the whole screen, and Player 1 controls them.",
             "coop", kCoopLayouts, static_cast<int>(c.coop));

    heading("Controllers");
    cycleRow("Player 1",
             "Automatic: the keyboard, and the first of two gamepads.",
             "coop_player1", kCoopDevices, static_cast<int>(c.coopPlayer1), isOff);
    cycleRow("Player 2",
             "Automatic: the gamepad, or the second of two. A device that the other player has is not taken away.",
             "coop_player2", kCoopDevices, static_cast<int>(c.coopPlayer2), isOff);

    heading("Status");
    for (int i = 0; i < 2; i++) {
        const std::string device = input_aurora::getDeviceName(i);
        infoValueRow(i == 0 ? "coop_device1" : "coop_device2", i == 0 ? "Player 1 plays with" : "Player 2 plays with",
                     "The keys are the same for both players, see the tab Input.",
                     isOff ? "Off" : device.empty() ? "Not connected" : device.c_str(),
                     isOff || device.empty() ? kDim : kText);
    }

    heading("Controls of Both Players");
    infoValueRow("coop_member", "Next Ally",
                 "Takes another member of the party. Whom the other player has is always left out.",
                 "D-pad Right / Right arrow");
    infoValueRow("coop_skill", "Next Skill",
                 "Which skill or magic circle the charge casts. With a crossbow it is still the first bolt.",
                 "D-pad Left / Left arrow");
}

void drawMultiplayer(const config::Config& c) {
    using State = net::NetStatus::State;
    heading("Connection");
    cycleRow("Multiplayer",
             "Plays the matches of \"Nintendo Wi-Fi Connection\" without Nintendo's servers. Local Network finds rooms by "
             "itself, Direct uses the address below. WFC Server and Wiimmfi log in to a server that players run, also "
             "together with Wii consoles. Counts from the next login in that menu on.",
             "multiplayer_mode", kMultiplayerModes, static_cast<int>(c.multiplayer.mode));
    textRow("Host Address",
            "IPv4 address or name of the player with the room, also in a VPN. The player with the room leaves it empty.",
            "multiplayer_host", c.multiplayer.host, "None", !c.multiplayer.host.empty(), ImGuiInputTextFlags_CharsNoBlank,
            c.multiplayer.mode != config::MultiplayerMode::Direct);
    textRow("Port", "UDP port of the rooms, the same for all players: 1024 to 65535. Over the internet, the router of "
                    "the player with the room has to forward it.",
            "multiplayer_port", std::to_string(c.multiplayer.port), "",
            c.multiplayer.port != config::DEFAULT_MULTIPLAYER_PORT, ImGuiInputTextFlags_CharsDecimal,
            c.multiplayer.mode != config::MultiplayerMode::Lan && c.multiplayer.mode != config::MultiplayerMode::Direct);
    const bool usesServer =
        c.multiplayer.mode == config::MultiplayerMode::Wfc || c.multiplayer.mode == config::MultiplayerMode::Wiimmfi;
    textRow("WFC Server",
            "IPv4 address or name of a server for Nintendo WFC. The connection to it is not encrypted. Wiimmfi only needs "
            "it to use another address.",
            "wfc_server", c.multiplayer.wfcServer, c.multiplayer.mode == config::MultiplayerMode::Wiimmfi ? "wiimmfi.de" : "None",
            !c.multiplayer.wfcServer.empty(), ImGuiInputTextFlags_CharsNoBlank, !usesServer);
    textRow("Wii Folder of Dolphin",
            "The folder \"Wii\" of the user's data of Dolphin, for a server that is to see the same console. It is only read. "
            "Without it the game makes up a console of its own.",
            "wfc_nand_dir", c.multiplayer.wfcNandDir, "None", !c.multiplayer.wfcNandDir.empty(), 0, !usesServer);

    heading("Status");
    const net::NetStatus status = net::getStatus();
    char text[96];
    ImVec4 color = kText;
    switch (status.state) {
    case State::Off:
        std::snprintf(text, sizeof(text), "%s",
                      c.multiplayer.mode == config::MultiplayerMode::Off ? "Off" : "Not logged in");
        color = kDim;
        break;
    case State::LoggedIn:
        std::snprintf(text, sizeof(text), "Logged in, %d %s found", status.rooms, status.rooms == 1 ? "room" : "rooms");
        break;
    case State::Searching:
        std::snprintf(text, sizeof(text), "Looking for players...");
        break;
    case State::Joining:
        std::snprintf(text, sizeof(text), "Joining...");
        break;
    case State::Hosting:
        std::snprintf(text, sizeof(text), "Has the room, %d of 6 players", status.members);
        color = kLimeGlow;
        break;
    case State::Connected:
        std::snprintf(text, sizeof(text), "In a room, %d of 6 players", status.members);
        color = kLimeGlow;
        break;
    case State::Online:
        std::snprintf(text, sizeof(text), "Uses the server");
        color = kLimeGlow;
        break;
    }
    infoValueRow("multiplayer_status", "Status", "What the game does in the network at the moment.", text, color);
    if (status.state == State::Hosting || status.state == State::Connected) {
        std::snprintf(text, sizeof(text), "%d ms", status.roundTrip);
        infoValueRow("multiplayer_ping", "Ping", "The way to the other players and back; the longest one.", text);
    }
    if (!status.error.empty()) {
        infoValueRow("multiplayer_error", "Last Problem", status.error.c_str(), "See below", kRedHovered);
    }
}

void drawActions(const config::Config&) {
    heading("Settings");
    if (actionRow("reset", "Reset to Vanilla",
                  "Sets everything here back to how the Wii version is, but for Async Shaders, which are on.", "Reset", false, config::isVanilla() && !host::isFullscreen())) {
        reset();
    }
    heading("Game");
    if (actionRow("screenshot", "Take Screenshot", "Also F12. The picture does not show this window.",
                  "Save")) {
        screenshot::request();
    }
    if (actionRow("quit", "Quit", "Closes the game. What you have not saved in it is lost.", "Quit", true)) {
        s_quit = true;
    }
}

void drawAbout(const config::Config& c) {
    heading(kVersion);
    infoValueRow("releases_url", "Releases Page", update::kReleasesPage, "GitHub", kDim);

    heading("Updates");
    if (!update::isSupported()) {
        if (actionRow("open_releases", "Updates", "The Android version cannot look for updates itself.",
                      "Open Releases")) {
            openUrl(update::kReleasesPage);
        }
        return;
    }
    toggleRow("Check for Updates",
              "Asks GitHub for a newer version at every start. While this is off, the game only uses the network for Check Now and Multiplayer.",
              "check_for_updates", c.checkForUpdates, false);

    const update::Status status = update::getStatus();
    const bool checking = status.state == update::State::Checking;
    const char* statusDesc = "Nothing is downloaded or installed automatically.";
    std::string statusText;
    ImVec4 statusCol = kDim;
    switch (status.state) {
    case update::State::Idle: statusText = "Not checked yet"; break;
    case update::State::Checking: statusText = "Checking..."; break;
    case update::State::UpToDate: statusText = "Up to date"; statusCol = kLimeGlow; break;
    case update::State::Available: statusText = "Update available: v" + status.version; statusCol = kCyan; break;
    case update::State::NoRelease: statusText = "No release yet"; break;
    case update::State::Failed: statusText = "Failed: " + status.error; statusCol = kRedHovered; break;
    }
    infoValueRow("update_status", "Update Status", statusDesc, statusText.c_str(), statusCol);
    if (actionRow("check_now", "Check for New Version", statusDesc, checking ? "Checking..." : "Check Now",
                  false, checking || !update::isAllowed())) {
        update::checkNow();
    }
    if (status.state == update::State::Available) {
        if (actionRow("open_release", "Download Page", status.url.c_str(), "Open Release")) {
            openUrl(status.url);
        }
    }
}

// ---------------------------------------------------------------------------
// Settings window
// ---------------------------------------------------------------------------

struct TabDef {
    const char* name;
    void (*draw)(const config::Config&);
};

constexpr TabDef kTabs[] = {
    {"Display", &drawDisplay},
    {"Graphics", &drawGraphics},
    {"Input", &drawInput},
    {"Audio", &drawAudio},
    {"Recording", &drawRecording},
    {"Co-op", &drawCoop},
    {"Multiplayer", &drawMultiplayer},
    {"Actions", &drawActions},
    {"About", &drawAbout},
};
constexpr int kTabCount = static_cast<int>(std::size(kTabs));

void drawSettings(float top) {
    // Handle global controller/keyboard shortcuts BEFORE SetNextWindow* so closing never leaks
    // window size constraints onto subsequent ImGui windows (such as the FPS overlay).
    updatePrompts();
    const bool isEditing = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup); // see textRow
    if (isEditing) {
        // The keys are for its text
    } else if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) || ImGui::IsKeyPressed(ImGuiKey_PageUp, false)) {
        s_activeTab = (s_activeTab + kTabCount - 1) % kTabCount;
        s_focusFirstRow = true;
    }
    if (!isEditing && (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) || ImGui::IsKeyPressed(ImGuiKey_PageDown, false))) {
        s_activeTab = (s_activeTab + 1) % kTabCount;
        s_focusFirstRow = true;
    }
    if (!isEditing &&
        (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))) {
        toggle();
        return;
    }

    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float room = display.y - top;
    const float winW = std::min(960.0f, display.x - 36.0f);
    const float winH = std::min(680.0f, room - 28.0f);

    ImGui::SetNextWindowPos({display.x * 0.5f, top + room * 0.5f}, ImGuiCond_Appearing, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({winW, winH}, ImGuiCond_Appearing);
    // A small window has no room for the smallest size
    const ImVec2 maxSize{std::max(display.x - 16.0f, 1.0f), std::max(room - 16.0f, 1.0f)};
    ImGui::SetNextWindowSizeConstraints({std::min(620.0f, maxSize.x), std::min(380.0f, maxSize.y)}, maxSize);

    ImGui::PushStyleColor(ImGuiCol_WindowBg, {0.0f, 0.0f, 0.0f, 0.0f});
    ImGui::PushStyleColor(ImGuiCol_Border, {0.0f, 0.0f, 0.0f, 0.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {24.0f, 18.0f});

    bool open = true;
    constexpr ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar;
    if (ImGui::Begin("The Next Story Settings", &open, flags)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 winPos = ImGui::GetWindowPos();
        const ImVec2 winSize = ImGui::GetWindowSize();
        const ImVec2 winMax{winPos.x + winSize.x, winPos.y + winSize.y};

        // Backdrop and frame
        dl->AddRectFilled({winPos.x + 6.0f, winPos.y + 6.0f}, {winMax.x - 6.0f, winMax.y - 6.0f},
                          toU32(kPanelBg), 10.0f);
        dl->AddRect(winPos, winMax, toU32(kBronzeBorder), 10.0f, 0, 2.5f);
        dl->AddRect({winPos.x + 4.0f, winPos.y + 4.0f}, {winMax.x - 4.0f, winMax.y - 4.0f},
                    toU32(withAlpha(kGold, 0.35f)), 8.0f, 0, 1.0f);

        // Header
        const ImVec2 headerPos = ImGui::GetCursorScreenPos();
        const float availW = ImGui::GetContentRegionAvail().x;
        const float titleH = 38.0f;
        const float titleW = 280.0f;
        dl->AddRectFilled(headerPos, {headerPos.x + titleW, headerPos.y + titleH},
                          toU32({0.20f, 0.18f, 0.14f, 0.95f}), 18.0f);
        dl->AddRect(headerPos, {headerPos.x + titleW, headerPos.y + titleH}, toU32(kGold), 18.0f, 0, 1.5f);
        ImGui::PushFont(s_titleFont);
        const char* titleText = "The Next Story Settings";
        const ImVec2 tsz = ImGui::CalcTextSize(titleText);
        dl->AddText({headerPos.x + (titleW - tsz.x) * 0.5f + 6.0f, headerPos.y + (titleH - tsz.y) * 0.5f},
                    toU32({0.14f, 0.11f, 0.08f, 0.95f}), titleText);
        dl->AddText({headerPos.x + (titleW - tsz.x) * 0.5f + 5.0f, headerPos.y + (titleH - tsz.y) * 0.5f - 1.0f},
                    toU32(kGold), titleText);
        ImGui::PopFont();

        // Version + Close button on right of header
        const float closeW = 76.0f;
        const ImVec2 verSize = ImGui::CalcTextSize(kVersion);
        dl->AddText({headerPos.x + availW - closeW - verSize.x - 14.0f,
                     headerPos.y + (titleH - verSize.y) * 0.5f},
                    toU32(kDim), kVersion);
        ImGui::SetCursorScreenPos({headerPos.x + availW - closeW, headerPos.y + 4.0f});
        ImGui::PushStyleColor(ImGuiCol_Button, {0.22f, 0.19f, 0.15f, 0.90f});
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kRedHovered);
        if (ImGui::Button("Close", {closeW, titleH - 8.0f})) {
            open = false;
        }
        ImGui::PopStyleColor(2);
        ImGui::SetCursorScreenPos({headerPos.x, headerPos.y + titleH + 10.0f});

        // Tabs
        {
            const float tabBarH = 34.0f;
            const ImVec2 tabStart = ImGui::GetCursorScreenPos();
            const float promptPad = 56.0f;
            const float tabsTotalW = availW - promptPad * 2.0f;
            const float tabSpacing = 5.0f;
            const float tabW = (tabsTotalW - tabSpacing * (kTabCount - 1)) / static_cast<float>(kTabCount);

            ImGui::SetCursorScreenPos({tabStart.x + 2.0f, tabStart.y + (tabBarH - 22.0f) * 0.5f});
            ImGui::PushFont(s_smallFont);
            drawPrompt("PgUp", "LB", 22.0f);
            ImGui::PopFont();

            for (int i = 0; i < kTabCount; ++i) {
                const float x = tabStart.x + promptPad + i * (tabW + tabSpacing);
                const ImVec2 p0{x, tabStart.y};
                const ImVec2 p1{x + tabW, tabStart.y + tabBarH};
                ImGui::SetCursorScreenPos(p0);
                ImGui::PushID(i);
                const bool clicked = ImGui::InvisibleButton("##tab", {tabW, tabBarH}, ImGuiButtonFlags_EnableNav);
                const bool hovered = ImGui::IsItemHovered() || ImGui::IsItemFocused();
                ImGui::PopID();
                if (clicked && s_activeTab != i) {
                    s_activeTab = i;
                    s_focusFirstRow = true;
                }
                const bool selected = (i == s_activeTab);
                const ImVec4 bg = selected ? ImVec4{0.34f, 0.29f, 0.18f, 0.95f}
                                  : hovered ? ImVec4{0.22f, 0.20f, 0.16f, 0.85f}
                                            : ImVec4{0.12f, 0.11f, 0.09f, 0.75f};
                const ImVec4 border = selected ? kLime : withAlpha(kBronzeBorder, hovered ? 0.8f : 0.4f);
                dl->AddRectFilled(p0, p1, toU32(bg), 5.0f);
                dl->AddRect(p0, p1, toU32(border), 5.0f, 0, selected ? 1.8f : 1.0f);
                if (selected) {
                    dl->AddRectFilled({p0.x + 6.0f, p1.y - 3.0f}, {p1.x - 6.0f, p1.y}, toU32(kLimeGlow), 1.5f);
                }
                const ImVec2 lsz = ImGui::CalcTextSize(kTabs[i].name);
                dl->AddText({x + (tabW - lsz.x) * 0.5f, tabStart.y + (tabBarH - lsz.y) * 0.5f},
                            toU32(selected ? ImVec4{1.0f, 0.99f, 0.92f, 1.0f} : kDim), kTabs[i].name);
            }

            ImGui::SetCursorScreenPos({tabStart.x + availW - promptPad + 6.0f, tabStart.y + (tabBarH - 22.0f) * 0.5f});
            ImGui::PushFont(s_smallFont);
            drawPrompt("PgDn", "RB", 22.0f);
            ImGui::PopFont();
            ImGui::SetCursorScreenPos({tabStart.x, tabStart.y + tabBarH + 10.0f});
        }

        // Rows
        const float infoBoxH = 82.0f;
        const float footerH = 34.0f;
        const float bottomReserve = infoBoxH + footerH + 18.0f;

        const config::Config& c = config::get();

        ImGui::PushStyleColor(ImGuiCol_ChildBg, kInnerBg);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {10.0f, 8.0f});
        if (ImGui::BeginChild("settings_body", {0.0f, -bottomReserve},
                              ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened)) {
            kTabs[s_activeTab].draw(c);
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        // What the selected row is for
        ImGui::Dummy({0.0f, 4.0f});
        const ImVec2 infoPos = ImGui::GetCursorScreenPos();
        const ImVec2 infoMax{infoPos.x + availW, infoPos.y + infoBoxH};
        dl->AddRectFilled(infoPos, infoMax, toU32({0.08f, 0.08f, 0.07f, 0.92f}), 6.0f);
        dl->AddRect(infoPos, infoMax, toU32(withAlpha(kBronzeBorder, 0.75f)), 6.0f, 0, 1.2f);
        dl->PushClipRect({infoPos.x + 6.0f, infoPos.y + 4.0f}, {infoMax.x - 6.0f, infoMax.y - 4.0f}, true);
        ImGui::SetCursorScreenPos({infoPos.x + 14.0f, infoPos.y + 8.0f});
        ImGui::BeginGroup();
        // PushTextWrapPos takes window-local X, not screen X.
        ImGui::PushTextWrapPos(infoMax.x - 14.0f - winPos.x);
        if (!s_infoTitle.empty()) {
            ImGui::TextColored(kGold, "%s", s_infoTitle.c_str());
            ImGui::PushFont(s_smallFont);
            ImGui::TextColored(kText, "%s", s_infoDesc.c_str());
            ImGui::PopFont();
        } else {
            ImGui::PushFont(s_smallFont);
            ImGui::TextColored(kDim, "Use Up/Down to choose a setting, Left/Right to change its value, or PgUp/PgDn (LB/RB) to switch tabs.");
            ImGui::PopFont();
        }
        ImGui::PopTextWrapPos();
        ImGui::EndGroup();
        dl->PopClipRect();

        // Button prompts and whether the settings are saved
        const ImVec2 footerMin{infoPos.x, infoMax.y + 6.0f};
        const ImVec2 footerMax{infoPos.x + availW, infoMax.y + 6.0f + footerH};
        dl->AddRectFilled(footerMin, footerMax, toU32({0.09f, 0.08f, 0.07f, 0.92f}), 5.0f);
        dl->AddRect(footerMin, footerMax, toU32(withAlpha(kBronzeBorder, 0.55f)), 5.0f, 0, 1.0f);

        ImGui::SetCursorScreenPos({footerMin.x + 12.0f, footerMin.y + 7.0f});
        ImGui::PushFont(s_smallFont);
        const auto promptHint = [](const char* keyboard, const char* gamepad, const char* label) {
            drawPrompt(keyboard, gamepad, 19.0f);
            ImGui::SameLine(0.0f, 5.0f);
            ImGui::TextColored(kText, "%s", label);
            ImGui::SameLine(0.0f, 14.0f);
        };
        promptHint("PgUp/PgDn", "LB/RB", "Tab");
        promptHint("Up/Down", "D-pad", "Move");
        promptHint("Left/Right", "D-pad", "Change");
        promptHint("Enter", "A", "Select");
        promptHint("Esc", "B", "Close");

        // Save status aligned to the right
        const char* statusText = s_saveFailed ? "Cannot write tns.ini"
                                 : config::isVanilla() ? "Vanilla defaults"
                                 : config::hasUnsavedChanges() ? "Saving..."
                                                               : "Saved automatically";
        const ImVec4 statusCol = s_saveFailed ? kRedHovered
                                 : config::isVanilla() ? kDim
                                                       : kLimeGlow;
        const float sw = ImGui::CalcTextSize(statusText).x;
        ImGui::SetCursorScreenPos({footerMax.x - sw - 12.0f, footerMin.y + 8.0f});
        ImGui::TextColored(statusCol, "%s", statusText);
        ImGui::PopFont();
    }
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);

    if (!open) {
        toggle();
    }
}

// Returns its height
float drawMenuBar() {
    if (!ImGui::BeginMainMenuBar()) {
        return 0.0f;
    }
    ImGui::TextColored(kGold, "The Next Story");
    if (ImGui::MenuItem("Settings (F1)", nullptr, s_open)) {
        toggle();
    }
    if (ImGui::BeginMenu("FPS Overlay")) {
        const int corner = static_cast<int>(config::get().fpsOverlay);
        for (int i = 0; i < static_cast<int>(std::size(kCorners)); i++) {
            if (ImGui::MenuItem(kCorners[i].label, nullptr, i == corner)) {
                change("fps_overlay", kCorners[i].value);
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem("Take Screenshot (F12)")) {
        screenshot::request();
    }
    if (recording::isSupported()) {
        const recording::State state = recording::getStatus().state;
        if (ImGui::MenuItem(state == recording::State::Recording ? "Stop Recording (F9)" : "Record Video (F9)", nullptr,
                            false, state != recording::State::Saving)) {
            host::toggleRecording();
        }
    }
    if (ImGui::MenuItem("Quit")) {
        s_quit = true;
    }
    const float height = ImGui::GetWindowSize().y;
    ImGui::EndMainMenuBar();
    return height;
}

// Shown while the mouse is at the top of the window (keeps fullscreen gamepad view unobstructed).
bool wantsMenuBar() {
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (s_menuBarShown && ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) {
        return true;
    }
    const float reach = s_menuBarShown ? ImGui::GetFrameHeight() + 6.0f : 2.0f;
    return ImGui::IsMousePosValid() && mouse.y >= 0.0f && mouse.y <= reach && mouse.x >= 0.0f &&
           mouse.x <= ImGui::GetIO().DisplaySize.x;
}

void updateFps() {
    const Clock::time_point now = Clock::now();
    if (now - s_fpsUpdated < kFpsUpdate) {
        return;
    }
    s_fpsUpdated = now;
    while (!s_gameFrames.empty() && now - s_gameFrames.front() > kFpsWindow) {
        s_gameFrames.pop_front();
    }
    s_fps = 0.0f;
    s_frameMs = 0.0f;
    if (s_gameFrames.size() >= 2) {
        const float ms = std::chrono::duration<float, std::milli>(s_gameFrames.back() -
                                                                  s_gameFrames.front())
                             .count();
        s_frameMs = ms / static_cast<float>(s_gameFrames.size() - 1);
        s_fps = s_frameMs > 0.0f ? 1000.0f / s_frameMs : 0.0f;
    }
}

void drawFps(config::OverlayCorner corner, float top) {
    using Corner = config::OverlayCorner;
    updateFps();

    const bool right = corner == Corner::TopRight || corner == Corner::BottomRight;
    const bool bottom = corner == Corner::BottomLeft || corner == Corner::BottomRight;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float margin = 12.0f;
    ImGui::SetNextWindowPos({right ? display.x - margin : margin,
                             bottom ? display.y - margin : top + margin},
                            ImGuiCond_Always, {right ? 1.0f : 0.0f, bottom ? 1.0f : 0.0f});
    ImGui::SetNextWindowBgAlpha(0.6f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 14.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12.0f, 5.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, {1.0f, 1.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    if (ImGui::Begin("##fps", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                         ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(kLimeGlow, "%.0f FPS", s_fps);
        ImGui::SameLine();
        ImGui::TextColored(kDim, "%.1f ms", s_frameMs);
    }
    ImGui::End();
    ImGui::PopStyleVar(4);
}

// At the bottom, where the game shows the least. Not part of the video. False if there is nothing to tell.
bool drawRecordingNote() {
    const recording::Status status = recording::getStatus();
    if (status.ended != s_recordingsEnded) {
        s_recordingsEnded = status.ended;
        s_recordingEnded = Clock::now();
    }
    if (s_recordingEnded && Clock::now() - *s_recordingEnded >= kRecordingNoteTime) {
        s_recordingEnded.reset();
    }
    if (status.state == recording::State::Idle && !s_recordingEnded) {
        return false;
    }
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({display.x / 2.0f, display.y - 12.0f}, ImGuiCond_Always, {0.5f, 1.0f});
    ImGui::SetNextWindowBgAlpha(0.6f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 14.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12.0f, 5.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, {1.0f, 1.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    if (ImGui::Begin("##recording", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                         ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_AlwaysAutoResize)) {
        if (status.state == recording::State::Recording) {
            const int seconds = static_cast<int>(status.seconds);
            ImGui::TextColored(kRedHovered, "REC");
            ImGui::SameLine();
            ImGui::Text("%d:%02d", seconds / 60, seconds % 60);
            if (status.dropped != 0) {
                ImGui::SameLine();
                ImGui::TextColored(kDim, "%u frames lost", status.dropped);
            }
        } else if (status.state == recording::State::Saving) {
            ImGui::TextUnformatted("Saving the video...");
        } else if (status.error.empty()) {
            const size_t slash = status.savedPath.find_last_of("/\\");
            ImGui::Text("Saved %s", status.savedPath.c_str() + (slash == std::string::npos ? 0 : slash + 1));
        } else {
            ImGui::TextColored(kRedHovered, "Recording failed: %s", status.error.c_str());
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(4);
    return true;
}

// Not while the settings are open, which show the same. False if there is nothing to tell.
bool drawUpdateBanner(float top) {
    if (s_open || s_updateDismissed) {
        return false;
    }
    const update::Status status = update::getStatus();
    if (status.state != update::State::Available) {
        return false;
    }
    if (!s_bannerShown) {
        s_bannerShown = Clock::now();
    } else if (Clock::now() - *s_bannerShown >= kBannerTime) {
        s_updateDismissed = true;
        return false;
    }
    ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x / 2.0f, top + 12.0f}, ImGuiCond_Always,
                            {0.5f, 0.0f});
    ImGui::SetNextWindowBgAlpha(0.88f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14.0f, 8.0f});
    if (ImGui::Begin("##update", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(kGold, "Update available: v%s", status.version.c_str());
        ImGui::SameLine();
        if (ImGui::Button("Open Release")) {
            openUrl(status.url);
            s_updateDismissed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Dismiss")) {
            s_updateDismissed = true;
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();
    return true;
}

// ---------------------------------------------------------------------------
// Style
// ---------------------------------------------------------------------------

std::string findFallbackFont() {
    static constexpr const char* FONTS[] = {
        "/System/Library/Fonts/SFNS.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "C:\\Windows\\Fonts\\arial.ttf",
        "/system/fonts/Roboto-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
    };
    for (const char* font : FONTS) {
        SDL_PathInfo info;
        if (SDL_GetPathInfo(font, &info) && info.type == SDL_PATHTYPE_FILE) {
            return font;
        }
    }
    return "";
}

ImFont* addFont(const std::string& fallbackPath, float pixels) {
    ImFontAtlas& atlas = *ImGui::GetIO().Fonts;
    const std::span<const uint8_t> embedded = getUiFontData();
    if (!embedded.empty()) {
        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = false;
        if (ImFont* font = atlas.AddFontFromMemoryTTF(const_cast<uint8_t*>(embedded.data()),
                                                      static_cast<int>(embedded.size()), pixels, &cfg)) {
            return font;
        }
    }
    if (!fallbackPath.empty()) {
        if (ImFont* font = atlas.AddFontFromFileTTF(fallbackPath.c_str(), pixels)) {
            return font;
        }
    }
    ImFontConfig fallback;
    fallback.SizePixels = pixels;
    return atlas.AddFontDefault(&fallback);
}

} // namespace

void initStyle(float scale) {
    if (!(scale > 0.0f)) {
        scale = 1.0f;
    }
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;

    // Drawn at the scale of the display
    const std::string fallback = findFallbackFont();
    io.Fonts->Clear();
    io.FontDefault = addFont(fallback, std::round(kTextSize * scale));
    s_smallFont = addFont(fallback, std::round(kSmallTextSize * scale));
    s_headingFont = addFont(fallback, std::round(kHeadingSize * scale));
    s_titleFont = addFont(fallback, std::round(kTitleSize * scale));
    io.FontGlobalScale = 1.0f / scale;

    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsDark(&style);
    style.WindowPadding = {18.0f, 14.0f};
    style.FramePadding = {10.0f, 5.0f};
    style.CellPadding = {8.0f, 5.0f};
    style.ItemSpacing = {8.0f, 4.0f};
    style.WindowRounding = 10.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 6.0f;
    style.GrabRounding = 5.0f;
    style.ScrollbarRounding = 6.0f;
    style.ScrollbarSize = 11.0f;
    style.WindowBorderSize = 1.0f;
    style.WindowMenuButtonPosition = ImGuiDir_None;

    ImVec4* colors = style.Colors;
    const ImVec4 surface = {0.16f, 0.14f, 0.12f, 0.95f};
    const ImVec4 surfaceHovered = {0.24f, 0.21f, 0.17f, 1.00f};
    colors[ImGuiCol_Text] = kText;
    colors[ImGuiCol_TextDisabled] = kDim;
    colors[ImGuiCol_WindowBg] = kPanelBg;
    colors[ImGuiCol_ChildBg] = kInnerBg;
    colors[ImGuiCol_PopupBg] = {0.10f, 0.09f, 0.08f, 0.97f};
    colors[ImGuiCol_MenuBarBg] = {0.09f, 0.08f, 0.07f, 0.90f};
    colors[ImGuiCol_Border] = withAlpha(kBronzeBorder, 0.55f);
    colors[ImGuiCol_Separator] = withAlpha(kBronzeBorder, 0.35f);
    colors[ImGuiCol_FrameBg] = surface;
    colors[ImGuiCol_FrameBgHovered] = surfaceHovered;
    colors[ImGuiCol_FrameBgActive] = surfaceHovered;
    colors[ImGuiCol_Button] = surface;
    colors[ImGuiCol_ButtonHovered] = surfaceHovered;
    colors[ImGuiCol_ButtonActive] = withAlpha(kLime, 0.45f);
    colors[ImGuiCol_Header] = withAlpha(kGold, 0.35f);
    colors[ImGuiCol_HeaderHovered] = withAlpha(kLime, 0.30f);
    colors[ImGuiCol_HeaderActive] = withAlpha(kLime, 0.45f);
    colors[ImGuiCol_TableHeaderBg] = {0.18f, 0.16f, 0.13f, 0.95f};
    colors[ImGuiCol_TableBorderLight] = withAlpha(kBronzeBorder, 0.18f);
    colors[ImGuiCol_TableBorderStrong] = withAlpha(kBronzeBorder, 0.35f);
    colors[ImGuiCol_TableRowBgAlt] = {1.00f, 0.98f, 0.90f, 0.03f};
    colors[ImGuiCol_ScrollbarBg] = {0.04f, 0.04f, 0.03f, 0.50f};
    colors[ImGuiCol_ScrollbarGrab] = withAlpha(kGoldSoft, 0.55f);
    colors[ImGuiCol_ScrollbarGrabHovered] = withAlpha(kGold, 0.80f);
    colors[ImGuiCol_ScrollbarGrabActive] = kLime;
    // The rows draw their own
    colors[ImGuiCol_NavCursor] = {0.0f, 0.0f, 0.0f, 0.0f};
}

void start() {
    const char* show = std::getenv("TNS_SHOW_UI");
    if (show != nullptr && show[0] >= '1' && show[0] <= '9') {
        s_open = true;
        s_activeTab = std::clamp(show[0] - '1', 0, kTabCount - 1);
        s_focusFirstRow = true;
    }
}

void draw() {
    // Aurora has no frame for ImGui while there is nothing to present to
    if (ImGui::GetCurrentContext() == nullptr || ImGui::GetFrameCount() == s_lastFrame) {
        s_visible = false;
        return;
    }
    s_lastFrame = ImGui::GetFrameCount();

    constexpr ImGuiConfigFlags navigation =
        ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    // Enable navigation before drawSettings so initial row focus works on the very first frame.
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags = s_open ? io.ConfigFlags | navigation : io.ConfigFlags & ~navigation;

    s_menuBarShown = wantsMenuBar();
    const float top = s_menuBarShown ? drawMenuBar() : 0.0f;
    if (s_open) {
        drawSettings(top);
    }

    const config::OverlayCorner corner = config::get().fpsOverlay;
    if (corner != config::OverlayCorner::Off) {
        drawFps(corner, top);
    }
    const bool recordingNote = drawRecordingNote();
    const bool updateBanner = drawUpdateBanner(top);
    s_visible = s_menuBarShown || s_open || recordingNote || updateBanner || corner != config::OverlayCorner::Off;

    if (config::hasUnsavedChanges() && Clock::now() - s_lastChange >= kSaveDelay) {
        save();
    }
}

void applyChanges() {
    for (const std::function<void()>& apply : std::exchange(s_changes, {})) {
        apply();
    }
    if (std::exchange(s_savePending, false)) {
        save();
    }
}

void shutdown() {
    applyChanges();
    save();
}

bool isOpen() { return s_open; }

void toggle() {
    s_open = !s_open;
    if (s_open) {
        s_focusFirstRow = true;
        s_infoTitle.clear();
        s_infoDesc.clear();
    } else {
        s_savePending = true; // after the changes of this frame
    }
}

bool isVisible() { return s_visible; }

bool wantsQuit() { return s_quit; }

void noteGameFrame() {
    s_gameFrames.push_back(Clock::now());
    // The display may be off, and then nobody else removes them
    while (s_gameFrames.size() > 2 && s_gameFrames.back() - s_gameFrames.front() > kFpsWindow) {
        s_gameFrames.pop_front();
    }
}

} // namespace ui
} // namespace tns
