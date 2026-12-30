#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

#include "data/content_database.h"
#include "enemy.h"
#include "gameplay/bullets.h"
#include "gameplay/patterns.h"

// One node of a pattern's layer tree, built once when the pattern starts.
// A shape node holds its primitive, parameters, and bullet type.
// A reference node holds the child pattern's layers.
struct EmitNode {
    const PatternLayer* layer = nullptr;         // owned by ContentDatabase
    const Primitive* prim = nullptr;             // null for a pattern reference
    std::optional<ResolvedParams> params;        // set when prim is set
    const BulletTypeDef* bullet_type = nullptr;  // set when prim is set
    std::vector<EmitNode> children;              // set for a pattern reference
};

struct PatternInstance {
    const PatternDef* def = nullptr;             // owned by ContentDatabase
    std::vector<EmitNode> layers;
    double x = 0.0;                              // world position of the pattern origin
    double y = 0.0;
    double rot_cos = 1.0;                        // rotation applied to every layer and bullet
    double rot_sin = 0.0;
    EnemyHandle owner;                           // the enemy that started this pattern
    int frame = 0;                               // frames since the pattern started
};

class PatternRuntime {
public:
    explicit PatternRuntime(std::size_t max_instances);
    // Starts a pattern at (x, y) for the given owner enemy.
    // Returns false if the instance cap is full. Failures are counted.
    bool start(const PatternDef& def, const ContentDatabase& db,
               double x, double y, EnemyHandle owner, double rotation_deg = 0.0);

    // Per-frame update. For each instance:
    //   - if its owner is no longer alive, or its duration has passed, it is removed
    //     (bullets it already fired stay on screen);
    //   - otherwise its spawns for this frame are added to tracker.
  void update(BulletTracker& tracker, BulletWorld& world,
                            const std::function<bool(EnemyHandle)>& owner_alive);

    std::size_t active_count() const { return instances_.size(); }
    std::size_t failed_starts() const { return failed_starts_; }
    // Removes every active instance. Bullets already fired are not touched here.
    // failed_starts() is kept, so the count covers the whole run.
    void clear() { instances_.clear(); }
    void cancel_owner(EnemyHandle owner);

private:
    void remove_at(std::size_t i);

    std::size_t cap_;
    std::size_t failed_starts_ = 0;
    std::vector<PatternInstance> instances_;
};
