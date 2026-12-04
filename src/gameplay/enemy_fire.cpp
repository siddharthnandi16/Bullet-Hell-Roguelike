#include "enemy_fire.h"

#include <cmath>

namespace {
constexpr double PI = 3.14159265358979;
constexpr double DEG2RAD = PI / 180.0;
}  // namespace

void spawn_enemy_bullets(const std::vector<WeaponShot>& shots,
                         const ContentDatabase& db,
                         BulletTracker& enemy_tracker) {
    for (const WeaponShot& shot : shots) {
        const BulletTypeDef& bullet = db.bullet_types.at(shot.weapon->bullet_type);
        const WeaponLevel& lv = *shot.level;
        const int n = lv.bullet_count;
        const double spread = lv.angle_deg;

        for (int i = 0; i < n; ++i) {
            // Spread the bullets evenly across the arc, centred on the aim direction.
            const double t = (n == 1) ? 0.0 : (static_cast<double>(i) / (n - 1)) - 0.5;
            const double angle = shot.aim_deg + t * spread;
            const double rad = angle * DEG2RAD;
            const double dx = std::cos(rad);
            const double dy = std::sin(rad);

            RectBullet b{};
            b.x = shot.x;
            b.y = shot.y;
            b.vx = dx * bullet.base_speed;
            b.vy = dy * bullet.base_speed;
            b.angle_deg = angle;
            b.length = bullet.height;
            b.width = bullet.width;
            b.bullet_type = &bullet;
            enemy_tracker.add(b);
        }
    }
}
