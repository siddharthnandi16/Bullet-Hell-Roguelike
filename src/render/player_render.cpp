// src/render/player_render.cpp
#include "raylib.h"
#include "gameplay/player.h"
#include "player_render.h"
#include "layout.h"
#include <algorithm>
void draw_player(const Player& player, const Layout& l) {
    Vector2 p = ToScreen(l, player.x(), player.y());
    int sx = (int)p.x;
    int sy = (int)p.y;

    const int font_size = (int)(20 * l.scale);
    const char* glyph = "@";

    // Center the glyph on the position rather than drawing from its top-left corner
    int text_w = MeasureText(glyph, font_size);
    DrawText(glyph, sx - text_w / 2, sy - font_size / 2, font_size, GREEN);

    // Draws player hitbox
    float r = std::max(player.get_width(), player.get_height()) * 0.5f * l.scale;
    DrawCircle(sx, sy, r, RED);
}