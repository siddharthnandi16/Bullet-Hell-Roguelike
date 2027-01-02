#pragma once
#include "data/content_database.h"
#include "util/rng.h"
#include <cstddef>
#include <vector>

// Angles are in degrees. 0 = right, -90 = up (screen y grows downward).
struct RectBullet {
    double x, y;                    // centre, logic units
    double vx, vy;                  // units per second
    double angle_deg;               // direction of travel; keep in step with vx, vy via set_velocity
    double length;                  // size along the direction of travel
    double width;                   // size across the direction of travel
    const BulletTypeDef* bullet_type;
    int age_frames = 0;             // frames since spawn; incremented once per tracker update
    double registers[2] = {0, 0};   // per-bullet values for scripts and tags, e.g. a random angle chosen at spawn
    int generation = 0;             // 0 = fired by a weapon or pattern; a child is its parent + 1
    bool despawn_requested = false;
    std::uint32_t fired_mask = 0;   // one bit per once-rule; see bullet_script.h
};

// Circular hitbox for enemies and bosses.
struct Circle {
    double x, y, r;
};

struct BulletHit {
    std::size_t target;   // index into the targets vector
    double damage;        // damage carried by the bullet that hit
};

// A target circle that moved from (x0, y0) to (x1, y1) during the frame.
struct SweptCircle {
    double x0, y0;
    double x1, y1;
    double r;
};

struct Point {
    double x, y;
};

// What bullet updates need from the game each frame.
struct BulletWorld {
    double player_x = 0.0, player_y = 0.0;
    const std::vector<Point>* enemies = nullptr;  // null for enemy bullets; set for player bullets
    Rng* rng = nullptr;                           // the run's Rng
    std::vector<RectBullet>* pending_spawns = nullptr;  // the owning tracker's child queue
    double dt = 0.0; 
};

// Sets the velocity and keeps angle_deg in step with it. Use this for every velocity change.
void set_velocity(RectBullet& b, double vx, double vy);

// The one place a bullet is created. Runs the type's spawn tags.
RectBullet make_bullet(const BulletTypeDef& type, double x, double y,
                       double vx, double vy, BulletWorld& world, int generation = 0);

bool circle_hits_rect(const Circle& c, const RectBullet& b);

class BulletTracker {
public:
    // play_w and play_h are the playfield size in logic units.
    // Pass kPlayW and kPlayH from render/layout.h.
    BulletTracker(std::size_t max_bullets, double play_w, double play_h);

    bool add(const RectBullet& b);   // returns false and counts the failure at the cap

    // Ages each bullet, runs its update tags, moves it, and removes those off screen.
    void update(double dt, BulletWorld& world);

    const std::vector<RectBullet>& bullets() const { return bullets_; }
    std::size_t size() const { return bullets_.size(); }
    std::size_t failed_spawns() const { return failed_spawns_; }

    std::vector<BulletHit> collide(const std::vector<Circle>& targets);

    // Like collide(), but tests each bullet's path and each target's path over the frame.
    // dt is the same frame time passed to update(). Bullets must already be updated.
    std::vector<BulletHit> collide_swept(const std::vector<SweptCircle>& targets,
                                         double dt, double forgiveness);
    // The child queue. play_state passes it to make_world for creation-time spawns.
    std::vector<RectBullet>& pending_spawns() { return pending_; }
    // Removes every bullet. failed_spawns() is kept, so the count covers the whole run.
       void clear() { bullets_.clear(); pending_.clear(); }


private:
    void remove_at(std::size_t i);   // swap-with-last removal
    bool off_screen(const RectBullet& b) const;
    void drain_pending();  
    
    std::vector<RectBullet> bullets_;
    std::size_t cap_;
    double play_w_;
    double play_h_;
    std::size_t failed_spawns_ = 0;
       std::vector<RectBullet> pending_;
};

// Queues a child of parent's type. Position is copied from the parent. Returns false
// if the parent is already at its type's max_generation. Throws std::logic_error if
// child_type is not listed in the parent type's children, or if world has no queue.
bool spawn_child(const RectBullet& parent, const BulletTypeDef& child_type,
                 double vx, double vy, BulletWorld& world);