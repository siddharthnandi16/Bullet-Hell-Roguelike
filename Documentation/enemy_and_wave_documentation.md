# Enemy and Wave Documentation

This document covers the runtime enemy system, the enemy pool and handles, the wave runner, the script command registry, enemy bullets, enemy patterns, and the per-frame gameplay update. It is written for a programmer who will add content or extend the code.

## 1. Overview

A wave is a timed list of spawns defined in JSON. At runtime, a `WaveRunner` creates enemies when their `start_frame` is reached, stores them in an `EnemyPool`, runs each enemy's script every frame, and collects the shots and patterns the scripts request. Shots become enemy bullets in a separate tracker. Patterns emit bullets over time for as long as their owner enemy is alive.

```
Data/waves/*.json -> WaveDef -> WaveRunner -> EnemyPool -> Enemy (x N) -> EnemyScriptRunner -> ScriptStep (x M)
                                    |                              |
                                    |                              +-> WeaponShot list -> spawn_enemy_bullets -> enemy_tracker
                                    |                              +-> PatternStart list -> PatternRuntime.start(owner: EnemyHandle)
                                    +-> enemy_render: draw_enemies(pool)
```

Frames run at 60 per second. Every duration in the data is in frames unless the field name says otherwise. Positions and speeds are in logic units (the playfield is 384 x 448 units).

## 2. Files

| File | Contents |
|---|---|
| `data/content_database.h` | Data structs: `WaveDef`, `SpawnDef`, `EnemyDef`, `WeaponDef`, `WeaponLevel`, `BulletTypeDef`, `PatternDef`, `ContentDatabase` |
| `behavior.h/.cpp` | Shared layer: `ConditionContext`, `ActionContext`, `FireRequest`, `PatternRequest`, `ScriptStep`, the command parser, the command registry, `make_step`, `make_exit_step` |
| `enemy_script.h/.cpp` | `EnemyScriptText` (splits script text), `EndBehavior`, `EnemyScriptRunner`, `build_runner` |
| `enemy.h/.cpp` | `EnemyHandle`, `WeaponShot`, `PatternStart`, `Enemy`, `EnemyPool`, `update_enemies` |
| `wave_runner.h/.cpp` | `WaveCursor`, `spawn_due_enemies`, `all_spawns_made`, `WaveRunner` |
| `enemy_fire.h/.cpp` | `spawn_enemy_bullets`: turns `WeaponShot`s into bullets |
| `gameplay/patterns.h/.cpp` | `Primitive` shapes, parameter resolution |
| `gameplay/pattern_runtime.h/.cpp` | `PatternRuntime`, `PatternInstance`: emits a pattern's bullets each frame for its owner |
| `enemy_render.h/.cpp` | `draw_enemies`, `unload_enemy_textures`: read-only drawing of enemy glyphs |
| `play_state.h/.cpp` | `PlayerInput`, `PlayState`, `update_playing`: the per-frame gameplay order |

Gameplay code does not call raylib. Rendering reads the enemies and bullets, and never changes them.

**Include note:** `gameplay/player.h` must be included by any render header that names `Player`, such as `render/player_render.h`. Headers should include what they use.

## 3. Data Format

Each wave is a JSON file in `Data/waves/`. The key `id` is what the database uses for lookup, not the filename.

```json
{
  "id": "placeholder",
  "difficulty": 1,
  "base_payout": 100,
  "par_seconds": 30.0,
  "timeout_frames": 3600,
  "tags": [],
  "spawns": [
    {
      "enemy": "scout_drone",
      "start_frame": 60,
      "x": 200,
      "y": 100,
      "script": "set_speed(4), move_and_shoot(left, basic_blaster, 2), wait(1), move_and_shoot(right, basic_blaster, 2), wait(0.5), shoot(basic_blaster), fire_pattern(ring_burst)",
      "end_behavior": "exit"
    }
  ]
}
```

- `enemy` must match an `id` in `Data/enemies.json`.
- `spawns` must be sorted by `start_frame`. The spawner stops at the first spawn that is not yet due.
- `script` is a comma-separated list of commands. An empty string means the enemy does nothing, and with `"exit"` it leaves the screen straight away.
- `end_behavior` is `"exit"` (default) or `"loop"`. It is set per spawn, not per enemy definition, so one enemy template can be used both ways.
- The `script` key is read as a string. Earlier versions kept the surrounding quotes, which made every command unknown.

## 4. Scripts

### 4.1 EnemyScriptText

Stores one enemy's script text and splits it into commands.

```cpp
EnemyScriptText text("set_speed(4), shoot(blaster)", owner_index);
const auto& cmds = text.commands();   // {"set_speed(4)", "shoot(blaster)"}
```

- Commas inside parentheses do not split commands.
- Whitespace around each command is trimmed.
- An empty or whitespace-only source gives zero commands, which is valid.
- An empty command (`"a,,b"` or a trailing comma) throws `std::invalid_argument`.
- Unmatched parentheses throw `std::invalid_argument`.
- `owner_index` identifies the enemy in error messages.

This class only splits text. Command names are checked later, in `make_step`.

### 4.2 Command parsing and the registry

Lives in `behavior.cpp`, declared in `behavior.h`.

- `parse_command(text, owner_index)` splits `name(a, b)` into a `Command`. It throws `DataError` for a missing `)`, an empty argument, or a missing name.
- `command_registry()` returns the table of valid commands. Each `CommandSpec` has a name, a minimum and maximum argument count, and a builder function.
- `make_step(text, owner_index, db)` parses the command, checks the name and argument count, and calls the builder. The builder validates arguments against the database and returns a `ScriptStep`. It throws `DataError` for an unknown command, a wrong argument count, or a bad value.

**Adding a command:** add one row to `command_registry()`, one `ScriptStep` subclass, and one builder function, all in `behavior.cpp`.

**Known issue:** `Command` still stores `owner_index` as a plain index, and `make_step` bakes it into error messages at parse time. This is the next item to change (see section 15).

### 4.3 Command reference

Speeds are in logic units per second. Durations are in seconds and are converted to frames (rounded, minimum 1). Angles use 0 = right, 90 = down. Cardinal words are `up`, `down`, `left`, and `right`.

| Command | Arguments | Behavior | Finishes |
|---|---|---|---|
| `set_speed(v)` | `v` > 0, units per second | Sets the speed used by later `move` steps and by the exit step. | Immediately |
| `move(dir, t)` | `dir` cardinal or angle; `t` > 0, seconds | Moves along `dir` at the current speed for `t` seconds. | After `t` seconds |
| `wait(t)` | `t` > 0, seconds | Does nothing. | After `t` seconds |
| `shoot(weapon)` | weapon name | One shot straight down. | Immediately |
| `shoot_aimed(weapon)` | weapon name | One shot toward the player's position at the moment the step runs. | Immediately |
| `move_and_shoot(dir, weapon, t)` | `dir`; weapon name; `t` > 0, seconds | Moves along `dir` for `t` seconds and fires straight down every `fire_interval_frames` frames, starting on the first frame. | After `t` seconds |
| `fire_pattern(pattern)` | pattern name | Starts the named pattern at the enemy's current position, owned by this enemy, unrotated. | Immediately |
| `fire_pattern_aimed(pattern)` | pattern name | Starts the named pattern at the enemy's current position, rotated so its 0-degree axis points at the player. | Immediately |

Load-time checks:

- The weapon must exist in `db.weapons`.
- The pattern must exist in `db.patterns`.
- `move_and_shoot` requires the weapon's `fire_interval_frames` to be greater than zero. Otherwise the modulo in the step would divide by zero.
- A value that is not a number, or that is zero or negative where it must be positive, is rejected.

`move` and `move_and_shoot` use the speed set by `set_speed`. A script that moves without setting a speed does not move, because the speed starts at zero.

`shoot`, `shoot_aimed`, and `fire_pattern` report `takes_time() == false`. They do not count as timed steps when checking loop scripts.

**`fire_pattern` details:**

- The step only records a `PatternRequest` in `ActionContext`. It does not spawn anything.
- `Enemy::tick` converts each request into a `PatternStart`, attaching the enemy's position and handle at that moment.
- The pattern runs for its own duration while its owner is alive. If the owner dies first, the pattern stops, but bullets it already fired stay on screen.
- A script can fire the same pattern more than once. Each request starts a separate instance.

**`fire_pattern_aimed` details:**

- The step computes the angle from the enemy to the player at the moment it runs, using `ConditionContext::player_x` and `player_y`, and stores it as the request's `rotation_deg`.
- The whole pattern is rotated by that angle. Its layer origins, spawn offsets, and bullet velocities all turn together, including nested patterns.
- The rotation is fixed when the pattern starts. The pattern does not track the player after that.
- Patterns are authored in their own frame with 0 = right. An aimed pattern therefore only points at the player if its bullets are authored to fire along 0 degrees. A pattern that fires down (the default `fire_deg` of 90) fires 90 degrees away from the player.
- To make a pattern aimable, set its layer overrides so the bullets fire along 0 degrees and the geometry lies across that direction. For example, a vertical wall uses `"angle_deg": 90, "fire_deg": 0`. Use it with `fire_pattern_aimed` only. With `fire_pattern`, the same pattern fires right.

### 4.4 Steps and the runner

`ScriptStep` is the interface for one command:

```cpp
class ScriptStep {
public:
    virtual void apply(ActionContext& actx, const ConditionContext& cond) = 0;
    virtual bool finished(const ActionContext& actx, const ConditionContext& cond) const = 0;
    virtual bool takes_time() const { return true; }
};
```

- `apply` runs once per frame while the step is active. It changes `ActionContext` and never spawns anything.
- `finished` returns true when the runner should move to the next step.
- `takes_time` returns false for steps that finish on their first frame.

`EnemyScriptRunner` runs the steps in order. It sets `frame_in_action` on the condition context to the number of frames the current step has been running, then calls `apply`, then checks `finished`.

```cpp
EnemyScriptRunner runner = build_runner(EnemyScriptText(script_text, index), db, end);
runner.tick(actx, cond);     // once per frame
if (runner.finished()) { }   // true once the last step finishes (Exit only)
```

- `tick` does nothing once the script has finished.
- With `EndBehavior::Loop`, the runner wraps back to the first step after the last one, so `finished()` never becomes true.
- The runner is move-only because it owns `unique_ptr`s.

### 4.5 End behavior

`build_runner(text, db, end)` checks `end`:

- **Exit:** `make_exit_step()` is appended after the script's commands. `ExitStep` moves the enemy straight down at its current speed, or at 4 units per second if `set_speed` was never called. It finishes when `cond.screen_exit` is true. The enemy then despawns on that frame.
- **Loop:** no exit step is added. The script must contain at least one timed command (`move`, `move_and_shoot`, or `wait`). A loop with no timed command would repeat without moving, so it is rejected at load with `DataError`.

`screen_exit` is set by `Enemy::tick` as `y > world.playfield_bottom`. `update_playing` sets `playfield_bottom` to `kPlayH`.

**Timing note:** `screen_exit` is computed from the position before the script runs. On the frame the enemy crosses the edge, the exit step still moves it once, and it is removed on the next frame. This is harmless off screen. If the check should use the new position, recompute `screen_exit` after the script runs.

**Limit:** `ExitStep` checks only y. An enemy that leaves through the side is not removed by it.

## 5. Contexts

Defined in `behavior.h`.

### ConditionContext

Facts a condition can read this frame.

| Field | Meaning |
|---|---|
| `frame_in_action` | Frames since the current step began. Set by the runner. |
| `lifetime_frames` | Frames since the owner was created. |
| `x`, `y` | Owner's position. Set by `Enemy::tick`. |
| `wall_hit`, `player_hit`, `bullet_collided` | Event flags. Set by the caller. Not yet used by any command. |
| `screen_exit` | Set by `Enemy::tick` from `playfield_bottom`. Used by the exit step. |
| `playfield_bottom` | Y value past which an enemy is off screen. Set by `update_playing` to `kPlayH`. |
| `player_x`, `player_y` | Player position. Set by `update_playing`. Used by `shoot_aimed`. |
| `health_fraction` | Health from 0 to 1. Set by `Enemy::tick`. |

### ActionContext

What a step may read and change. Steps record requests here.

| Field | Meaning |
|---|---|
| `x`, `y`, `vx`, `vy` | Owner's position and velocity. |
| `speed` | Speed in units per frame, set by `set_speed` (units per second divided by 60). |
| `type_name`, `sprite` | Reserved for later use. |
| `fire_requests` | `std::vector<FireRequest>`: shots requested this frame. |
| `pattern_requests` | `std::vector<PatternRequest>`: patterns requested this frame. |
| `despawn_requested` | Set to remove the owner. |

### FireRequest

```cpp
struct FireRequest {
    std::string weapon;
    float aim_deg = 90.0f;   // 0 = right, 90 = down
};
```

The aim direction is carried with each request, so one enemy can fire straight down and at the player in the same frame.

### PatternRequest

```cpp
struct PatternRequest {
    const PatternDef* def = nullptr;   // owned by ContentDatabase
};
```

Recorded by `fire_pattern`. It names the pattern only. The enemy attaches its position and handle when it collects the request.

## 6. Enemies

### 6.1 EnemyHandle

```cpp
struct EnemyHandle {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;   // 0 is never a live generation
    bool valid() const;
};
```

A stable reference to one enemy. The `EnemyPool` gives each live enemy a slot and a generation. When an enemy is removed, its slot's generation goes up, so an old handle no longer matches anything. A handle to a removed enemy reports `alive() == false` and `get()` returns null. It never refers to whatever enemy later reuses the slot.

Handles are compared with `==` and `!=`. Store handles, not pointers or indices, when something must refer to an enemy across frames. Pattern owners and hit mapping both use handles.

### 6.2 Construction

```cpp
Enemy enemy = Enemy::from_spawn(spawn, db, owner_index);
```

`from_spawn` looks up the enemy definition, converts `spawn.end_behavior` to an `EndBehavior`, builds the script runner, and creates the enemy at the spawn's `x` and `y`. The enemy has no handle yet. The pool assigns one when the enemy is added (section 7).

- Unknown enemy id: `DataError`.
- `end_behavior` other than `"exit"` or `"loop"`: `DataError`.
- The constructor checks `max_health`, the palette color, each weapon name, and `starting_level`, and throws `DataError` on any problem.

The owner index is unique per enemy in a wave, so script errors can be traced.

Enemies are move-only. Each enemy holds pointers into `ContentDatabase`, so the database must outlive every enemy. `EnemyPool` moves enemies when it removes one, so `EnemyScriptRunner` and `ActionContext` must be move-assignable.

### 6.3 Per-frame update

```cpp
std::vector<WeaponShot> shots;
std::vector<PatternStart> patterns;
enemy.tick(world, shots, patterns);
```

`tick` does the following, in order:

1. Returns immediately if the enemy is dead or already marked for despawn.
2. Copies `world` and fills in the enemy's position, `screen_exit`, and health fraction.
3. Copies its position into `ActionContext`, runs the script, and copies the position back.
4. Converts each `FireRequest` into a `WeaponShot` at the enemy's position, using the request's `aim_deg`. Clears the fire requests.
5. Converts each `PatternRequest` into a `PatternStart` with the enemy's position and handle. Clears the pattern requests.
6. Marks the enemy for despawn if the script asked for it or has finished.

Enemies fire and start patterns only when a script requests it. Nothing fires on a timer inside `Enemy`.

### 6.4 Damage and despawn

```cpp
bool destroyed = enemy.take_damage(amount, from_bomb);
enemy.request_despawn();
```

- `take_damage` returns true if this hit killed the enemy. Bomb damage is ignored when `bomb_immune` is set.
- `request_despawn` marks the enemy for removal. The pool removes it on the next sweep.

### 6.5 Queries

`handle()`, `alive()`, `wants_despawn()`, `required_to_clear()`, `contact_damage()`, `bomb_immune()`, `id()`, `tags()`, `glyph()`, `color()`, `x()`, `y()`, `width()`, `height()`, `health()`, `max_health()`, `texture_path()`.

`handle()` returns the handle the pool assigned. It is valid only after the enemy has been added to a pool.

`contact_damage()` is not applied automatically. The caller applies it on player collision.

### 6.6 WeaponShot and PatternStart

```cpp
struct WeaponShot {
    const WeaponDef* weapon;
    const WeaponLevel* level;
    float x;
    float y;
    float aim_deg;   // 0 = right, 90 = down
};

struct PatternStart {
    const PatternDef* def;
    float x;
    float y;
    EnemyHandle owner;
    float rotation_deg;
};
```

A `WeaponShot` is a request to create bullets. `enemy_fire.cpp` turns it into bullets using the weapon's bullet type and level.

A `PatternStart` is a request to start a pattern at a position for an owner, turned by `rotation_deg`. The caller passes it to `PatternRuntime::start`.

## 7. EnemyPool

```cpp
class EnemyPool {
public:
    EnemyHandle spawn(Enemy enemy);

    bool alive(EnemyHandle h) const;
    Enemy* get(EnemyHandle h);
    const Enemy* get(EnemyHandle h) const;
    void remove(EnemyHandle h);
    void sweep_dead();

    EnemyHandle handle_at(std::size_t dense_index) const;

    std::size_t size() const;
    bool empty() const;
    begin(), end();   // const and non-const
};
```

The pool owns every live enemy. Enemies are stored densely, so iterating with a range-for is a plain loop over the vector.

| Member | Behavior |
|---|---|
| `spawn(enemy)` | Stores the enemy, assigns its handle, and returns the handle. Reuses a free slot when one exists. |
| `alive(h)` | True if the handle's generation matches its slot's current generation. |
| `get(h)` | Returns the enemy, or null if the handle is stale. |
| `remove(h)` | Removes the enemy if the handle is live. |
| `sweep_dead()` | Removes every enemy that is dead or has asked to despawn. |
| `handle_at(i)` | Handle of the enemy at dense position `i`. Used to map a hit index back to an enemy. |

**Removal:** the removed slot's generation goes up and the slot goes on the free list. The last enemy in the dense vector moves into the gap, and its slot still maps to the right place, so every other handle stays valid.

**Index caution:** dense positions change when an enemy is removed. Do not store `handle_at` results or dense indices across a removal. Store handles.

### 7.1 Updating enemies

```cpp
void update_enemies(EnemyPool& enemies,
                    const ConditionContext& world,
                    std::vector<WeaponShot>& out_shots,
                    std::vector<PatternStart>& out_patterns);
```

Defined in `enemy.cpp`. Calls `tick` on every enemy, appends shots to `out_shots` and pattern starts to `out_patterns`, then calls `sweep_dead`. Both outputs are appended to, so clear them first if you want only this frame's output.

This function does not check screen bounds or player collision. The caller sets `world` fields such as `player_x` and `player_y`.

## 8. Waves

### 8.1 Spawning

```cpp
struct WaveCursor {
    std::size_t next_spawn = 0;
    std::size_t next_owner_index = 0;
};

void spawn_due_enemies(const WaveDef& wave, int frame, const ContentDatabase& db,
                       WaveCursor& cursor, EnemyPool& enemies);

bool all_spawns_made(const WaveDef& wave, const WaveCursor& cursor);
```

`spawn_due_enemies` creates every enemy whose `start_frame <= frame`, adds it to the pool, and advances the cursor. `frame` counts from the wave's start.

### 8.2 WaveRunner

```cpp
WaveRunner runner(db.waves.at("placeholder"), db);

// each frame
ConditionContext world;   // player_x, player_y, playfield_bottom are set by update_playing
runner.tick(world);
```

| Member | Behavior |
|---|---|
| `tick(world)` | Clears last frame's shots and pattern starts, spawns due enemies, updates enemies and sweeps the dead, advances the frame counter. |
| `finished()` | True when the timeout is reached, or when all spawns are made and no enemies remain. |
| `enemies()` | The `EnemyPool`, for collision, rendering, and owner checks. Both const and non-const versions. |
| `shots()` | This frame's shots. Valid until the next `tick`. |
| `pattern_starts()` | This frame's pattern starts. Valid until the next `tick`. |
| `wave_frame()` | Frames elapsed. |

**Lifetime:** `WaveRunner` stores references to the wave and database. Both must outlive it. `db.waves.at(id)` satisfies this. A local copy does not.

**Debug print:** the shot-count `fprintf` in `WaveRunner::tick` is commented out.

## 9. Enemy Bullets

```cpp
void spawn_enemy_bullets(const std::vector<WeaponShot>& shots,
                         const ContentDatabase& db,
                         BulletTracker& enemy_tracker);
```

Defined in `enemy_fire.cpp`. For each shot:

- The bullet type is `db.bullet_types.at(weapon->bullet_type)`.
- The bullet count and spread come from the shot's `WeaponLevel`. Bullets are spread evenly across `angle_deg`, centred on `aim_deg`. A single bullet fires along `aim_deg`.
- Each bullet starts at the shot's position. There is no muzzle offset, because `WeaponShot` does not carry the enemy's height.
- `vx` and `vy` are the bullet type's `base_speed` along the bullet's angle.
- A full tracker counts a failed spawn and does not overwrite a live bullet.

The player's bullets are created by `Player::fire` in the same way, but on the player's tracker.

### 9.1 Enemy hits on the player

`resolve_enemy_hits` in `play_state.cpp` checks the enemy tracker against the player's hit circle. Any hit costs the player one life for that frame, even if several bullets hit. It removes the bullets that hit. It prints a debug line when a life is lost.

## 10. Enemy Patterns

A pattern is a shape emitted over time. An enemy starts one with `fire_pattern`, and the pattern is owned by that enemy. Patterns use a `PatternRuntime`, which keeps up to a fixed number of instances.

```cpp
class PatternRuntime {
public:
    explicit PatternRuntime(std::size_t max_instances);

    bool start(const PatternDef& def, const ContentDatabase& db,
               double x, double y, EnemyHandle owner);

    void update(BulletTracker& tracker,
                const std::function<bool(EnemyHandle)>& owner_alive);

    std::size_t active_count() const;
    std::size_t failed_starts() const;
};
```

- `start` creates an instance at `(x, y)` plus the pattern's origin, turned by `rotation_deg` (default 0). It returns false when the instance cap is full, and counts the failure.
- Each instance stores the rotation as a cosine and sine pair. Layer origins, spawn offsets, and bullet velocities are rotated by that pair before bullets are created.
- `update` runs once per frame. For each instance, if its owner is no longer alive or its duration has passed, the instance is removed. Bullets it already fired stay on screen. Otherwise its spawns for this frame go to the tracker.
- The owner check is a callback, so `PatternRuntime` does not depend on the pool. `play_state.cpp` passes `[&enemies](EnemyHandle h) { return enemies.alive(h); }`.

### 10.1 From script to bullets

1. A script runs `fire_pattern(name)`. The step records a `PatternRequest`.
2. `Enemy::tick` turns the request into a `PatternStart` with the enemy's position and handle.
3. `WaveRunner::tick` collects the starts for the frame. `pattern_starts()` returns them.
4. `update_playing` skips any start whose owner is no longer alive, and calls `PatternRuntime::start` for the rest. This happens before the pattern update, so the first bullets appear on the frame the pattern was requested.
5. `PatternRuntime::update` emits each active pattern's bullets for the frame.

### 10.2 Known gaps

- No load-time check for pattern cycles. A pattern that references itself would recurse forever in `build_node`.
- Patterns stay where they started. They do not follow their enemy.

## 11. Rendering

```cpp
void draw_enemies(const EnemyPool& enemies, const Layout& layout);
void unload_enemy_textures();
```

Defined in `enemy_render.cpp`. Draws every living enemy's glyph. The glyph is baked once into a render texture, keyed by its rows and color, and cached. Each frame draws the cached texture, scaled to the enemy's width and height.

`draw_enemies` never changes enemies. Call `unload_enemy_textures` once at shutdown.

**Known cost:** each call builds a cache key by copying the glyph rows, once per enemy per frame. Cache the key on the enemy if this becomes a problem.

## 12. Per-Frame Order

`update_playing` in `play_state.cpp` runs this order each frame:

1. Player: compute speed, move, update shooting.
2. Build `ConditionContext` with the player's position and `playfield_bottom`.
3. `wave.tick(world)`: spawn, update enemies, record shots and pattern starts, sweep dead enemies.
4. Start each pattern whose owner is still alive.
5. `spawn_enemy_bullets(wave.shots(), ...)`: shots become enemy bullets.
6. Move player bullets and enemy bullets.
7. Resolve player bullets against enemies, then sweep dead enemies.
8. Update patterns. A pattern whose owner is gone is removed here.
9. Resolve enemy bullets against the player.

Step 7 comes before step 8 so that a pattern whose enemy dies this frame stops on this frame, not the next.

Not yet in the order: contact damage, bombs, and the wave-finished handling.

`main.cpp` calls `update_playing` once per frame while in the playing screen. It reads the keyboard into a `PlayerInput` and does nothing else with gameplay state.

## 13. PlayState

```cpp
struct PlayState {
    PlayState(const ContentDatabase& db, const std::string& wave_id);

    const ContentDatabase& db;
    BulletTracker player_tracker;
    BulletTracker enemy_tracker;
    PatternRuntime patterns{100};   // placeholder cap; move to tuning.json later
    Player player;
    WaveRunner wave;
};
```

Owns everything one run needs. Members are declared in construction order. The constructor initializes `db`, `player_tracker`, `enemy_tracker`, `player`, and `wave` in that order. `patterns` uses its default initializer, because `PatternRuntime` has no default constructor and the default initializer supplies the cap. `player_tracker` must come before `player`, because `Player` holds a reference to the tracker it fires into.

The constructor selects the ship (`"fighter_jet"`, a placeholder until ship selection exists), gives the player the ship's starting weapon, and starts the wave.

`main.cpp` holds a `std::optional<PlayState>`. It is created when the title screen starts a run, so each run starts from fresh state.

## 14. Errors

| Source | Type | When |
|---|---|---|
| `Enemy::from_spawn` | `DataError` | Unknown enemy id, bad `end_behavior` |
| `Enemy` constructor | `DataError` | Non-positive `max_health`, unknown palette color, unknown weapon, bad `starting_level` |
| `Enemy::shot_for` | `DataError` | Script fires a weapon the enemy does not have |
| `build_runner` | `DataError` | Loop script with no timed command |
| `make_step` and builders | `DataError` | Unknown command, wrong argument count, unknown weapon, unknown pattern, bad number, zero fire interval |
| `EnemyScriptText` | `std::invalid_argument` | Empty command, unmatched parentheses |
| `PatternRuntime::start` | returns false | Instance cap reached. Counted in `failed_starts()`. |

The loader should catch `std::invalid_argument` from `EnemyScriptText` and rethrow it as `DataError` with the file name. Errors from `make_step` already use `DataError` and include the enemy index and script text.

## 15. Open Items

- **Owner index in `Command`:** `Command` and `make_step` still carry the enemy's index. Errors name the index and script text at parse time, so a script shared by several enemies would name the wrong one. The planned change is to pass the owning `EnemyHandle` through `ActionContext` at apply time and keep only the script text in `Command`.
- **Pattern cycle check:** a pattern that references itself would recurse forever in `build_node`. The load-time check is not written.
- **Pattern origin:** patterns stay fixed where they started, not with their enemy. Confirm this is wanted.
- **Contact damage:** `contact_damage()` exists but nothing applies it.
- **Side exit:** `ExitStep` checks only y. Enemies leaving sideways are not removed.
- **Exit timing:** `screen_exit` uses the position from before the script runs, so an enemy is removed one frame late.
- **Muzzle offset for enemy shots:** needs the enemy's height in `WeaponShot`.
- **Aimed spread:** `shoot_aimed` fires along the player's position for one bullet per level's `bullet_count`, spread around that aim. Confirm this is wanted.
- **Loader validation:** spawns sorted by `start_frame`, and parse errors converted to `DataError` with the file name.
- **Wave finished:** `main.cpp` does nothing when `wave.finished()` is true. Next-wave logic is not written.
- **Hitbox:** enemy collision uses a circle of radius half the enemy's width. This is an assumption.
- **Debug output:** `resolve_enemy_hits` prints a line each time the player loses a life. Remove it before release.
- **Bosses:** not yet written. `transition_target` is still absent from `ActionContext`.

## 16. Change Log

- Command registry added in `behavior.cpp`. `make_step` is no longer a stub. The commands are `set_speed`, `move`, `wait`, `shoot`, `shoot_aimed`, `move_and_shoot`, and `fire_pattern`.
- `set_speed` takes units per second.
- `move_and_shoot` fires on the weapon's `fire_interval_frames`.
- `shoot`, `shoot_aimed`, and `fire_pattern` finish immediately and are not timed steps.
- Angles use 0 = right, 90 = down. `parse_direction` was changed to match.
- `end_behavior` (`"exit"` or `"loop"`) added to spawns, with `ExitStep` and loop validation.
- `ConditionContext` gained `playfield_bottom`, `player_x`, and `player_y`.
- `FireRequest` replaces the plain weapon-name list, and `WeaponShot` gained `aim_deg`.
- `PatternRequest` added. `ActionContext` gained `pattern_requests`.
- `PatternStart` added. `Enemy::tick` and `update_enemies` take an output vector for pattern starts. `WaveRunner` exposes them through `pattern_starts()`.
- `fire_pattern_aimed` added. `PatternRequest` and `PatternStart` carry `rotation_deg`. `PatternRuntime::start` takes an optional rotation, and each instance rotates its layers, spawn offsets, and velocities.
- `update_enemies` is defined in `enemy.cpp`, not a separate file.
- Enemy bullets added in `enemy_fire.cpp`, with a separate `enemy_tracker`.
- `PlayState` and `update_playing` added. `main.cpp` no longer runs gameplay directly.
- Spawn key `script` is read as a string. The earlier `script_json` name is no longer used.
- `EnemyHandle` and `EnemyPool` added in `enemy.h/.cpp`. Enemies are stored in the pool, not a vector, and are referred to by handle.
- `WaveRunner` and `spawn_due_enemies` use the pool. `WaveRunner::enemies()` returns the pool.
- `PatternRuntime` takes an `EnemyHandle` owner instead of the placeholder `OwnerId`. Its owner check is a callback that checks the pool.
- `draw_enemies` takes the pool.
- `update_playing` order changed: dead enemies are swept before patterns update, so a pattern stops on the frame its owner dies.
- Enemy-bullet hits on the player are resolved in `update_playing`.
- The debug print in `WaveRunner::tick` is commented out.
