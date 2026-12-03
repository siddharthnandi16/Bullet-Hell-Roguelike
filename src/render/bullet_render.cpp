#include "render/bullet_render.h"
#include <algorithm>

void draw_bullets(const BulletTracker& tracker, const Layout& layout,
                  const BulletGraphic& graphic) {
    for (const RectBullet& b : tracker.bullets()) {
        Vector2 centre = ToScreen(layout, (float)b.x, (float)b.y);

        // In raylib the rectangle's width runs along its rotation axis,
        // so width is the length of the bullet and height is its width.
        float w = std::max(1.0f, (float)b.length * layout.scale);
        float h = std::max(1.0f, (float)b.width  * layout.scale);
        float rot = (float)b.angle_deg;   // raylib rotates clockwise in degrees, like our angles

        if (graphic.texture) {
            Rectangle src  = { 0.0f, 0.0f, (float)graphic.texture->width,
                                           (float)graphic.texture->height };
            Rectangle dest = { centre.x, centre.y, w, h };
            Vector2 origin = { w * 0.5f, h * 0.5f };
            DrawTexturePro(*graphic.texture, src, dest, origin, rot, graphic.color);
        } else {
            Rectangle dest = { centre.x, centre.y, w, h };
            Vector2 origin = { w * 0.5f, h * 0.5f };
            DrawRectanglePro(dest, origin, rot, graphic.color);
        }
    }
}