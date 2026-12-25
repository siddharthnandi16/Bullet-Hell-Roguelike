#include "enemy_render.h"

#include "raylib.h"

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace {

// Texel size of one glyph cell in the baked texture. The texture is scaled
// to the enemy's width and height when drawn, so these only set detail.
constexpr int kCellW = 10;
constexpr int kCellH = 16;
constexpr int kFontSize = 16;

// Loaded textures, keyed by path. Entries that failed to load have id == 0
// and are kept so a bad path is not retried every frame.
std::map<std::string, Texture2D> g_enemy_textures;

// Returns the cached texture for a path, loading it on first use.
// Returns nullptr if the file could not be loaded.
const Texture2D* enemy_texture(const std::string& path) {
    auto it = g_enemy_textures.find(path);
    if (it == g_enemy_textures.end()) {
        it = g_enemy_textures.emplace(path, LoadTexture(path.c_str())).first;
    }
    return it->second.id != 0 ? &it->second : nullptr;
}
//Fallback if no texture exists
void draw_glyph_as_text(const Enemy& e, const Layout& layout) {
    const auto& rows = e.glyph();
    if (rows.empty() || rows.front().empty()) {
        return;
    }

    const Font font = GetFontDefault();
    const Vector2 origin = ToScreen(layout, e.x(), e.y());

    const float cols = static_cast<float>(rows.front().size());
    const float nrows = static_cast<float>(rows.size());
    const float cell_w = static_cast<float>(e.width()) * layout.scale / cols;
    const float cell_h = static_cast<float>(e.height()) * layout.scale / nrows;
    const float font_size = cell_h;

    const Rgba& c = e.color();
    const Color color{c.r, c.g, c.b, c.a};

    for (std::size_t r = 0; r < rows.size(); ++r) {
        for (std::size_t col = 0; col < rows[r].size(); ++col) {
            const char ch = rows[r][col];
            if (ch == ' ') {
                continue;
            }

            const char text[2] = {ch, '\0'};
            const Vector2 measured = MeasureTextEx(font, text, font_size, 0.0f);

            const float x = origin.x + static_cast<float>(col) * cell_w + (cell_w - measured.x) * 0.5f;
            const float y = origin.y + static_cast<float>(r) * cell_h + (cell_h - measured.y) * 0.5f;

            DrawTextEx(font, text, Vector2{x, y}, font_size, 0.0f, color);
        }
    }
}
void draw_one_enemy(const Enemy& e, const Layout& layout) {
    const Vector2 origin = ToScreen(layout, e.x(), e.y());

    if (!e.texture_path().empty()) {
        if (const Texture2D* tex = enemy_texture(e.texture_path())) {
            const Rectangle src{
                0.0f,
                0.0f,
                static_cast<float>(tex->width),
                static_cast<float>(tex->height)};

            const Rectangle dst{
                origin.x,
                origin.y,
                static_cast<float>(e.width()) * layout.scale,
                static_cast<float>(e.height()) * layout.scale};

            DrawTexturePro(*tex, src, dst, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
            return;
        }
    }

    // No texture path, or the file failed to load: draw the text glyph.
    const auto& rows = e.glyph();
    if (rows.empty() || rows.front().empty()) {
        return;
    }
    draw_glyph_as_text(e, layout);
}

}  // namespace

void draw_enemies(const EnemyPool& enemies, const Layout& layout) {
    BeginScissorMode(static_cast<int>(layout.play.x),
                     static_cast<int>(layout.play.y),
                     static_cast<int>(layout.play.width),
                     static_cast<int>(layout.play.height));

    for (const Enemy& e : enemies) {
        if (e.alive()) {
            draw_one_enemy(e, layout);
        }
    }

    EndScissorMode();
}

void unload_enemy_textures() {
    for (auto& [path, tex] : g_enemy_textures) {
        if (tex.id != 0) {
            UnloadTexture(tex);
        }
    }
    g_enemy_textures.clear();
}
