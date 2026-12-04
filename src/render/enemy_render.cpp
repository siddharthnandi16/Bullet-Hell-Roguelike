#include "enemy_render.h"

#include "raylib.h"

#include <algorithm>

namespace {

Color to_raylib(const Rgba& c) {
    return Color{c.r, c.g, c.b, c.a};
}

void draw_one_enemy(const Enemy& e, const Layout& layout) {
    const auto& rows = e.glyph();
    if (rows.empty()) {
        return;
    }

    // Each glyph row takes an equal share of the enemy's height in logic units.
    const float row_units = static_cast<float>(e.height()) / static_cast<float>(rows.size());
    const float cell_h = row_units * layout.scale;   // screen pixels per row
    const float cell_w = cell_h * 0.6f;              // rough monospace width-to-height ratio
    const int font_size = std::max(1, static_cast<int>(cell_h));
    const Color color = to_raylib(e.color());

    const Vector2 origin = ToScreen(layout, e.x(), e.y());

    for (std::size_t row = 0; row < rows.size(); ++row) {
        const std::string& line = rows[row];
        for (std::size_t col = 0; col < line.size(); ++col) {
            const char ch = line[col];
            if (ch == ' ') {
                continue;  // spaces are transparent
            }
            const float px = origin.x + static_cast<float>(col) * cell_w;
            const float py = origin.y + static_cast<float>(row) * cell_h;
            const char text[2] = {ch, '\0'};
            DrawText(text, static_cast<int>(px), static_cast<int>(py), font_size, color);
        }
    }
}

}  // namespace

void draw_enemies(const std::vector<Enemy>& enemies, const Layout& layout) {
    for (const Enemy& e : enemies) {
        if (e.alive()) {
            draw_one_enemy(e, layout);
        }
    }
}