#include "render/settings_render.h"
#include "raylib.h"
#include <string>

namespace {

constexpr int kRowHeight = 36;
constexpr int kLabelSize = 20;

std::string keys_text(const Controls& c, Action a) {
    std::string out;
    for (int k : c.keys(a)) {
        const char* name = key_name(k);
        if (!name) continue;
        if (!out.empty()) out += ", ";
        out += name;
    }
    return out.empty() ? "(none)" : out;
}

void draw_centered(const char* text, int y, int size, Color color, int winW) {
    int w = MeasureText(text, size);
    DrawText(text, (winW - w) / 2, y, size, color);
}

} // namespace

void draw_settings(const SettingsState& s, int winW, int winH) {
    draw_centered("CONTROLS", winH / 8, 40, WHITE, winW);

    const int labelX = winW / 4;
    const int valueX = winW / 2;
    const int top = winH / 4;

    for (std::size_t row = 0; row < kSettingsRowCount; ++row) {
        int y = top + static_cast<int>(row) * kRowHeight;
        bool selected = row == s.cursor;

        if (selected) {
            DrawRectangle(labelX - 12, y - 6, winW / 2 + 24, kRowHeight - 4,
                          Color{60, 60, 80, 255});
        }

        Color labelColor = selected ? YELLOW : LIGHTGRAY;

        if (row < kActionCount) {
            Action a = static_cast<Action>(row);
            DrawText(action_name(a), labelX, y, kLabelSize, labelColor);

            if (selected && s.capturing) {
                DrawText("Press a key...", valueX, y, kLabelSize, YELLOW);
            } else {
                DrawText(keys_text(s.working, a).c_str(), valueX, y,
                         kLabelSize, labelColor);
            }
        } else if (row == kActionCount) {
            DrawText("Reset to defaults", labelX, y, kLabelSize, labelColor);
        } else {
            DrawText("Back", labelX, y, kLabelSize, labelColor);
        }
    }

    draw_centered(s.message.c_str(), winH * 85 / 100, kLabelSize, SKYBLUE, winW);
    draw_centered("Enter: change     Escape: back", winH * 92 / 100,
                  kLabelSize - 4, GRAY, winW);
}