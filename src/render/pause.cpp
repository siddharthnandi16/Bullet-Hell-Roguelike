#include "render/pause.h"

#include "raylib.h"

namespace {

constexpr int kTitleSize = 32;
constexpr int kOptionSize = 20;
constexpr int kHintSize = 12;
constexpr float kOptionW = 220.0f;
constexpr float kOptionH = 44.0f;
constexpr float kOptionGap = 12.0f;

const char* option_label(PauseOption option) {
    return option == PauseOption::Resume ? "UNPAUSE" : "RETURN TO TITLE";
}

}  // namespace

void draw_pause_menu(const Layout& layout, PauseOption selected) {
    const Rectangle p = layout.play;
    DrawRectangleRec(p, Color{0, 0, 0, 170});

    const float cx = p.x + p.width / 2.0f;
    const float cy = p.y + p.height / 2.0f;

    const char* title = "PAUSED";
    DrawText(title,
             static_cast<int>(cx) - MeasureText(title, kTitleSize) / 2,
             static_cast<int>(cy - 120.0f),
             kTitleSize, WHITE);

    const PauseOption options[] = {PauseOption::Resume, PauseOption::ReturnToTitle};
    for (int i = 0; i < 2; ++i) {
        const PauseOption option = options[i];
        const bool is_selected = option == selected;

        const Rectangle r{
            cx - kOptionW / 2.0f,
            cy - 20.0f + static_cast<float>(i) * (kOptionH + kOptionGap),
            kOptionW,
            kOptionH};

        DrawRectangleRec(r, is_selected ? Color{60, 60, 90, 230} : Color{25, 25, 35, 230});
        DrawRectangleLinesEx(r, 2.0f, is_selected ? WHITE : GRAY);

        const char* label = option_label(option);
        DrawText(label,
                 static_cast<int>(r.x + (r.width - MeasureText(label, kOptionSize)) / 2.0f),
                 static_cast<int>(r.y + (r.height - kOptionSize) / 2.0f),
                 kOptionSize, is_selected ? WHITE : LIGHTGRAY);
    }

    const char* hint = "Up/Down: select   Enter: confirm   Esc: resume";
    DrawText(hint,
             static_cast<int>(cx) - MeasureText(hint, kHintSize) / 2,
             static_cast<int>(p.y + p.height - 40.0f),
             kHintSize, LIGHTGRAY);
}