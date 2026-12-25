#include "boss.h"

#include <algorithm>
#include <utility>

#include "data/content_database.h"

//BossFsm: Boss finite state machine
BossFsm::BossFsm(const BossDef& def, const ContentDatabase& db, EnemyHandle body)
    : def_(def), db_(db), body_(body), current_(def.state_index(def.start_state)) {
    enter_state(current_);
}

void BossFsm::enter_state(std::size_t index) {
    current_ = index;
    state_frame_ = 0;
    bomb_used_ = false;
    life_lost_ = false;

    const StateDef& s = def_.states[current_];
    const EndBehavior end = (s.end_behavior == "loop") ? EndBehavior::Loop : EndBehavior::Hold;
    runner_.emplace(build_runner(EnemyScriptText(s.script, 0), db_, end));

    events_.push_back({BossEventKind::StateEntered, s.id});
    if (s.kind == BossStateKind::Spell)
        events_.push_back({BossEventKind::SpellStarted, s.id});
}

void BossFsm::tick(BossFrame& frame, std::vector<WeaponShot>& out_shots) {
    if (finished_) return;

    Enemy* body = frame.enemies.get(body_);
    if (!body || body->health() <= 0) {
        on_defeat(frame);
        return;
    }

    // Recorded before the state script moves the body, so the swept collision
    // test covers exactly this frame's motion.
    body->snapshot_position();

    const float fraction = std::clamp(
        static_cast<float>(body->health()) / static_cast<float>(def_.max_health), 0.0f, 1.0f);

    // Transitions are skipped on the frame a state is entered (state_frame_ == 0).
    // This stops one big bomb hit from chaining through several states.
    if (state_frame_ > 0) {
        if (const TransitionDef* t = first_match(fraction)) {
            transition(*t, frame);
            if (finished_) return;
        }
    }

    ConditionContext cond = frame.world;
    cond.x = body->x();
    cond.y = body->y();
    cond.health_fraction = fraction;
    cond.screen_exit = body->y() > frame.world.playfield_bottom;

    actx_.x = body->x();
    actx_.y = body->y();
    actx_.fire_requests.clear();
    actx_.pattern_requests.clear();

    runner_->tick(actx_, cond);
    body->set_position(actx_.x, actx_.y);

    for (const FireRequest& r : actx_.fire_requests)
        out_shots.push_back(body->shot_for(r.weapon, r.aim_deg));          // assumed signature

    for (const PatternRequest& p : actx_.pattern_requests)
        frame.patterns.start(*p.def, db_, actx_.x, actx_.y, body_, p.rotation_deg);

    ++state_frame_;
}

const TransitionDef* BossFsm::first_match(float fraction) const {
    for (const TransitionDef& t : def_.states[current_].transitions) {
        if (t.when == TransitionWhen::Health && fraction <= t.at_or_below) return &t;
        if (t.when == TransitionWhen::Timer && state_frame_ >= t.frames) return &t;
    }
    return nullptr;
}

void BossFsm::transition(const TransitionDef& t, BossFrame& frame) {
    const StateDef& from = def_.states[current_];

    if (from.kind == BossStateKind::Spell) {
        end_spell(t.when == TransitionWhen::Timer ? SpellEndReason::Timer
                                                  : SpellEndReason::Health);
    }

    // Stops the old state's patterns. Bullets already fired stay on screen.
    frame.patterns.cancel_owner(body_);

    if (t.to == kFightEnd) {
        finished_ = true;
        events_.push_back({BossEventKind::FightEnded, from.id});
        return;
    }
    enter_state(def_.state_index(t.to));
}

void BossFsm::end_spell(SpellEndReason reason) {
    const StateDef& s = def_.states[current_];
    const bool captured = reason == SpellEndReason::Health && !bomb_used_ && !life_lost_;
    events_.push_back({BossEventKind::SpellEnded, s.id, captured,
                       captured ? *s.capture_bonus : 0});
}

void BossFsm::on_defeat(BossFrame& frame) {
    if (def_.states[current_].kind == BossStateKind::Spell)
        end_spell(SpellEndReason::Defeat);   // defeat never captures

    frame.patterns.cancel_owner(body_);
    frame.enemies.remove(body_);
    events_.push_back({BossEventKind::Defeated, def_.states[current_].id});
    finished_ = true;
    defeated_ = true;
}

std::vector<BossEvent> BossFsm::drain_events() {
    return std::exchange(events_, {});
}
//Starts a boss fight
std::unique_ptr<BossFsm> start_boss(const BossDef& def, const ContentDatabase& db,
                                    EnemyPool& boss_pool) {
    // The body's own script is unused. BossFsm drives it through the state
    // script, and update_enemies never ticks boss_pool, so the body's exit
    // step never runs.
    SpawnDef spawn;
    spawn.enemy = def.body_enemy;
    spawn.start_frame = 0;
    spawn.x = def.start_x;
    spawn.y = def.start_y;
    spawn.script = "";
    spawn.end_behavior = "exit";
    Enemy body = Enemy::from_spawn(spawn, db, 0);
    body.set_health(def.max_health);
    EnemyHandle handle = boss_pool.spawn(std::move(body));
    return std::make_unique<BossFsm>(def, db, handle);
}