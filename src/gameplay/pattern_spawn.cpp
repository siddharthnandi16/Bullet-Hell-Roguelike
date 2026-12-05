#include "gameplay/pattern_spawn.h"

#include <cmath>

namespace {
constexpr double kRadToDeg = 180.0 / 3.14159265358979;
} // namespace

std::size_t spawn_pattern_bullets(BulletTracker& tracker,
                                  const std::vector<SpawnRequest>& requests,
                                  double origin_x,
                                  double origin_y,
                                  const BulletTypeDef& type) {
    std::size_t added = 0;
    for (const SpawnRequest& r : requests) {
        RectBullet b{};
        b.x = origin_x + r.x;
        b.y = origin_y + r.y;
        b.vx = r.vx;                   // logic units per second, same as the tracker
        b.vy = r.vy;
        b.angle_deg = std::atan2(r.vy, r.vx) * kRadToDeg;   // bullet is drawn along its velocity
        b.length = type.height;
        b.width = type.width;
        b.bullet_type = &type;         // must point into storage that outlives the bullet
        if (tracker.add(b)) {
            ++added;
        }
    }
    return added;
}