#include "enemy_render.h"

#include "raylib.h"

#include <algorithm>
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

Color to_raylib(const Rgba& c) {
    return Color{c.r, c.g, c.b, c.a};
}

std::uint32_t pack(const Rgba& c) {
    return (static_cast<std::uint32_t>(c.r) << 24) |
           (static_cast<std::uint32_t>(c.g) << 16) |
           (static_cast<std::uint32_t>(c.b) << 8) |
            static_cast<std::uint32_t>(c.a);
}

// Key: glyph rows plus packed color. The color is baked into the texture,
// so two enemies with the same glyph and different colors need separate textures.
using GlyphKey = std::pair<std::vector<std::string>, std::uint32_t>;

std::map<GlyphKey, RenderTexture2D>& texture_cache() {
    static std::map<GlyphKey, RenderTexture2D> cache;
    return cache;
}

RenderTexture2D bake_glyph(const std::vector<std::string>& rows, Color color) {
    const int cols = static_cast<int>(rows.front().size());
    const int row_count = static_cast<int>(rows.size());

    RenderTexture2D tex = LoadRenderTexture(cols * kCellW, row_count * kCellH);
    SetTextureFilter(tex.texture, TEXTURE_FILTER_BILINEAR);

    BeginTextureMode(tex);
    ClearBackground(BLANK);
    for (int r = 0; r < row_count; ++r) {
        const std::string& line = rows[static_cast<std::size_t>(r)];
        for (int c = 0; c < static_cast<int>(line.size()); ++c) {
            const char ch = line[static_cast<std::size_t>(c)];
            if (ch == ' ') {
                continue;  // spaces stay transparent
            }
            const char text[2] = {ch, '\0'};
            DrawText(text, c * kCellW, r * kCellH, kFontSize, color);
        }
    }
    EndTextureMode();

    return tex;
}

const RenderTexture2D& glyph_texture(const Enemy& e) {
    auto& cache = texture_cache();
    GlyphKey key{e.glyph(), pack(e.color())};
    auto it = cache.find(key);
    if (it == cache.end()) {
        it = cache.emplace(std::move(key), bake_glyph(e.glyph(), to_raylib(e.color()))).first;
    }
    return it->second;
}

void draw_one_enemy(const Enemy& e, const Layout& layout) {
    const auto& rows = e.glyph();
    if (rows.empty() || rows.front().empty()) {
        return;
    }

    const RenderTexture2D& tex = glyph_texture(e);
    const Vector2 origin = ToScreen(layout, e.x(), e.y());

    // Render textures are stored upside down, so the source height is negative.
    const Rectangle src{
        0.0f,
        0.0f,
        static_cast<float>(tex.texture.width),
        -static_cast<float>(tex.texture.height)};

    const Rectangle dst{
        origin.x,
        origin.y,
        static_cast<float>(e.width()) * layout.scale,
        static_cast<float>(e.height()) * layout.scale};

    DrawTexturePro(tex.texture, src, dst, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
}

}  // namespace

void draw_enemies(const std::vector<Enemy>& enemies, const Layout& layout) {
    for (const Enemy& e : enemies) {
        if (e.alive()) {
            draw_one_enemy(e, layout);
        }
    }
}

void unload_enemy_textures() {
    for (auto& [key, tex] : texture_cache()) {
        UnloadRenderTexture(tex);
    }
    texture_cache().clear();
}
