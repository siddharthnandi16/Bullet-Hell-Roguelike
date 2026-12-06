#include "play_state.h"
#include "enemy_fire.h"
#include "render/layout.h"
#include "gameplay/player.h"

#include <cstdio>
#include <vector>

namespace {

// Resolves damage from player bullets to enemies.
// Hitboxes are built in dense pool order, so hit.target indexes the pool's
// dense storage. handle_at() turns that index into a handle before lookup.
void resolve_player_hits(BulletTracker& tracker, EnemyPool& enemies) {
    std::vector<Circle> hitboxes;
    hitboxes.reserve(enemies.size());
    for (const Enemy& e : enemies) {
        // Assumed: circular hitbox with radius = half the enemy's width.
        hitboxes.push_back({e.x(), e.y(), e.width() / 2.0f});
    }

    for (const BulletHit& hit : tracker.collide(hitboxes)) {
        // Bomb damage is not involved here, so from_bomb is false.
        // The pool is not changed during this loop, so the handle is current.
        Enemy* target = enemies.get(enemies.handle_at(hit.target));
        if (target == nullptr) {
            continue;
        }
        target->take_damage(static_cast<int>(hit.damage), false);
    }
}

// Enemy bullets live in their own BulletTracker, so every bullet it holds can hit the player.
// Returns true if the player was hit this frame.
bool resolve_enemy_hits(BulletTracker& enemy_bullets, Player& player) {
    if (player.is_dead()) {
        return false;
    }

    const std::vector<Circle> targets{
        Circle{player.x(), player.y(), player.hitbox_radius()}
    };

    // collide() removes each bullet that hits, so no remove call is needed here.
    const std::vector<BulletHit> hits = enemy_bullets.collide(targets);
    if (hits.empty()) {
        return false;
    }

    // Several bullets can hit in one frame, but the player loses only one life per frame.
    player.take_hit();
    std::printf("[debug] player lost a life: %d remaining\n", player.get_current_lives());
    return true;
}

}  // namespace


PlayState::PlayState(const ContentDatabase& db_in, const std::string& wave_id)
    : db(db_in),
      player_tracker(2048, kPlayW, kPlayH),
      enemy_tracker(2048, kPlayW, kPlayH),
      // Placeholder: the ship is hardcoded until ship selection exists.
      player(db.ships.at("fighter_jet"), db.tuning.max_lives, player_tracker),
      wave(db.waves.at(wave_id), db) {
    const ShipDef& ship = db.ships.at(player.id());
    player.add_weapon(ship.starting_weapon, db);
}

void update_playing(PlayState& s, const PlayerInput& input, double dt) {
    // Player: speed, movement, and firing.
    s.player.compute_current_speed(input.moving_diagonally, input.slow_mode);
    s.player.move(input.dx, input.dy, dt, 0.0, kPlayW, 0.0, kPlayH);
    s.player.update_shooting(input.fire_held);

    // Wave: spawn enemies, run their scripts, and record their shots and pattern requests.
    // wave.tick also removes enemies that are dead or asked to despawn.
    ConditionContext world;
    world.player_x = static_cast<float>(s.player.x());
    world.player_y = static_cast<float>(s.player.y());
    world.playfield_bottom = static_cast<float>(kPlayH);
    s.wave.tick(world);

    EnemyPool& enemies = s.wave.enemies();

    // Patterns requested this frame start now, so their first bullets appear on this frame.
    // A request from an enemy that has since died is dropped, since its pattern would end at once.
    for (const PatternStart& p : s.wave.pattern_starts()) {
        if (!enemies.alive(p.owner)) {
            continue;
        }
        s.patterns.start(*p.def, s.db, p.x, p.y, p.owner, p.rotation_deg);
    }

    // Shots become enemy bullets, then all bullets move.
    spawn_enemy_bullets(s.wave.shots(), s.db, s.enemy_tracker);
    s.player_tracker.update(dt);
    s.enemy_tracker.update(dt);

    // Player bullets can kill enemies. Resolve those hits and remove the dead
    // before patterns update, so a pattern whose owner died this frame stops now.
    resolve_player_hits(s.player_tracker, enemies);
    enemies.sweep_dead();

    // A pattern stops once its owner is gone. Bullets it already fired stay on screen.
    s.patterns.update(s.enemy_tracker,
                      [&enemies](EnemyHandle h) { return enemies.alive(h); });

    // Enemy bullets vs. player hitbox.
    resolve_enemy_hits(s.enemy_tracker, s.player);
}
