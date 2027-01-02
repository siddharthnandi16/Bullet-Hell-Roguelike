#include "play_state.h"
#include "enemy_fire.h"
#include "gameplay/bullets.h"
#include "render/layout.h"
#include "gameplay/player.h"
#include "economy/currency.h"
#include "platform/shop_input.h"
#include "economy/payout.h"

#include <cstdio>
#include <stdexcept>
#include <vector>

namespace {
// Extra reach, in logic units, added to every enemy hitbox against player bullets.
// Bullets within this distance of the sprite's edge count as hits.
// On screen this is kPlayerHitForgiveness * layout.scale pixels, so at scale 1 it is about 5 px.
constexpr double kPlayerHitForgiveness = 2.0;
// Resolves damage from player bullets to enemies.
// Hitboxes are built in dense pool order, so hit.target indexes the pool's
// dense storage. handle_at() turns that index into a handle before lookup.
void resolve_player_hits(BulletTracker& tracker, EnemyPool& enemies, double dt) {
    std::vector<SweptCircle> hitboxes;
    std::vector<EnemyHandle> handles;
    hitboxes.reserve(enemies.size());
    handles.reserve(enemies.size());

    for (const Enemy& e : enemies) {
        // Assumed: x() and y() are the top-left corner, so the centre is half a size in.
        // If they turn out to be the centre, drop the half-size terms.
        const double hw = e.width() / 2.0;
        const double hh = e.height() / 2.0;

        // Start and end of the frame, so the target's own motion is swept too.
        hitboxes.push_back({
            e.prev_x() + hw, e.prev_y() + hh,
            e.x() + hw,      e.y() + hh,
            hw                       // radius: half the width, as before
        });
        handles.push_back(e.handle());
    }

    // Handles are stored instead of dense indices, so removals cannot misroute a hit.
    for (const BulletHit& hit : tracker.collide_swept(hitboxes, dt, kPlayerHitForgiveness)) {
        Enemy* target = enemies.get(handles[hit.target]);
        if (target == nullptr) {
            continue;
        }
        target->take_damage(static_cast<int>(hit.damage), false);
    }
}

// Enemy bullets live in their own BulletTracker, so every bullet it holds can hit the player.
// Returns true if the player was hit this frame.
bool resolve_enemy_hits(BulletTracker& enemy_bullets, Player& player, int& lives_lost) {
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
    ++lives_lost;
    std::printf("[debug] player lost a life: %d remaining\n", player.get_current_lives());
    return true;
}

// Centres of the living enemies, for player bullets that home on them.
// Uses the same top-left assumption as resolve_player_hits.
void collect_enemy_points(const EnemyPool& enemies, std::vector<Point>& out) {
    out.clear();
    for (const Enemy& e : enemies) {
        out.push_back(Point{ e.x() + e.width() / 2.0, e.y() + e.height() / 2.0 });
    }
}

// The world a bullet update sees this frame. Enemy bullets pass nullptr for enemy_points.
BulletWorld make_world(PlayState& s, const std::vector<Point>* enemy_points,
                       BulletTracker& tracker) {
    BulletWorld w;
    w.player_x = s.player.x();
    w.player_y = s.player.y();
    w.enemies = enemy_points;
    w.rng = &s.rng;
    w.pending_spawns = &tracker.pending_spawns();
    return w;
}
//Forward declaration of chain_column, a helper used by start_stage
std::size_t chain_column(const ContentDatabase& db, const std::string& stage_id);
// Starts a stage visit. Returns false if the variant is missing or the run refuses the start.
// The id is taken by reference, so callers must pass a copy when it lives in s.select.
// In Practice the run is not asked: no lock, no life cost
bool start_stage(PlayState& s, const std::string& id, Difficulty d) {
    const StageDef& stage = s.db.stages.at(id);
    const StageVariant* variant = stage.variant(d);
    if (variant == nullptr) return false;
    if (s.mode == SelectMode::Run && !s.run.begin_stage(id)) return false;   // takes a life on a replay

    // Drop the previous visit's state before building the new one.
    s.stage.reset();
    s.plan.reset();
    s.post.reset();
    s.select.reset();
    s.shop.reset();
    reset_shop_screen(s.shop_screen);
    s.dialog = Dialog::None;
    s.player_tracker.clear();
    s.enemy_tracker.clear();
    s.patterns.clear();
    s.boss.reset();
    s.boss_pool = EnemyPool{};
    s.pending_capture_bonus = 0;
    if (s.mode == SelectMode::Practice) {
    const int rank = s.player.main_weapon_starting_level()
                   + static_cast<int>(chain_column(s.db, id));
    s.player.set_main_weapon_level(rank);
}

    const WavePool& pool = s.db.wave_pools.at(variant->wave_pool_id);
    s.plan.emplace(build_stage_plan(stage, d, pool, s.db.waves, s.rng));
    s.stage.emplace(*s.plan, s.db);

    s.stage_id = id;
    s.difficulty = d;
    s.step = RunStep::Stage;
    s.stage->next();   // starts the first wave
    return true;
}

// Builds the stage select screen. Sets step to StageSelect.
// In Practice the progression is ignored and no line is drawn, because last_clear is never set there.
void open_stage_select(PlayState& s) {
    s.step = RunStep::StageSelect;
    s.dialog = Dialog::None;
    s.select = build_stage_select(s.db, s.run.progression(), s.mode,
                                  s.player.get_current_lives(),
                                  /*hard_locked=*/false,   // continue system not built yet
                                  s.last_clear);
}

// Rolls a fresh set of offers and sets step to Shop.
// Practice never reaches here, because its post-stage flow skips the shop.
void open_shop(PlayState& s) {
    s.step = RunStep::Shop;
    s.shop.emplace(s.db.upgrades, s.run, s.db.tuning.shop_size, s.rng);
    reset_shop_screen(s.shop_screen);
}

// Maps the post-stage flow's current step onto the screen step.
void sync_step(PlayState& s) {
    switch (s.post->current()) {
        case PostStageStep::Results:     s.step = RunStep::Results; break;
        case PostStageStep::Shop:        open_shop(s); break;
        case PostStageStep::StageSelect: open_stage_select(s); break;
        case PostStageStep::Ending:      s.step = RunStep::Ending; break;
        case PostStageStep::Done:        s.step = RunStep::Over; break;
    }
}

// Called once the stage has run to Complete. This is the single clear hookup,
// for both a boss at 0 HP and a boss timeout.
// In Practice nothing is recorded, and the final stage always shows the bad ending.
void finish_stage(PlayState& s) {
    const StageDef& stage = s.db.stages.at(s.stage_id);
    const bool practice = s.mode == SelectMode::Practice;

    // Read before any clear. The clear overwrites the last cleared difficulty.
    std::optional<Difficulty> ending_source;
    if (stage.is_final && !practice) {
        ending_source = s.run.progression().last_cleared_difficulty();
        if (!ending_source) {
            throw std::logic_error("final stage cleared with no earlier clear");
        }
    }

    if (!practice) {
        // Check for a replay before the clear marks the stage as cleared.
        const bool replay = s.run.progression().is_replay(s.stage_id);

        s.run.on_stage_cleared(stage, s.difficulty);
        s.last_clear = LastClear{stage.id, s.difficulty};

        if (!replay) {
            s.player.raise_main_weapon_level(1);
        }
    }

    if (stage.is_final) {
        // Practice is never a 1CC, so it always gets the bad ending.
        s.ending = practice ? Ending::Bad
                            : select_ending(*ending_source, !continued(s.run.continues()));
    }

    s.stage.reset();
    s.plan.reset();
    s.post.emplace(stage.is_final, practice);
    sync_step(s);
}

void clear_bullets(PlayState& s) {
    s.player_tracker.clear();
    s.enemy_tracker.clear();
    s.patterns.clear();
}

// The boss definition for the current stage variant.
const BossDef& current_boss_def(const PlayState& s) {
    const StageDef& stage = s.db.stages.at(s.stage_id);
    const StageVariant* variant = stage.variant(s.difficulty);
    return s.db.bosses.at(variant->boss_id);
}

// Pays the capture bonuses earned during this stage. Runs in every mode, because
// the Practice score display needs it too.
void pay_capture_bonus(Ledger& ledger, int& pending) {
    if (pending > 0) {
        ledger.earn(pending);
        pending = 0;
    }
}

// Pays the boss clear bonus and any capture bonuses from this fight.
// Runs as soon as the fight ends, before the shop opens.
void pay_boss_rewards(PlayState& s) {
    s.ledger.earn(current_boss_def(s).clear_bonus);
    pay_capture_bonus(s.ledger, s.pending_capture_bonus);
}
// Drops the stage in progress without a clear. Capture bonuses already earned are still paid.
void abandon_stage(PlayState& s) {
    pay_capture_bonus(s.ledger, s.pending_capture_bonus);
    s.stage.reset();
    s.plan.reset();
    s.boss.reset();
    s.boss_pool = EnemyPool{};
    clear_bullets(s);
}
// Runs after any hit that may have taken the last life.
// Returns true if this frame must stop here.
// Practice offers the same continue prompt as a run. Run mode keeps its policy in on_zero_lives.
bool handle_zero_lives(PlayState& s) {
    if (s.player.get_current_lives() > 0) {
        return false;
    }
    if (s.mode == SelectMode::Practice ||
        on_zero_lives(s.mode) == ZeroLivesAction::OfferContinue) {
        s.dialog = Dialog::ConfirmContinue;
        return true;
    }
    // No continue offered: drop the stage and restore lives so the next stage starts full.
    abandon_stage(s);
    s.player.set_lives(s.db.tuning.max_lives);
    open_stage_select(s);
    return true;
}

void begin_boss(PlayState& s) {
    s.boss = start_boss(current_boss_def(s), s.db, s.boss_pool);
}

// One frame of the boss fight. Runs in place of the wave path.
void update_boss(PlayState& s, double dt) {
    ConditionContext world;
    world.player_x = static_cast<float>(s.player.x());
    world.player_y = static_cast<float>(s.player.y());
    world.playfield_bottom = static_cast<float>(kPlayH);

    EnemyPool& pool = s.boss_pool;
    BossFrame frame{pool, s.patterns, world};

    std::vector<WeaponShot> shots;
    s.boss->tick(frame, shots);

    std::vector<Point> enemy_points;
    collect_enemy_points(pool, enemy_points);
    BulletWorld enemy_world  = make_world(s, nullptr, s.enemy_tracker);
    spawn_enemy_bullets(shots, s.db, s.enemy_tracker, enemy_world);

    BulletWorld player_world = make_world(s, &enemy_points, s.player_tracker);
s.player_tracker.update(dt, player_world);
    s.enemy_tracker.update(dt, enemy_world);

    resolve_player_hits(s.player_tracker, pool, dt);
    pool.sweep_dead();

    s.patterns.update(s.enemy_tracker, enemy_world,
                      [&pool](EnemyHandle h) { return pool.alive(h); });

        if (resolve_enemy_hits(s.enemy_tracker, s.player, s.lives_lost_this_wave)) {
        s.boss->note_life_lost();
        if (handle_zero_lives(s)) {
            return;   // paused for the prompt, or back to stage select in Practice
        }
    }

    // Events are drained after this frame's damage, so a spell that ends
    // this frame is judged on everything that happened in it.
    for (const BossEvent& ev : s.boss->drain_events()) {
        if (ev.kind == BossEventKind::SpellEnded) {
            clear_bullets(s);   // spell end clears the screen
            if (ev.captured) {
                s.pending_capture_bonus += ev.capture_bonus;
            }
        }
    }

    if (s.boss->finished()) {
        // Pays all pending rewards before the shop opens.
        pay_boss_rewards(s);

        // Covers both defeat and a final-spell timeout, which ends the fight.
        s.boss.reset();
        s.boss_pool = EnemyPool{};
        clear_bullets(s);
        s.stage->on_boss_defeated();

        StageEvent ev = s.stage->next();
        if (ev.kind == StageEventKind::Complete) {
            finish_stage(s);
        }
    }
}

// Called once the wave has ended. Starts the boss, or finishes the stage.
void advance_after_wave(PlayState& s) {
        if (s.stage->wave_cleared()) {
        const PayoutRules rules{
            s.db.tuning.lives_penalty,
            s.db.tuning.speed_floor_ratio,
            s.db.tuning.multiplier_min,
            s.db.tuning.multiplier_max,
        };
        pay_wave(s.ledger, s.stage->ended_wave(),
                 s.stage->ended_wave_frames() / 60.0,
                 s.lives_lost_this_wave, rules);
    }
      std::fprintf(stderr, "[debug] currency=%d score=%d\n",
             s.ledger.currency(), s.ledger.score());
    s.lives_lost_this_wave = 0;
    StageEvent ev = s.stage->next();
    if (ev.kind == StageEventKind::StartBoss) {
        begin_boss(s);
        return;
    }
    if (ev.kind == StageEventKind::Complete) {
        finish_stage(s);
    }
  ;
}

// Enter on the cursor frame. A blocked frame does nothing; the status box already shows why.
void enter_selected_frame(PlayState& s) {
    const StageFrame& f = s.select->frames[s.select->cursor];
    if (!f.enterable()) return;

    if (f.status == FrameStatus::Replay) {
        s.dialog = Dialog::ConfirmReplay;
        return;
    }

    // Copy before start_stage, which clears s.select and so owns f.
    const std::string id = f.stage_id;
    const Difficulty d = f.difficulty;
    start_stage(s, id, d);
}

// Answers the open dialog. No closes it. Yes on a replay starts the stage. Yes on exit returns to the title.
void answer_dialog(PlayState& s, bool yes) {
    const Dialog open = s.dialog;
    s.dialog = Dialog::None;
    if (!yes) return;

    if (open == Dialog::ConfirmExit) {
        s.select.reset();
        s.step = RunStep::Over;   // main returns to the title and discards the run
        return;
    }

    if (open == Dialog::ConfirmReplay) {
        // Copy before start_stage, which clears s.select and so owns f.
        const StageFrame& f = s.select->frames[s.select->cursor];
        const std::string id = f.stage_id;
        const Difficulty d = f.difficulty;
        start_stage(s, id, d);
    }
}

std::size_t chain_column(const ContentDatabase& db, const std::string& stage_id) {
    std::string cur;
    for (const auto& [id, st] : db.stages)
        if (st.is_start) cur = id;

    std::size_t column = 0;
    while (cur != stage_id) {
        const StageDef& st = db.stages.at(cur);
        if (st.next_stage.empty())
            throw std::logic_error("stage is not on the progression chain: " + stage_id);
        cur = st.next_stage;
        ++column;
    }
    return column;
}

}  // namespace


PlayState::PlayState(const ContentDatabase& db_in, SelectMode mode_in)
    : db(db_in),
      mode(mode_in),
      player_tracker(2048, kPlayW, kPlayH),
      enemy_tracker(2048, kPlayW, kPlayH),
      // Placeholder: the ship is hardcoded until ship selection exists.
      player(db_in.ships.at("fighter_jet"), db_in.tuning.max_lives, player_tracker),
      run(player, db_in, ledger) {
    player.add_weapon(db.ships.at(player.id()).starting_weapon, db);
    open_stage_select(*this);
}

void confirm(PlayState& s) {
    switch (s.step) {
        case RunStep::StageSelect:
            stage_select_input(s, std::nullopt, /*enter=*/true, /*escape=*/false);
            break;
        case RunStep::Results:
        case RunStep::Ending:
            s.post->advance();
            sync_step(s);
            break;
        case RunStep::Shop:   // the shop reads its own keys; see update_shop
        case RunStep::Stage:
        case RunStep::Over:
            break;
    }
}

void stage_select_input(PlayState& s, std::optional<CursorMove> move, bool enter, bool escape) {
    if (s.step != RunStep::StageSelect || !s.select) return;

    if (s.dialog != Dialog::None) {
        if (enter) answer_dialog(s, true);
        else if (escape) answer_dialog(s, false);
        return;
    }

    if (escape) {
        s.dialog = Dialog::ConfirmExit;
        return;
    }
    if (move) move_cursor(*s.select, *move);
    if (enter) enter_selected_frame(s);
}

void update_shop(PlayState& s, const ShopKeys& keys) {
    if (s.step != RunStep::Shop || !s.shop) return;

    shop_input(s.shop_screen, *s.shop, s.run, keys);

    // The shop is finished once the player leaves, or after the Bought dialog closes.
    if (s.shop->finished()) {
        s.shop.reset();
        reset_shop_screen(s.shop_screen);
        s.post->advance();
        sync_step(s);
    }
}

void continue_prompt_input(PlayState& s, bool enter, bool escape) {
    if (s.step != RunStep::Stage || s.dialog != Dialog::ConfirmContinue) {
        return;
    }

    if (enter) {
        if (s.mode == SelectMode::Practice) {
            // Practice continues are free. No run continue is spent, so endings and the lock are unaffected.
            s.player.set_lives(s.db.tuning.max_lives);
            clear_bullets(s);
        } else {
            // Resume in place: lives back to max, screen cleared once, run marked as continued.
            const int lives = apply_continue(s.run.continues(), s.db.tuning.max_lives,
                                             s.player_tracker, s.enemy_tracker, s.patterns);
            s.player.set_lives(lives);
        }
        s.dialog = Dialog::None;
    } else if (escape) {
        s.dialog = Dialog::None;
        if (s.mode == SelectMode::Practice) {
            // Declining in Practice returns to stage select with full lives.
            abandon_stage(s);
            s.player.set_lives(s.db.tuning.max_lives);
            open_stage_select(s);
        } else {
            s.step = RunStep::Over;   // main returns to the title and discards the run
        }
    }
}

void update_stage(PlayState& s, const PlayerInput& input, double dt) {
    if (s.dialog == Dialog::ConfirmContinue) {
        return;
    }
    // Player: speed, movement, and firing.
    s.player.compute_current_speed(input.moving_diagonally, input.slow_mode);
    s.player.move(input.dx, input.dy, dt, 0.0, kPlayW, 0.0, kPlayH);

    // Homing bullets see enemy positions as they stand at the start of this frame.
    std::vector<Point> enemy_points;
    if (s.boss) {
        collect_enemy_points(s.boss_pool, enemy_points);
    } else if (!s.stage->wave_ended()) {
        collect_enemy_points(s.stage->enemies(), enemy_points);
    }
    BulletWorld player_world = make_world(s, &enemy_points, s.player_tracker);
    s.player.update_shooting(input.fire_held, player_world);

    if (s.boss) {
        update_boss(s, dt);
        return;
    }

    if (s.stage->wave_ended()) {
        advance_after_wave(s);
        return;
    }

    ConditionContext world;
    world.player_x = static_cast<float>(s.player.x());
    world.player_y = static_cast<float>(s.player.y());
    world.playfield_left = 0.0f;
    world.playfield_right = kPlayW;
    world.playfield_top = 0.0f;
    world.playfield_bottom = kPlayH;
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
            fprintf(stderr, "drop %s: owner dead\n", p.def->id.c_str());
            continue;
        }
        bool ok = s.patterns.start(*p.def, s.db, p.x, p.y, p.owner, p.rotation_deg);
        fprintf(stderr, "start %s ok=%d active=%zu failed=%zu\n",
                p.def->id.c_str(), ok, s.patterns.active_count(), s.patterns.failed_starts());
    }

    // Shots become enemy bullets, then all bullets move.
    BulletWorld enemy_world = make_world(s, nullptr, s.enemy_tracker);
    spawn_enemy_bullets(s.stage->shots(), s.db, s.enemy_tracker, enemy_world);
    s.player_tracker.update(dt, player_world);
    s.enemy_tracker.update(dt, enemy_world);

    // Player bullets can kill enemies. Remove the dead before patterns update,
    // so a pattern whose owner died this frame stops now.
    resolve_player_hits(s.player_tracker, enemies, dt);
    enemies.sweep_dead();

    s.patterns.update(s.enemy_tracker, enemy_world,
                      [&enemies](EnemyHandle h) { return enemies.alive(h); });
    resolve_enemy_hits(s.enemy_tracker, s.player, s.lives_lost_this_wave);
    handle_zero_lives(s);
}