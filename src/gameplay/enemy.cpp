#include "enemy.h"
#include "data/json_loader.h"  // DataError
#include "enemy_script.h"

#include <algorithm>
#include <utility>

void update_enemies(std::vector<Enemy>& enemies,
                    const ConditionContext& world,
                    std::vector<WeaponShot>& out_shots) {
    for (auto& enemy : enemies) {
        enemy.tick(world, out_shots);
    }

    enemies.erase(
        std::remove_if(enemies.begin(), enemies.end(),
                       [](const Enemy& e) { return !e.alive() || e.wants_despawn(); }),
        enemies.end());
}

Enemy::Enemy(const EnemyDef& def, const ContentDatabase& db,
             EnemyScriptRunner script, float x, float y)
    : def_(&def),
      color_(nullptr),
      script_(std::move(script)),
      x_(x),
      y_(y),
      health_(def.max_health),
      glyph_(def.glyph),
      texture_path_(def.texture_path) {
    if (def.max_health <= 0) {
        throw DataError("enemy '" + def.id + "' has non-positive max_health");
    }

    auto pal = db.palette.find(def.color);
    if (pal == db.palette.end()) {
        throw DataError("enemy '" + def.id + "' uses unknown palette color '" + def.color + "'");
    }
    color_ = &pal->second;

    weapons_.reserve(def.weapons.size());
    for (const auto& weapon_name : def.weapons) {
        auto wit = db.weapons.find(weapon_name);
        if (wit == db.weapons.end()) {
            throw DataError("enemy '" + def.id + "' references unknown weapon '" + weapon_name + "'");
        }
        const WeaponDef& w = wit->second;

        const int level_index = w.starting_level - 1;
        if (level_index < 0 || level_index >= static_cast<int>(w.levels.size())) {
            throw DataError("weapon '" + w.id + "' has starting_level outside its levels");
        }
        weapons_.push_back(WeaponSlot{weapon_name, &w, &w.levels[level_index]});
    }
}

Enemy Enemy::from_spawn(const SpawnDef& spawn, const ContentDatabase& db,
                        std::size_t index) {
    auto it = db.enemies.find(spawn.enemy);
    if (it == db.enemies.end()) {
        throw DataError("spawn references unknown enemy '" + spawn.enemy + "'");
    }
    const EnemyDef& def = it->second;

    EndBehavior end;
    if (spawn.end_behavior == "exit") {
        end = EndBehavior::Exit;
    } else if (spawn.end_behavior == "loop") {
        end = EndBehavior::Loop;
    } else {
        throw DataError("spawn of enemy '" + def.id + "' has unknown end_behavior '" +
                        spawn.end_behavior + "'");
    }

    EnemyScriptRunner script = build_runner(EnemyScriptText(spawn.script, index), db, end);
    return Enemy(def, db, std::move(script),
                 static_cast<float>(spawn.x), static_cast<float>(spawn.y));
}

void Enemy::tick(const ConditionContext& world, std::vector<WeaponShot>& out_shots) {
    if (!alive() || despawn_) {
        return;
    }

    ConditionContext cond = world;
    cond.x = x_;
    cond.y = y_;
    cond.screen_exit = y_ > world.playfield_bottom;
    cond.health_fraction = static_cast<float>(health_) / static_cast<float>(def_->max_health);

    actx_.x = x_;
    actx_.y = y_;
    script_.tick(actx_, cond);
    x_ = actx_.x;
    y_ = actx_.y;

    for (const FireRequest& req : actx_.fire_requests) {
        out_shots.push_back(shot_for(req.weapon, req.aim_deg));
    }
    actx_.fire_requests.clear();

    if (actx_.despawn_requested || script_.finished()) {
        despawn_ = true;
    }
}

bool Enemy::take_damage(int amount, bool from_bomb) {
    if (!alive()) {
        return false;
    }
    if (from_bomb && def_->bomb_immune) {
        return false;
    }
    health_ -= amount;
    if (health_ < 0) {
        health_ = 0;
    }
    return !alive();
}

WeaponShot Enemy::shot_for(const std::string& weapon_name, float aim_deg) const {
    for (const auto& slot : weapons_) {
        if (slot.name == weapon_name) {
            return WeaponShot{slot.def, slot.level, x_, y_, aim_deg};
        }
    }
    throw DataError("enemy '" + def_->id + "' script fires unknown weapon '" + weapon_name + "'");
}
