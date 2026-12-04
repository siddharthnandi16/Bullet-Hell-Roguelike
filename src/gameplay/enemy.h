#pragma once
#include "data/content_database.h"
#include "behavior.h"
#include "enemy_script.h"

#include <string>
#include <vector>

// One shot the script asked for this frame. The caller turns these into bullets.
// aim_deg uses 0 = right, 90 = down.
struct WeaponShot {
    const WeaponDef* weapon;
    const WeaponLevel* level;
    float x;
    float y;
    float aim_deg;
};

// Runtime enemy. Each frame, its script runs first (which may move it and request
// shots), then only the requested shots are returned. Nothing fires on its own.
class Enemy {
public:
    Enemy(const EnemyDef& def, const ContentDatabase& db,
          EnemyScriptRunner script, float x, float y);

    static Enemy from_spawn(const SpawnDef& spawn, const ContentDatabase& db,
                            std::size_t index);

    void tick(const ConditionContext& world, std::vector<WeaponShot>& out_shots);
    bool take_damage(int amount, bool from_bomb);
    void request_despawn() { despawn_ = true; }
    bool alive() const { return health_ > 0; }
    bool wants_despawn() const { return despawn_; }
    bool required_to_clear() const { return def_->required_to_clear; }
    int contact_damage() const { return def_->contact_damage; }
    bool bomb_immune() const { return def_->bomb_immune; }

    const std::string& id() const { return def_->id; }
    const std::vector<std::string>& tags() const { return def_->tags; }
    const Rgba& color() const { return *color_; }

    float x() const { return x_; }
    float y() const { return y_; }
    int width() const { return def_->width; }
    int height() const { return def_->height; }
    int health() const { return health_; }
    int max_health() const { return def_->max_health; }

    const std::vector<std::string>& glyph() const { return glyph_; }
    void set_glyph(std::vector<std::string> glyph) { glyph_ = std::move(glyph); }

    // File path to the enemy's texture. Empty means no texture; draw the glyph instead.
    const std::string& texture_path() const { return texture_path_; }

private:
    struct WeaponSlot {
        std::string name;
        const WeaponDef* def;
        const WeaponLevel* level;
    };

    WeaponShot shot_for(const std::string& weapon_name, float aim_deg) const;

    const EnemyDef* def_;
    const Rgba* color_;
    std::vector<WeaponSlot> weapons_;
    EnemyScriptRunner script_;
    ActionContext actx_;
    float x_;
    float y_;
    int health_;
    bool despawn_ = false;
    std::vector<std::string> glyph_;   // per-instance copy, so scripts can change it
    std::string texture_path_;         // path only; gameplay code does not load textures
};

void update_enemies(std::vector<Enemy>& enemies,
                    const ConditionContext& world,
                    std::vector<WeaponShot>& out_shots);
