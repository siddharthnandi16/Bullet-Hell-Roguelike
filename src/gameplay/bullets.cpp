#include "gameplay/bullets.h"

#include "gameplay/bullets.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double PI = 3.14159265358979;
constexpr double DEG2RAD = PI / 180.0;
} // namespace
bool circle_hits_rect(const Circle& c, const RectBullet& b) {
    // Move the circle centre into the bullet's frame.
    // u runs along the direction of travel, v across it.
    double dx = c.x - b.x;
    double dy = c.y - b.y;
    double ca = std::cos(b.angle_deg * DEG2RAD);
    double sa = std::sin(b.angle_deg * DEG2RAD);
    double u = dx * ca + dy * sa;
    double v = -dx * sa + dy * ca;

    double hu = b.length * 0.5;
    double hv = b.width * 0.5;
    double cu = std::clamp(u, -hu, hu);   // closest point on the rectangle
    double cv = std::clamp(v, -hv, hv);

    double ex = u - cu;
    double ey = v - cv;
    return ex * ex + ey * ey <= c.r * c.r;
}
bool BulletTracker::add(const RectBullet& b) {
    if (bullets_.size() >= cap_) {
        ++failed_spawns_;
        return false;
    }
    bullets_.push_back(b);
    return true;
}

BulletTracker::BulletTracker(std::size_t max_bullets, double play_w, double play_h)
    : cap_(max_bullets), play_w_(play_w), play_h_(play_h) {
    bullets_.reserve(max_bullets);
}
bool BulletTracker::off_screen(const RectBullet& b) const {
    double m = std::max(b.length, b.width);
    return b.x < -m || b.x > play_w_ + m ||
           b.y < -m || b.y > play_h_ + m;
}

void BulletTracker::update(double dt) {
    for (std::size_t i = 0; i < bullets_.size();) {
        RectBullet& b = bullets_[i];
        b.x += b.vx * dt;
        b.y += b.vy * dt;
        if (off_screen(b)) {
            remove_at(i);   // the bullet swapped in is unchecked, so don't advance i
        } else {
            ++i;
        }
    }
}

std::vector<std::size_t> BulletTracker::collide(const std::vector<Circle>& targets) {
    std::vector<std::size_t> hits;
    // Iterate backwards so swap-remove never skips an unchecked bullet.
    for (std::size_t i = bullets_.size(); i-- > 0;) {
        for (std::size_t t = 0; t < targets.size(); ++t) {
            if (circle_hits_rect(targets[t], bullets_[i])) {
                hits.push_back(t);
                remove_at(i);
                break;
            }
        }
    }
    return hits;
}

void BulletTracker::remove_at(std::size_t i) {
    bullets_[i] = bullets_.back();
    bullets_.pop_back();
}
