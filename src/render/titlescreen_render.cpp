// titlescreen_render.cpp (place in src/render/)
#include "render/titlescreen_render.h"

namespace {

constexpr float kButtonW = 240.0f;
constexpr float kButtonH = 56.0f;
constexpr float kButtonGap = 16.0f;
constexpr float kFirstButtonY = 0.55f;   // fraction of window height for the top button

const Color kAccent = { 80, 200, 255, 255 };

int Index(TitleButton b) { return static_cast<int>(b); }

const char* Label(TitleButton b) {
    switch (b) {
        case TitleButton::Start:    return "START GAME";
        case TitleButton::Practice: return "PRACTICE MODE";
        case TitleButton::Settings: return "SETTINGS";
    }
    return "";
}

}  // namespace

Rectangle TitleButtonRect(int winW, int winH, TitleButton button) {
    const float top = winH * kFirstButtonY;
    const float y = top + Index(button) * (kButtonH + kButtonGap);
    return { (winW - kButtonW) / 2.0f, y, kButtonW, kButtonH };
}

std::optional<TitleButton> TitleButtonAt(int winW, int winH, Vector2 point) {
    for (int i = 0; i < kTitleButtonCount; ++i) {
        const auto b = static_cast<TitleButton>(i);
        if (CheckCollisionPointRec(point, TitleButtonRect(winW, winH, b))) {
            return b;
        }
    }
    return std::nullopt;
}

void DrawTitle(int winW, int winH, TitleButton selected) {
    ClearBackground(BLACK);

    const char* title = "BULLET-HELL ROGUELIKE";
    const int titleSize = 40;
    DrawText(title, (winW - MeasureText(title, titleSize)) / 2, (int)(winH * 0.3f),
             titleSize, kAccent);

    const int labelSize = 24;
    for (int i = 0; i < kTitleButtonCount; ++i) {
        const auto b = static_cast<TitleButton>(i);
        const Rectangle r = TitleButtonRect(winW, winH, b);
        const Color fill = (b == selected) ? Color{ 40, 90, 120, 255 }
                                           : Color{ 20, 50, 70, 255 };
        DrawRectangleRec(r, fill);
        DrawRectangleLinesEx(r, 2.0f, kAccent);

        const char* label = Label(b);
        DrawText(label,
                 (int)(r.x + (r.width - MeasureText(label, labelSize)) / 2),
                 (int)(r.y + (r.height - labelSize) / 2),
                 labelSize, WHITE);
    }
}
