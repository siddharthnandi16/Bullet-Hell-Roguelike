#include "render/continue_render.h"

#include "raylib.h"

namespace {
constexpr float kBoxW = 300.0f;
constexpr float kBoxH = 120.0f;
constexpr float kBorder = 2.0f;
constexpr int kTitleSize = 24;
constexpr int kHintSize = 18;
constexpr int kTitleY = 28;
constexpr int kHintY = 72;
const Color kDim{0, 0, 0, 160};
}  // namespace

void draw_continue_prompt(const Layout& layout) {
    // Dim only the playfield, so the frozen stage stays visible behind the prompt.
    DrawRectangleRec(layout.play, kDim);

    const Rectangle box{
        layout.play.x + (layout.play.width - kBoxW) / 2.0f,
        layout.play.y + (layout.play.height - kBoxH) / 2.0f,
        kBoxW,
        kBoxH
    };
    DrawRectangleRec(box, BLACK);
    DrawRectangleLinesEx(box, kBorder, WHITE);

    const char* title = "CONTINUE?";
    const char* hint = "Enter: yes     Escape: no";

    const int title_w = MeasureText(title, kTitleSize);
    DrawText(title,
             static_cast<int>(box.x + (box.width - title_w) / 2.0f),
             static_cast<int>(box.y) + kTitleY,
             kTitleSize, WHITE);

    const int hint_w = MeasureText(hint, kHintSize);
    DrawText(hint,
             static_cast<int>(box.x + (box.width - hint_w) / 2.0f),
             static_cast<int>(box.y) + kHintY,
             kHintSize, LIGHTGRAY);
}