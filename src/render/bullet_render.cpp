#include "render/bullet_render.h"
#include <algorithm>
#include <cmath>

namespace {
Color to_color(const Rgba& c) {
    return { c.r, c.g, c.b, c.a };
}

// Draws one shape centred on c.
// len is the size along the direction of travel, wid is the size across it (screen pixels).
// rot is the direction of travel in degrees.
void draw_shape(const std::string& shape, Vector2 c, float len, float wid,
                float rot, Color col) {
    const float r = len * 0.5f;

    if (shape == "rect") {
        DrawRectanglePro({ c.x, c.y, len, wid }, { r, wid * 0.5f }, rot, col);
    }
    else if (shape == "circle") {
        DrawCircleV(c, r, col);
    }
    else if (shape == "ring") {
        DrawRing(c, r * 0.6f, r, 0.0f, 360.0f, 24, col);
    }
    else if (shape == "triangle") {
        DrawPoly(c, 3, r, rot, col);
    }
    else if (shape == "hexagon") {
        DrawPoly(c, 6, r, rot, col);
    }
    else if (shape == "ellipse") {
        DrawEllipse((int)c.x, (int)c.y, r, wid * 0.5f, col);
    }
    else if (shape == "line") {
        float rad = rot * DEG2RAD;
        Vector2 a = { c.x - std::cos(rad) * r, c.y - std::sin(rad) * r };
        Vector2 b = { c.x + std::cos(rad) * r, c.y + std::sin(rad) * r };
        DrawLineEx(a, b, wid, col);
    }
    else {
        // Unknown shape: draw a rectangle so the bullet is still visible.
        // The loader should reject unknown shape names, so this is a fallback only.
        DrawRectanglePro({ c.x, c.y, len, wid }, { r, wid * 0.5f }, rot, col);
    }
}
} // namespace

void draw_bullets(const BulletTracker& tracker, const Layout& layout,
                  const std::map<std::string, Rgba>& palette) {
    for (const RectBullet& b : tracker.bullets()) {
        const BulletTypeDef& type = *b.bullet_type;

        Vector2 c = ToScreen(layout, (float)b.x, (float)b.y);
        float len = std::max(1.0f, (float)b.length * layout.scale);
        float wid = std::max(1.0f, (float)b.width * layout.scale);
        Color col = to_color(palette.at(type.color));

        draw_shape(type.shape, c, len, wid, (float)b.angle_deg, col);
    }
}