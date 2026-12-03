#pragma once
#include <cstddef>
#include <vector>

// Angles are in degrees. 0 = right, -90 = up (screen y grows downward).
struct RectBullet {
    double x, y;        // centre, logic units
    double vx, vy;      // units per second
    double angle_deg;   // direction of travel
    double length;      // size along the direction of travel
    double width;       // size across the direction of travel
};

// Circular hitbox for enemies and bosses.
struct Circle {
    double x, y, r;
};

class BulletTracker {
public:
    // play_w and play_h are the playfield size in logic units.
    // Pass kPlayW and kPlayH from render/layout.h.
    BulletTracker(std::size_t max_bullets, double play_w, double play_h);

    bool add(const RectBullet& b);   // returns false and counts the failure at the cap
    void update(double dt);                    // moves bullets and removes those off screen

    // Removes each bullet that hits a target. Returns the index of every target hit.
    std::vector<std::size_t> collide(const std::vector<Circle>& targets);

    const std::vector<RectBullet>& bullets() const { return bullets_; }
    std::size_t size() const { return bullets_.size(); }
    std::size_t failed_spawns() const { return failed_spawns_; }

private:
    void remove_at(std::size_t i);   // swap-with-last removal
    bool off_screen(const RectBullet& b) const;

    std::vector<RectBullet> bullets_;
    std::size_t cap_;
    double play_w_;
    double play_h_;
    std::size_t failed_spawns_ = 0;
};