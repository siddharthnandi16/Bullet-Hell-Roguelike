#include "play_state.h"
#include "enemy_fire.h"
#include "render/layout.h"
#include "gameplay/player.h"

#include <cstdio>
#include <stdexcept>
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

// Placeholder: picks the next stage without the stage select screen.
// Takes the first stage that can start, preferring one not yet cleared.
bool choose_next_stage(const PlayState& s, std::string& out_id, Difficulty& out_d) {
    const Progression& p = s.run.progression();
    const int lives = s.player.get_current_lives();

    const StageDef* pick = nullptr;
    for (const auto& [id, stage] : s.db.stages) {
        if (!p.can_start(id, lives)) continue;
        if (pick == nullptr || (p.is_replay(pick->id) && !p.is_replay(id))) pick = &stage;
    }
    if (pick == nullptr) return false;

    out_id = pick->id;
    out_d = pick->variant(Difficulty::Easy) != nullptr ? Difficulty::Easy
                                                       : pick->variants.front().difficulty;
    return true;
}

// Starts a stage visit. Returns false if the variant is missing or the run refuses the start.
bool start_stage(PlayState& s, const std::string& id, Difficulty d) {
    const StageDef& stage = s.db.stages.at(id);
    const StageVariant* variant = stage.variant(d);
    if (variant == nullptr) return false;
    if (!s.run.begin_stage(id)) return false;   // takes a life on a replay

    // Drop the previous visit's state before building the new one.
    s.stage.reset();
    s.plan.reset();
    s.post.reset();
     s.player_tracker.clear();   
    s.enemy_tracker.clear();
    s.patterns.clear();      

    const WavePool& pool = s.db.wave_pools.at(variant->wave_pool_id);
    s.plan.emplace(build_stage_plan(stage, d, pool, s.db.waves, s.rng));
    s.stage.emplace(*s.plan, s.db);

    s.stage_id = id;
    s.difficulty = d;
    s.step = RunStep::Stage;
    s.stage->next();   // starts the first wave
    return true;
}

// Maps the post-stage flow's current step onto the screen step.
void sync_step(PlayState& s) {
    switch (s.post->current()) {
        case PostStageStep::Results:     s.step = RunStep::Results; break;
        case PostStageStep::Shop:        s.step = RunStep::Shop; break;
        case PostStageStep::StageSelect: s.step = RunStep::StageSelect; break;
        case PostStageStep::Ending:      s.step = RunStep::Ending; break;
        case PostStageStep::Done:        s.step = RunStep::Over; break;
    }
}

// Called once the stage has run to Complete. This is the single clear hookup,
// for both a boss at 0 HP and a boss timeout.
void finish_stage(PlayState& s) {
    const StageDef& stage = s.db.stages.at(s.stage_id);

    std::optional<Difficulty> ending_source;
    if (stage.is_final) {
        // Read before the clear. on_stage_cleared overwrites the last cleared difficulty,
        // and the ending depends on the stage before this one.
        ending_source = s.run.progression().last_cleared_difficulty();
        if (!ending_source) {
            throw std::logic_error("final stage cleared with no earlier clear");
        }
    }

    s.run.on_stage_cleared(stage, s.difficulty);

    if (stage.is_final) {
        // one_credit is true until the continue system exists, as agreed.
        s.ending = select_ending(*ending_source, /*one_credit=*/true);
    }

    s.stage.reset();
    s.plan.reset();
    s.post.emplace(stage.is_final, /*practice=*/false);
    sync_step(s);
}

// Called when the wave has ended. Starts the next wave, runs the boss, or finishes the stage.
void advance_after_wave(PlayState& s) {
    StageEvent ev = s.stage->next();
    while (ev.kind == StageEventKind::StartBoss) {
        // Placeholder: there is no boss fight yet, so the boss counts as defeated at once.
        s.stage->on_boss_defeated();
        ev = s.stage->next();
    }
    if (ev.kind == StageEventKind::Complete) {
        finish_stage(s);
    }
}

}  // namespace


PlayState::PlayState(const ContentDatabase& db_in)
    : db(db_in),
      player_tracker(2048, kPlayW, kPlayH),
      enemy_tracker(2048, kPlayW, kPlayH),
      // Placeholder: the ship is hardcoded until ship selection exists.
      player(db_in.ships.at("fighter_jet"), db_in.tuning.max_lives, player_tracker),
      run(player, db_in) {
    player.add_weapon(db.ships.at(player.id()).starting_weapon, db);
}

void confirm(PlayState& s) {
    switch (s.step) {
        case RunStep::StageSelect: {
            std::string id;
            Difficulty d = Difficulty::Easy;
            if (choose_next_stage(s, id, d)) {
                start_stage(s, id, d);
            }
            break;
        }
        case RunStep::Results:
        case RunStep::Shop:
        case RunStep::Ending:
            s.post->advance();
            sync_step(s);
            break;
        case RunStep::Stage:
        case RunStep::Over:
            break;
    }
}

void update_stage(PlayState& s, const PlayerInput& input, double dt) {
    // Player: speed, movement, and firing.
    s.player.compute_current_speed(input.moving_diagonally, input.slow_mode);
    s.player.move(input.dx, input.dy, dt, 0.0, kPlayW, 0.0, kPlayH);
    s.player.update_shooting(input.fire_held);

    if (s.stage->wave_ended()) {
        advance_after_wave(s);
        return;
    }

    ConditionContext world;
    world.player_x = static_cast<float>(s.player.x());
    world.player_y = static_cast<float>(s.player.y());
    world.playfield_bottom = static_cast<float>(kPlayH);
    // Cutscene ids are ignored until the cutscene queue exists.
    s.stage->tick(world);

    // The tick may have ended the wave. This frame's effects are dropped, and the next frame advances.
    if (s.stage->wave_ended()) {
        return;
    }

    EnemyPool& enemies = s.stage->enemies();

    // Patterns requested this frame start now. A request from an enemy that has since died is dropped.
    for (const PatternStart& p : s.stage->pattern_starts()) {
        if (!enemies.alive(p.owner)) {
            continue;
        }
        s.patterns.start(*p.def, s.db, p.x, p.y, p.owner, p.rotation_deg);
    }

    // Shots become enemy bullets, then all bullets move.
    spawn_enemy_bullets(s.stage->shots(), s.db, s.enemy_tracker);
    s.player_tracker.update(dt);
    s.enemy_tracker.update(dt);

    // Player bullets can kill enemies. Remove the dead before patterns update,
    // so a pattern whose owner died this frame stops now.
    resolve_player_hits(s.player_tracker, enemies);
    enemies.sweep_dead();

    s.patterns.update(s.enemy_tracker,
                      [&enemies](EnemyHandle h) { return enemies.alive(h); });

    resolve_enemy_hits(s.enemy_tracker, s.player);
}
