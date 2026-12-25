#include "gameplay/bullets.h"
#include "data/content_database.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double PI = 3.14159265358979;
constexpr double DEG2RAD = PI / 180.0;
// Largest distance, in logic units, between test samples of a swept hit.
// It must stay below the smallest expanded radius, or a fast pass can slip between samples.
constexpr double kSweepStepUnits = 2.0;
constexpr int kMaxSweepSteps = 32;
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
void BulletTracker::remove_at(std::size_t i) {
    bullets_[i] = bullets_.back();
    bullets_.pop_back();
}

std::vector<BulletHit> BulletTracker::collide(const std::vector<Circle>& targets) {
    std::vector<BulletHit> hits;
    for (std::size_t i = bullets_.size(); i-- > 0;) {
        for (std::size_t t = 0; t < targets.size(); ++t) {
            if (circle_hits_rect(targets[t], bullets_[i])) {
                hits.push_back(BulletHit{ t, static_cast<double>(bullets_[i].bullet_type->damage) });
                remove_at(i);
                break;
            }
        }
    }
    return hits;
}

std::vector<BulletHit> BulletTracker::collide_swept(const std::vector<SweptCircle>& targets,
                                                    double dt, double forgiveness) {
    std::vector<BulletHit> hits;

    // Walk backwards so swap-with-last removal never skips an unchecked bullet.
    for (std::size_t i = bullets_.size(); i-- > 0;) {
        const RectBullet& b = bullets_[i];

        // Bullet centre at the start and end of the frame.
        const double bx1 = b.x, by1 = b.y;
        const double bx0 = b.x - b.vx * dt, by0 = b.y - b.vy * dt;
        const double dbx = bx1 - bx0, dby = by1 - by0;

        bool removed = false;
        for (std::size_t t = 0; t < targets.size() && !removed; ++t) {
            const SweptCircle& s = targets[t];
            const double dtx = s.x1 - s.x0, dty = s.y1 - s.y0;

            // Sample by relative motion, so a fast bullet and a moving target are both covered.
            const double rel = std::hypot(dbx - dtx, dby - dty);
            int steps = static_cast<int>(std::ceil(rel / kSweepStepUnits));
            steps = std::clamp(steps, 1, kMaxSweepSteps);

            const double r = s.r + forgiveness;
            for (int k = 0; k <= steps; ++k) {
                const double u = static_cast<double>(k) / steps;

                Circle c{ s.x0 + dtx * u, s.y0 + dty * u, r };
                RectBullet at = b;
                at.x = bx0 + dbx * u;
                at.y = by0 + dby * u;

                if (circle_hits_rect(c, at)) {
                    hits.push_back({ t, static_cast<double>(b.bullet_type->damage) });
                    removed = true;
                    break;
                }
            }
        }

        if (removed) {
            remove_at(i);
        }
    }
    return hits;
}