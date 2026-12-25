#include "enemy.h"
#include "data/json_loader.h"  // DataError
#include "enemy_script.h"

#include <utility>
namespace {

// An enemy this far past any edge is removed. It is larger than the biggest enemy,
// so an enemy that is still partly on screen is never removed.
constexpr float kOffscreenMargin = 32.0f;

bool outside_playfield(float x, float y, const ConditionContext& world) {
    return x < world.playfield_left - kOffscreenMargin ||
           x > world.playfield_right + kOffscreenMargin ||
           y < world.playfield_top - kOffscreenMargin ||
           y > world.playfield_bottom + kOffscreenMargin;
}

}  // namespace
// ---- EnemyPool ----

EnemyHandle EnemyPool::spawn(Enemy enemy) {
    std::uint32_t slot;
    if (!free_slots_.empty()) {
        slot = free_slots_.back();
        free_slots_.pop_back();
    } else {
        slot = static_cast<std::uint32_t>(generation_.size());
        generation_.push_back(1);      // first generation of a new slot
        dense_of_slot_.push_back(kNoSlot);
    }

    const EnemyHandle h{slot, generation_[slot]};
    enemy.assign_handle(h);

    dense_of_slot_[slot] = static_cast<std::uint32_t>(dense_.size());
    dense_.push_back(std::move(enemy));
    dense_handles_.push_back(h);
    return h;
}

bool EnemyPool::alive(EnemyHandle h) const {
    return h.valid() && h.slot < generation_.size() && generation_[h.slot] == h.generation;
}

Enemy* EnemyPool::get(EnemyHandle h) {
    if (!alive(h)) return nullptr;
    return &dense_[dense_of_slot_[h.slot]];
}

const Enemy* EnemyPool::get(EnemyHandle h) const {
    if (!alive(h)) return nullptr;
    return &dense_[dense_of_slot_[h.slot]];
}

void EnemyPool::remove(EnemyHandle h) {
    if (alive(h)) {
        remove_dense(dense_of_slot_[h.slot]);
    }
}

void EnemyPool::sweep_dead() {
    std::size_t i = 0;
    while (i < dense_.size()) {
        const Enemy& e = dense_[i];
        if (!e.alive() || e.wants_despawn()) {
            remove_dense(i);   // the entry swapped into i has not been checked yet
        } else {
            ++i;
        }
    }
}

void EnemyPool::remove_dense(std::size_t d) {
    const std::uint32_t slot = dense_handles_[d].slot;
    ++generation_[slot];                  // invalidates every handle to this enemy
    dense_of_slot_[slot] = kNoSlot;
    free_slots_.push_back(slot);

    const std::size_t last = dense_.size() - 1;
    if (d != last) {
        dense_[d] = std::move(dense_[last]);
        dense_handles_[d] = dense_handles_[last];
        dense_of_slot_[dense_handles_[d].slot] = static_cast<std::uint32_t>(d);
    }
    dense_.pop_back();
    dense_handles_.pop_back();
}

// ---- Enemy ----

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
    }
    else if (spawn.end_behavior == "self_destruct") {
        end = EndBehavior::SelfDestruct;
    } else {
        throw DataError("spawn of enemy '" + def.id + "' has unknown end_behavior '" +
                        spawn.end_behavior + "'");
    }

    EnemyScriptRunner script = build_runner(EnemyScriptText(spawn.script, index), db, end);
    return Enemy(def, db, std::move(script),
                 static_cast<float>(spawn.x), static_cast<float>(spawn.y));
}

void Enemy::tick(const ConditionContext& world,
                 std::vector<WeaponShot>& out_shots,
                 std::vector<PatternStart>& out_patterns) {
    // Recorded before anything can move the enemy, so the swept collision test
    // covers exactly this frame's motion. Done before the early return so a
    // stale previous position can never be used.
    snapshot_position();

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

    // Patterns take the enemy's position and handle at the moment they are requested.
    for (const PatternRequest& req : actx_.pattern_requests) {
        out_patterns.push_back(PatternStart{req.def, x_, y_, self_, req.rotation_deg});
    }
    actx_.pattern_requests.clear();

    // Checked last, and independent of the script, so every exit removes the enemy.
    if (actx_.despawn_requested || script_.finished() ||
        outside_playfield(x_, y_, world)) {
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

void Enemy::set_position(float x, float y) {
    x_ = x;
    y_ = y;
}

void Enemy::set_health(int health) {
    health_ = health;
}
// ---- Update ----

void update_enemies(EnemyPool& enemies,
                    const ConditionContext& world,
                    std::vector<WeaponShot>& out_shots,
                    std::vector<PatternStart>& out_patterns) {
    for (Enemy& enemy : enemies) {
        enemy.tick(world, out_shots, out_patterns);
    }
    enemies.sweep_dead();
}
