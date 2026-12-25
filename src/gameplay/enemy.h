#pragma once
#include "data/content_database.h"
#include "behavior.h"
#include "enemy_script.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Stable reference to one enemy. After the enemy is removed, its slot is reused
// with a new generation, so an old handle never refers to the new enemy.
struct EnemyHandle {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;   // 0 is never a live generation

    bool valid() const { return generation != 0; }
    friend bool operator==(EnemyHandle a, EnemyHandle b) {
        return a.slot == b.slot && a.generation == b.generation;
    }
    friend bool operator!=(EnemyHandle a, EnemyHandle b) { return !(a == b); }
};

// One shot the script asked for this frame. The caller turns these into bullets.
// aim_deg uses 0 = right, 90 = down.
struct WeaponShot {
    const WeaponDef* weapon;
    const WeaponLevel* level;
    float x;
    float y;
    float aim_deg;
};

// One pattern the script asked to start this frame. The owner's position and
// handle are attached here, so the caller can start the pattern and check its owner later.
struct PatternStart {
    const PatternDef* def = nullptr;   // owned by ContentDatabase
    float x = 0.0f;
    float y = 0.0f;
    EnemyHandle owner;
    float rotation_deg = 0.0f;         // see PatternRequest
};

// Runtime enemy. Each frame, its script runs first (which may move it and request
// shots and patterns), then only the requested ones are returned. Nothing fires on its own.
class Enemy {
public:
    Enemy(const EnemyDef& def, const ContentDatabase& db,
          EnemyScriptRunner script, float x, float y);

    static Enemy from_spawn(const SpawnDef& spawn, const ContentDatabase& db,
                            std::size_t index);

    void tick(const ConditionContext& world,
              std::vector<WeaponShot>& out_shots,
              std::vector<PatternStart>& out_patterns);
    bool take_damage(int amount, bool from_bomb);
    void request_despawn() { despawn_ = true; }
    bool alive() const { return health_ > 0; }
    bool wants_despawn() const { return despawn_; }
    bool required_to_clear() const { return def_->required_to_clear; }
    int contact_damage() const { return def_->contact_damage; }
    bool bomb_immune() const { return def_->bomb_immune; }

    // Set by EnemyPool when the enemy is added. Not meant to be called elsewhere.
    EnemyHandle handle() const { return self_; }
    void assign_handle(EnemyHandle h) { self_ = h; }

    const std::string& id() const { return def_->id; }
    const std::vector<std::string>& tags() const { return def_->tags; }
    const Rgba& color() const { return *color_; }

    float x() const { return x_; }
    float y() const { return y_; }
    int width() const { return def_->width; }
    int height() const { return def_->height; }
    int health() const { return health_; }
    int max_health() const { return def_->max_health; }
    void snapshot_position() { prev_x_ = x_; prev_y_ = y_; }   // call before the frame moves the enemy
    double prev_x() const { return prev_x_; }
    double prev_y() const { return prev_y_; }

    const std::vector<std::string>& glyph() const { return glyph_; }
    void set_glyph(std::vector<std::string> glyph) { glyph_ = std::move(glyph); }

    // File path to the enemy's texture. Empty means no texture; draw the glyph instead.
    const std::string& texture_path() const { return texture_path_; }

    void set_position(float x, float y);
    void set_health(int health);
    WeaponShot shot_for(const std::string& weapon_name, float aim_deg) const;
private:
    struct WeaponSlot {
        std::string name;
        const WeaponDef* def;
        const WeaponLevel* level;
    };
    const EnemyDef* def_;
    const Rgba* color_;
    std::vector<WeaponSlot> weapons_;
    EnemyScriptRunner script_;
    ActionContext actx_;
    float x_;
    float y_;
    double prev_x_ = 0.0;
    double prev_y_ = 0.0;
    int health_;
    bool despawn_ = false;
    EnemyHandle self_;
    std::vector<std::string> glyph_;   // per-instance copy, so scripts can change it
    std::string texture_path_;         // path only; gameplay code does not load textures
};

// Owns all live enemies. Stored densely so iteration is a plain loop, and
// removal swaps the last enemy into the gap. Handles stay valid across that move.
class EnemyPool {
public:
    EnemyHandle spawn(Enemy enemy);

    bool alive(EnemyHandle h) const;
    Enemy* get(EnemyHandle h);
    const Enemy* get(EnemyHandle h) const;
    void remove(EnemyHandle h);

    // Removes every enemy that is dead or has asked to despawn.
    void sweep_dead();

    // Handle of the enemy at a dense position. Use it to map an index from
    // iterating the pool (for example, a hit target) back to a handle.
    EnemyHandle handle_at(std::size_t dense_index) const { return dense_handles_[dense_index]; }

    std::size_t size() const { return dense_.size(); }
    bool empty() const { return dense_.empty(); }

    std::vector<Enemy>::iterator begin() { return dense_.begin(); }
    std::vector<Enemy>::iterator end() { return dense_.end(); }
    std::vector<Enemy>::const_iterator begin() const { return dense_.begin(); }
    std::vector<Enemy>::const_iterator end() const { return dense_.end(); }

private:
    static constexpr std::uint32_t kNoSlot = 0xFFFFFFFFu;

    void remove_dense(std::size_t dense_index);

    std::vector<Enemy> dense_;
    std::vector<EnemyHandle> dense_handles_;    // handle for each dense entry
    std::vector<std::uint32_t> dense_of_slot_;  // dense position for each slot, or kNoSlot
    std::vector<std::uint32_t> generation_;     // current generation for each slot
    std::vector<std::uint32_t> free_slots_;
};

// Runs every enemy's script, collects their shots and pattern starts, then removes the dead ones.
void update_enemies(EnemyPool& enemies,
                    const ConditionContext& world,
                    std::vector<WeaponShot>& out_shots,
                    std::vector<PatternStart>& out_patterns);
