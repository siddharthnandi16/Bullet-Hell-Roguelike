#ifndef SRC_RENDER_RESULTS_RENDER_H_
#define SRC_RENDER_RESULTS_RENDER_H_

#include <algorithm>
#include <string>

#include "raylib.h"
#include "economy/currency.h"
#include "gameplay/player.h"

// Draws the results screen: score, currency, lives remaining and lives lost.
// Rendering only. Reads the values and changes nothing.
//
// lives_lost is passed in because Player has no getter for lives_lost_total yet.
// Call this once per frame, between BeginDrawing and EndDrawing, after the
// background has been cleared.

namespace results_render {

constexpr int kTitleSize = 80;
constexpr int kLabelSize = 40;
constexpr int kValueSize = 60;
constexpr int kRowSpacing = 90;
constexpr int kMaxPanelWidth = 760;
constexpr int kRuleThickness = 3;

inline void draw_result_row(const char* label, const std::string& value,
                            int y, int left, int right, Color color) {
    // Label and value sit on one line. The value is right-aligned to the panel.
    const int label_y = y + (kValueSize - kLabelSize) / 2;
    DrawText(label, left, label_y, kLabelSize, color);

    const int value_w = MeasureText(value.c_str(), kValueSize);
    DrawText(value.c_str(), right - value_w, y, kValueSize, color);
}

inline void draw_results(const Ledger& ledger, const Player& player,
                         int lives_lost, int win_w, int win_h) {
    const Color text_color = RAYWHITE;
    const Color dim_color = Color{160, 160, 160, 255};

    const int panel_w = std::min(win_w - 40, kMaxPanelWidth);
    const int left = (win_w - panel_w) / 2;
    const int right = left + panel_w;

    // Title, centred above the panel.
    const char* title = "RESULTS";
    const int title_w = MeasureText(title, kTitleSize);
    const int title_y = win_h / 2 - 3 * kRowSpacing;
    DrawText(title, (win_w - title_w) / 2, title_y, kTitleSize, text_color);

    // Rule under the title.
    const int rule_y = title_y + kTitleSize + 20;
    DrawRectangle(left, rule_y, panel_w, kRuleThickness, dim_color);

    // Rows.
    int y = rule_y + 50;
    draw_result_row("SCORE", std::to_string(ledger.score()), y, left, right, text_color);
    y += kRowSpacing;
    draw_result_row("CURRENCY", std::to_string(ledger.currency()), y, left, right, text_color);
    y += kRowSpacing;
    draw_result_row("LIVES", std::to_string(player.get_current_lives()), y, left, right, text_color);
    y += kRowSpacing;
    draw_result_row("LIVES LOST", std::to_string(lives_lost), y, left, right, text_color);

    // Hint at the bottom.
    const char* hint = "Press Enter to continue";
    const int hint_size = 24;
    const int hint_w = MeasureText(hint, hint_size);
    DrawText(hint, (win_w - hint_w) / 2, win_h - 60, hint_size, dim_color);
}

}  // namespace results_render

#endif  // SRC_RENDER_RESULTS_RENDER_H_