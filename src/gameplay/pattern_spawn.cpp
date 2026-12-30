#include "gameplay/pattern_spawn.h"

#include <cmath>

namespace {
constexpr double kRadToDeg = 180.0 / 3.14159265358979;
} // namespace

std::size_t spawn_pattern_bullets(BulletTracker& tracker,
                                  const std::vector<SpawnRequest>& requests,
                                  double origin_x,
                                  double origin_y,
                                  const BulletTypeDef& type,
                                  BulletWorld& world) {
    std::size_t added = 0;
    for (const SpawnRequest& r : requests) {
        // Pattern bullets are generation 0, the same as weapon bullets.
        // make_bullet sets the angle from the velocity and runs the spawn tags.
        if (tracker.add(make_bullet(type, origin_x + r.x, origin_y + r.y,
                                    r.vx, r.vy, world, 0))) {
            ++added;
        }
    }
    return added;
}