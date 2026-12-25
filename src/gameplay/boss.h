#pragma once

#include <optional>
#include <string>
#include <vector>
#include <memory>
#include "data/boss_loader.h"
#include "gameplay/behavior.h"        // ActionContext, ConditionContext, FireRequest, PatternRequest
#include "gameplay/enemy.h"           // Enemy, EnemyPool, EnemyHandle, WeaponShot
#include "gameplay/enemy_script.h"    // EnemyScriptRunner
#include "gameplay/pattern_runtime.h"

struct ContentDatabase;

enum class BossEventKind { StateEntered, SpellStarted, SpellEnded, Defeated, FightEnded };
enum class SpellEndReason { Health, Timer, Defeat };

struct BossEvent {
    BossEventKind kind;
    std::string state_id;
    bool captured = false;     // SpellEnded only
    int capture_bonus = 0;     // SpellEnded only, set when captured
};

// Everything the boss needs from the play state for one frame.
struct BossFrame {
    EnemyPool& enemies;        // the boss pool, not the wave pool
    PatternRuntime& patterns;
    ConditionContext world;    // player_x, player_y, playfield_bottom set by the caller
};

class BossFsm {
public:
    BossFsm(const BossDef& def, const ContentDatabase& db, EnemyHandle body);

    // Runs one frame. Shots the boss requests are appended to out_shots.
    void tick(BossFrame& frame, std::vector<WeaponShot>& out_shots);

    // Called by player-side code when a bomb is used or a life is lost.
    void note_bomb_used() { bomb_used_ = true; }
    void note_life_lost() { life_lost_ = true; }

    std::vector<BossEvent> drain_events();

    bool finished() const { return finished_; }
    bool defeated() const { return defeated_; }
    EnemyHandle body() const { return body_; }
    const std::string& current_state() const { return def_.states[current_].id; }

private:
    void enter_state(std::size_t index);
    const TransitionDef* first_match(float health_fraction) const;
    void transition(const TransitionDef& t, BossFrame& frame);
    void end_spell(SpellEndReason reason);
    void on_defeat(BossFrame& frame);

    const BossDef& def_;
    const ContentDatabase& db_;
    EnemyHandle body_;

    std::size_t current_ = 0;
    int state_frame_ = 0;          // frames since the current state was entered
    bool bomb_used_ = false;
    bool life_lost_ = false;
    bool finished_ = false;
    bool defeated_ = false;

    std::optional<EnemyScriptRunner> runner_;  // move-only, rebuilt on each state entry
    ActionContext actx_{};         // persists across frames, so set_speed carries over
    std::vector<BossEvent> events_;
};

// Spawns the body into boss_pool at the boss file's start position and
// returns a fight ready to tick. Not called from play_state yet.
std::unique_ptr<BossFsm> start_boss(const BossDef& def, const ContentDatabase& db,
                                    EnemyPool& boss_pool);