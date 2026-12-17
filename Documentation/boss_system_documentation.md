# Boss System Documentation

This document covers the boss system as currently written: the JSON format, the loader, the runtime state machine, and the play-state integration. Items marked **unverified** depend on code that has not been checked against the source.

## 1. Overview

A boss is a state machine defined in one JSON file. Each state runs an ordered script, and transitions move the boss to another state when a condition holds. The boss body is an ordinary `Enemy`, created from an entry in `enemies.json`. It lives in its own `EnemyPool` (`boss_pool`), separate from the wave pool. If it were in the wave pool, `WaveRunner` would run its exit script and remove it when it left the screen.

```
Data/bosses/*.json -> load_boss / parse_boss -> BossDef -> ContentDatabase::bosses
                                                              |
waves end -> StartBoss -> start_boss -> boss_pool (body Enemy) + BossFsm
                                                              |
update_stage (boss active): BossFsm::tick -> script -> shots, pattern starts
                            -> transitions -> events -> screen clear, capture bonus
                            -> fight ends -> clear bonus + capture bonus -> shop
```

Gameplay code does not call raylib. The boss has no separate hitbox code. Player bullets collide with it through the same `resolve_player_hits` function used for wave enemies.

## 2. Files

| File | Contents |
|---|---|
| `Data/bosses/*.json` | Boss definitions |
| `Data/enemies.json` | Enemy bodies, including the boss body (`body_enemy`) |
| `src/data/boss_loader.h/.cpp` | `BossDef`, `StateDef`, `TransitionDef`, `load_boss`, `parse_boss` |
| `src/gameplay/boss.h/.cpp` | `BossFsm`, `BossFrame`, `BossEvent`, `SpellEndReason`, `start_boss` |
| `src/gameplay/enemy_script.h/.cpp` | `EnemyScriptRunner`, `build_runner`, `EndBehavior` (`Exit`, `Loop`, `Hold`) |
| `src/gameplay/enemy.h/.cpp` | `set_position`, `set_health`, `shot_for` |
| `src/gameplay/pattern_runtime.h/.cpp` | `cancel_owner` |
| `src/economy/currency.h/.cpp` | `Ledger`. `earn` adds to currency and score. |
| `src/run/play_state.h/.cpp` | `boss_pool`, `boss`, `pending_capture_bonus`, `ledger`, boss update, `pay_boss_rewards`, defeat path |

## 3. Boss File Format

Each file is one object. The `id` is used for lookup, not the filename.

```json
{
  "id": "placeholder_boss",
  "concept": "placeholder: swarm intelligence",
  "portrait": "textures/portraits/placeholder_boss.png",
  "body_enemy": "scout_drone",
  "start_x": 200,
  "start_y": 100,
  "max_health": 50,
  "clear_bonus": 500,
  "start_state": "plain_1",
  "states": [ ... ]
}
```

| Field | Type | Meaning |
|---|---|---|
| `id` | string | Unique name. Stages refer to it. |
| `concept` | string | Design note: the sci-fi concept for the boss. Not used at runtime. |
| `portrait` | string | Path to the portrait image. Not checked for existence. |
| `body_enemy` | string | Enemy id from `enemies.json`. Supplies the body's size, glyph, and color. |
| `start_x`, `start_y` | number | Where the body spawns, in logic units. |
| `max_health` | int | Health the boss starts with and the base for health fractions. Must be positive. |
| `clear_bonus` | int | Currency paid when the fight ends, whether by defeat or by a final-spell timeout. Must be 0 or more. |
| `start_state` | string | State id the fight begins in. |
| `states` | array | One or more states. |

Each state:

| Field | Type | Meaning |
|---|---|---|
| `id` | string | Unique within the boss. `"end"` is reserved. |
| `kind` | `"plain"` or `"spell"` | Plain states have no bonus. Spell states can earn a capture bonus. |
| `end_behavior` | `"loop"` or `"hold"` | What happens after the script's last step. |
| `script` | string | Comma-separated commands, the same syntax as enemy scripts. |
| `capture_bonus` | int | Required on spell states, not allowed on plain states. Must be 0 or more. |
| `transitions` | array | Checked in order. The first one that holds wins. |

Each transition:

| Field | Used with | Meaning |
|---|---|---|
| `when` | always | `"health"` or `"timer"` |
| `at_or_below` | `health` only | Boss health fraction, 0 to 1. Fires when health is at or below this. |
| `frames` | `timer` only | Frames since the state was entered. Must be positive. |
| `to` | always | Target state id, or `"end"` |

A health transition may not have `frames`, and a timer transition may not have `at_or_below`.

Every script in the placeholder boss sets its own speed with `set_speed`. A `move` step uses the current speed, which starts at zero, so a script without `set_speed` does not move the boss.

## 4. Loader

### 4.1 Functions

- `load_boss(path, db)`: opens the file and calls `parse_boss`. Use it when you have only a path.
- `parse_boss(node, db)`: builds a `BossDef` from an open `JsonNode`. `ContentDatabase` calls this from its boss loop.
- `parse_state(node, db)` and `parse_transition(node)`: read one state or transition. Unknown keys fail through `require_only`.
- `validate_script(script, end_behavior, node, db)`: parses the script and checks each command with `make_step`. For `loop` scripts it also runs `build_runner` to confirm a timed command exists.
- `validate_boss(boss, node)`: checks the whole structure (see 4.2).
- `check_reachable(boss, node)`: walks transitions from `start_state` and fails if a state can't be reached.
- `BossDef::state_index(id)`: returns the index of a state. Throws `std::out_of_range` if the id is missing. The runtime uses it after the loader has validated the ids.

### 4.2 Load-time rules

A boss fails to load if any of these hold:

- `max_health` is not positive, or `clear_bonus` is negative.
- `body_enemy` does not name an entry in `enemies.json`.
- There are no states.
- Two states share an id, or `"end"` is used as an id.
- `start_state` is not a state id.
- The last state is not a spell. A boss must finish on a spell.
- A transition targets a state that doesn't exist.
- A transition targets `"end"` from any state other than the last one.
- A state can't be reached from `start_state`.
- A spell is missing `capture_bonus`, or a plain state has one.
- `end_behavior` is not `loop` or `hold`.
- A script fails to parse, has an unknown command, or a loop script has no timed command.

Errors are `DataError` and name the file and key.

### 4.3 Load order

In `load_content_database`, bosses load after enemies, ships, and upgrades, and before waves and stages. Bosses refer to patterns, weapons, and enemies, so those must come first. Stages refer to bosses, so bosses must come before stages.

### 4.4 Not yet checked

- `portrait` paths are not checked for existence.
- `stage.boss` ids are checked only if `parse_stage` has been updated to look up `db.bosses`.

## 5. Runtime State Machine

### 5.1 Types

```cpp
enum class BossEventKind { StateEntered, SpellStarted, SpellEnded, Defeated, FightEnded };
enum class SpellEndReason { Health, Timer, Defeat };

struct BossEvent {
    BossEventKind kind;
    std::string state_id;
    bool captured = false;     // SpellEnded only
    int capture_bonus = 0;     // SpellEnded only
};

struct BossFrame {
    EnemyPool& enemies;        // the boss pool
    PatternRuntime& patterns;
    ConditionContext world;    // player position and playfield bounds
};
```

### 5.2 BossFsm

| Member | Purpose |
|---|---|
| `BossFsm(def, db, body)` | Starts in `start_state` and queues its entry events. `body` is the handle of the boss's `Enemy` in `boss_pool`. |
| `tick(frame, out_shots)` | Runs one frame. Shots requested by the script are appended to `out_shots`. Pattern requests are started directly through `frame.patterns`. |
| `note_bomb_used()`, `note_life_lost()` | Set flags that block capture for the current spell. |
| `drain_events()` | Returns and clears the queued events. |
| `finished()` | True after a transition to `"end"` or after defeat. |
| `defeated()` | True only when the body was destroyed. |
| `body()`, `current_state()` | Accessors. |

Internally, `enter_state(index)` resets the state frame counter and the bomb and life flags, rebuilds the script runner with `build_runner`, and queues `StateEntered` (and `SpellStarted` for spells). `first_match(fraction)` returns the first transition that holds. `transition` ends a spell if needed, cancels the old state's patterns, and either sets `finished` or enters the target. `end_spell(reason)` queues `SpellEnded` with capture info. `on_defeat` ends any active spell by defeat, cancels patterns, removes the body, and queues `Defeated`.

### 5.3 Per-frame order inside `tick`

1. If already finished, return.
2. Look up the body. If it is missing or its health is 0 or less, run `on_defeat` and return. Defeat overrides every state.
3. Compute `fraction = health / max_health`, clamped to 0 through 1.
4. If `state_frame_ > 0`, check transitions. A transition on the entry frame is skipped, so a single large hit can't chain through several states. If one matches, run `transition` and stop if the fight ended.
5. Build a `ConditionContext` from the world, body position, health fraction, and screen exit.
6. Copy the body's position into `actx_`, clear the request lists, and run the script.
7. Copy the script's position back to the body.
8. Turn each fire request into a `WeaponShot` through `body->shot_for`.
9. Start each pattern request with the body's handle as owner.
10. Increment `state_frame_`.

### 5.4 Capture rule

A spell is captured only when it ends by health (the threshold is reached), and no bomb was used and no life was lost during that state. A timer end never captures. Defeat never captures.

### 5.5 Transition targets

- A transition to a state id moves the boss to that state.
- A transition to `"end"` sets `finished` and queues `FightEnded`. The body stays alive in the FSM's view, but `play_state` treats this the same as defeat (see 8.2).

## 6. ActionContext and Script Use

`actx_` is a member of `BossFsm`, not created each frame. It is not reset on state entry, so values such as speed carry from one state into the next until a script sets them again. This is the decided behavior.

Scripts use the same commands as enemy scripts (`move`, `wait`, `set_speed`, `shoot`, `shoot_aimed`, `move_and_shoot`, `fire_pattern`, `fire_pattern_aimed`). Every state in the placeholder boss sets its own speed.

## 7. Supporting Changes

### 7.1 EnemyScriptRunner and EndBehavior

- `Exit`: after the last step, the runner moves past the end and `finished()` becomes true. `build_runner` appends the exit step, which moves the enemy off-screen.
- `Loop`: after the last step, the runner returns to the first step. Requires a timed command.
- `Hold`: after the last step, the runner stays on it and `finished()` never becomes true.

The placeholder boss uses `loop` for every state, so its scripts repeat until a transition fires.

### 7.2 Enemy additions

- `set_position(x, y)` writes `x_` and `y_`.
- `set_health(h)` writes `health_`.
- `shot_for(weapon_name, aim_deg)` returns a `WeaponShot` for one of the enemy's weapons. It throws `DataError` if the enemy doesn't have that weapon.

`start_boss` sets the body's health with `set_health(def.max_health)` after `from_spawn`. This is needed because `scout_drone`'s own `max_health` is 8, and the boss file's 50 would otherwise never be reached.

**Known mismatch:** `body->max_health()` still returns the enemy definition's value (8). Anything that reads the body's max, such as a health bar, will show the wrong number. Until `Enemy` gets a way to set its max from the boss, read `BossDef::max_health` instead.

### 7.3 PatternRuntime::cancel_owner

Removes every pattern instance whose owner equals the given handle. Bullets already fired remain on screen. Called on state change and on defeat, so a plain state's patterns don't keep firing into the next spell.

## 8. Play State Integration

### 8.1 start_boss

```cpp
std::unique_ptr<BossFsm> start_boss(const BossDef& def, const ContentDatabase& db,
                                    EnemyPool& boss_pool);
```

A free function in `boss.cpp`. It builds a `SpawnDef` from `def.body_enemy`, `def.start_x`, and `def.start_y`, with an empty script and `end_behavior` of `exit`. It calls `Enemy::from_spawn`, then `set_health(def.max_health)`, adds the body to `boss_pool`, and returns a `BossFsm` that owns the handle. The body's own script never runs, because `boss_pool` is never ticked by `update_enemies`.

`begin_boss` in `play_state.cpp` calls `current_boss_def(s)`, which looks up the boss through the stage variant's `boss_id`, and stores the result in `s.boss`.

### 8.2 update_stage

`update_stage` runs the player update first. Then:

- If `s.boss` is set, `update_boss` runs and `update_stage` returns. The wave path is skipped.
- Otherwise, if the wave has ended, `advance_after_wave` runs. On `StartBoss` it calls `begin_boss`. On `Complete` it calls `finish_stage`.
- Otherwise the wave tick runs as before.

`update_boss` does these, in order:

1. Build a `ConditionContext` with the player's position and the playfield bounds.
2. `s.boss->tick(frame, shots)`, then `spawn_enemy_bullets` for the returned shots.
3. Move player and enemy bullets.
4. `resolve_player_hits` against `boss_pool`, then `sweep_dead`.
5. Update patterns, with owner liveness checked against `boss_pool`.
6. If `resolve_enemy_hits` hit the player, call `note_life_lost` on the boss.
7. Drain events. On `SpellEnded`, clear all bullets and patterns. If captured, add the bonus to `pending_capture_bonus`.
8. If `s.boss->finished()`, which covers both defeat and a final-spell timeout:
   1. `pay_boss_rewards(s)` pays the clear bonus and any pending capture bonuses into `s.ledger`.
   2. Reset `s.boss` and `boss_pool`, and clear bullets.
   3. Call `stage->on_boss_defeated()`, then `next()`.
   4. On `Complete`, call `finish_stage`, which opens the post-stage flow and the shop.

The boss is not checked against `s.stage` methods during the fight. Calling `StageRunner::enemies()`, `shots()`, or `pattern_starts()` while no wave is running throws `StageRunner: no wave is running`. This was the cause of an earlier crash.

### 8.3 Payouts

Boss payouts happen in `pay_boss_rewards`, called from the finished branch of `update_boss`. This runs before the shop opens, so the player sees the new currency when the shop appears.

- `current_boss_def(s)` returns the `BossDef` for the current stage variant.
- `pay_boss_rewards(s)` calls `s.ledger.earn(clear_bonus)`, then `pay_capture_bonus(s.ledger, s.pending_capture_bonus)`.
- `pay_capture_bonus(Ledger&, int& pending)` adds `pending` through `earn` and resets it to 0, so a bonus cannot be paid twice.

The payout runs in both Run and Practice, so the Practice score display receives the bonus. `PlayState` owns the `Ledger` member (`s.ledger`).

A final-spell timeout takes the same branch as defeat, so it pays the clear bonus as well (see 9).

`Ledger::earn` adds the amount to both currency and score. Spending reduces currency only.

### 8.4 Drawing

The draw code must draw `boss_pool` while a boss is active. The crash fix also changed which pool `main.cpp` draws, so confirm that the boss body is visible during a fight (see TBA).

## 9. Decisions

Confirmed by the owner:

1. **A final-spell timeout ends the fight and pays the clear bonus**, the same as a defeat. The stage clears and `on_boss_defeated` runs. The body is removed.
2. **Spell end clears the screen.** All bullets and patterns are removed when a spell ends, whether by health or timer.
3. **`actx_` does not reset between states.**
4. **The boss start position is in the boss file** (`start_x`, `start_y`).
5. **The single state model stays.** No `phases` shorthand.
6. **Clear bonus and capture bonuses are paid right after the fight ends**, before the shop appears.

Implemented but not yet confirmed by the owner:

7. **Health thresholds are boss-wide fractions.** `at_or_below: 0.5` means half of `max_health`.
8. **Defeat overrides all states**, including a spell in progress, and ends that spell without capture.
9. **Transitions are skipped on the entry frame** of each state.

## 10. TBA

Work still to be done for the boss system:

1. **Tests** for the loader, transitions, the capture rule, `cancel_owner`, and the payout.
2. **Contact damage** from the boss body.
3. **Cutscenes**: write `event_name(BossEvent)`, and call `on_event` from `update_boss`.
4. **Bomb notifications**: wire `note_bomb_used` once bombs exist.
5. **Body max health**: `body->max_health()` reports 8 from `scout_drone`. Anything that reads it, such as a health bar, shows the wrong value (see 7.2).
6. **Stage `boss` id check** in `parse_stage`, against `db.bosses`.
7. **Drawing**: confirm `main.cpp` draws `boss_pool` during a fight.
8. **Portrait**: check the path and draw it in the boss UI.
