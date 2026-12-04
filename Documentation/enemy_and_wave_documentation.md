# Enemy and Wave Documentation

This document covers the runtime enemy system, the wave runner, the script command registry, enemy bullets, and the per-frame gameplay update. It is written for a programmer who will add content or extend the code.

## 1. Overview

A wave is a timed list of spawns defined in JSON. At runtime, a `WaveRunner` creates enemies when their `start_frame` is reached, runs each enemy's script every frame, and collects the shots the scripts request. The shots become enemy bullets in a separate tracker.

```
Data/waves/*.json -> WaveDef -> WaveRunner -> Enemy (x N) -> EnemyScriptRunner -> ScriptStep (x M)
                                    |
                                    +-> WeaponShot list -> spawn_enemy_bullets -> enemy_tracker
```

Frames run at 60 per second. Every duration in the data is in frames unless the field name says otherwise. Positions and speeds are in logic units (the playfield is 384 x 448 units).

## 2. Files

| File | Contents |
|---|---|
| `data/content_database.h` | Data structs: `WaveDef`, `SpawnDef`, `EnemyDef`, `WeaponDef`, `WeaponLevel`, `BulletTypeDef`, `ContentDatabase` |
| `behavior.h/.cpp` | Shared layer: `ConditionContext`, `ActionContext`, `FireRequest`, `ScriptStep`, the command parser, the command registry, `make_step`, `make_exit_step` |
| `enemy_script.h/.cpp` | `EnemyScriptText` (splits script text), `EndBehavior`, `EnemyScriptRunner`, `build_runner` |
| `enemy.h/.cpp` | Runtime `Enemy`, `WeaponShot`, `update_enemies` |
| `wave_runner.h/.cpp` | `WaveCursor`, `spawn_due_enemies`, `all_spawns_made`, `WaveRunner` |
| `enemy_fire.h/.cpp` | `spawn_enemy_bullets`: turns `WeaponShot`s into bullets |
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
      "script": "set_speed(4), move_and_shoot(left, basic_blaster, 2), wait(1), move_and_shoot(right, basic_blaster, 2), wait(0.5), shoot(basic_blaster)",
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

Load-time checks:

- The weapon must exist in `db.weapons`.
- `move_and_shoot` requires the weapon's `fire_interval_frames` to be greater than zero. Otherwise the modulo in the step would divide by zero.
- A value that is not a number, or that is zero or negative where it must be positive, is rejected.

`move` and `move_and_shoot` use the speed set by `set_speed`. A script that moves without setting a speed does not move, because the speed starts at zero.

`shoot` and `shoot_aimed` report `takes_time() == false`. They do not count as timed steps when checking loop scripts.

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
| `despawn_requested` | Set to remove the owner. |

### FireRequest

```cpp
struct FireRequest {
    std::string weapon;
    float aim_deg = 90.0f;   // 0 = right, 90 = down
};
```

Replaces the earlier plain weapon-name list. The aim direction is carried with each request, so one enemy can fire straight down and at the player in the same frame.

## 6. Enemies

### 6.1 Construction

```cpp
Enemy enemy = Enemy::from_spawn(spawn, db, owner_index);
```

`from_spawn` looks up the enemy definition, converts `spawn.end_behavior` to an `EndBehavior`, builds the script runner, and creates the enemy at the spawn's `x` and `y`.

- Unknown enemy id: `DataError`.
- `end_behavior` other than `"exit"` or `"loop"`: `DataError`.
- The constructor checks `max_health`, the palette color, each weapon name, and `starting_level`, and throws `DataError` on any problem.

The owner index is unique per enemy in a wave, so script errors can be traced.

Enemies are move-only. Each enemy holds pointers into `ContentDatabase`, so the database must outlive every enemy.

### 6.2 Per-frame update

```cpp
std::vector<WeaponShot> shots;
enemy.tick(world, shots);
```

`tick` does the following, in order:

1. Returns immediately if the enemy is dead or already marked for despawn.
2. Copies `world` and fills in the enemy's position, `screen_exit`, and health fraction.
3. Copies its position into `ActionContext`, runs the script, and copies the position back.
4. Converts each `FireRequest` into a `WeaponShot` at the enemy's position, using the request's `aim_deg`.
5. Clears the fire requests.
6. Marks the enemy for despawn if the script asked for it or has finished.

Enemies fire only when a script requests it. Nothing fires on a timer inside `Enemy`.

### 6.3 Damage and despawn

```cpp
bool destroyed = enemy.take_damage(amount, from_bomb);
enemy.request_despawn();
```

- `take_damage` returns true if this hit killed the enemy. Bomb damage is ignored when `bomb_immune` is set.
- `request_despawn` marks the enemy for removal.

### 6.4 Queries

`alive()`, `wants_despawn()`, `required_to_clear()`, `contact_damage()`, `bomb_immune()`, `id()`, `tags()`, `glyph()`, `color()`, `x()`, `y()`, `width()`, `height()`, `health()`, `max_health()`, `texture_path()`.

`contact_damage()` is not applied automatically. The caller applies it on player collision.

### 6.5 WeaponShot

```cpp
struct WeaponShot {
    const WeaponDef* weapon;
    const WeaponLevel* level;
    float x;
    float y;
    float aim_deg;   // 0 = right, 90 = down
};
```

A shot is a request to create bullets. `enemy_fire.cpp` turns it into bullets using the weapon's bullet type and level.

## 7. Updating a List of Enemies

```cpp
void update_enemies(std::vector<Enemy>& enemies,
                    const ConditionContext& world,
                    std::vector<WeaponShot>& out_shots);
```

Defined in `enemy.cpp`. Calls `tick` on every enemy, appends the shots to `out_shots`, then removes enemies that are dead or marked for despawn. Shots are appended, so clear `out_shots` first if you want only this frame's shots.

This function does not check screen bounds or player collision. The caller sets `world` fields such as `player_x` and `player_y`.

## 8. Waves

### 8.1 Spawning

```cpp
struct WaveCursor {
    std::size_t next_spawn = 0;
    std::size_t next_owner_index = 0;
};

void spawn_due_enemies(const WaveDef& wave, int frame, const ContentDatabase& db,
                       WaveCursor& cursor, std::vector<Enemy>& enemies);

bool all_spawns_made(const WaveDef& wave, const WaveCursor& cursor);
```

`spawn_due_enemies` creates every enemy whose `start_frame <= frame` and advances the cursor. `frame` counts from the wave's start.

### 8.2 WaveRunner

```cpp
WaveRunner runner(db.waves.at("placeholder"), db);

// each frame
ConditionContext world;   // player_x, player_y, playfield_bottom are set by update_playing
runner.tick(world);
```

| Member | Behavior |
|---|---|
| `tick(world)` | Clears last frame's shots, spawns due enemies, updates enemies, advances the frame counter. |
| `finished()` | True when the timeout is reached, or when all spawns are made and no enemies remain. |
| `enemies()` | Active enemies, for collision and rendering. |
| `shots()` | This frame's shots. Valid until the next `tick`. |
| `wave_frame()` | Frames elapsed. |

**Lifetime:** `WaveRunner` stores references to the wave and database. Both must outlive it. `db.waves.at(id)` satisfies this. A local copy does not.

**Debug print:** a temporary `fprintf` of the shot count is in `WaveRunner::tick`. Remove it, since it prints every frame.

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

## 10. Per-Frame Order

`update_playing` in `play_state.cpp` runs this order each frame:

1. Player: compute speed, move, update shooting.
2. Build `ConditionContext` with the player's position and `playfield_bottom`.
3. `wave.tick(world)`: spawn, update enemies, record shots.
4. `spawn_enemy_bullets(wave.shots(), ...)`: shots become enemy bullets.
5. Move player bullets and enemy bullets.
6. Resolve player bullets against enemies.

Not yet in the order: enemy bullets against the player, contact damage, and the wave-finished handling.

`main.cpp` calls `update_playing` once per frame while in the playing screen. It reads the keyboard into a `PlayerInput` and does nothing else with gameplay state.

## 11. PlayState

```cpp
struct PlayState {
    PlayState(const ContentDatabase& db, const std::string& wave_id);

    const ContentDatabase& db;
    BulletTracker player_tracker;
    BulletTracker enemy_tracker;
    Player player;
    WaveRunner wave;
};
```

Owns everything one run needs. Members are declared in construction order: `player_tracker` before `player`, because `Player` holds a reference to the tracker it fires into.

The constructor selects the ship (`"fighter_jet"`, a placeholder until ship selection exists), gives the player the ship's starting weapon, and starts the wave.

`main.cpp` holds a `std::optional<PlayState>`. It is created when the title screen starts a run, so each run starts from fresh state.

## 12. Errors

| Source | Type | When |
|---|---|---|
| `Enemy::from_spawn` | `DataError` | Unknown enemy id, bad `end_behavior` |
| `Enemy` constructor | `DataError` | Non-positive `max_health`, unknown palette color, unknown weapon, bad `starting_level` |
| `Enemy::shot_for` | `DataError` | Script fires a weapon the enemy does not have |
| `build_runner` | `DataError` | Loop script with no timed command |
| `make_step` and builders | `DataError` | Unknown command, wrong argument count, unknown weapon, bad number, zero fire interval |
| `EnemyScriptText` | `std::invalid_argument` | Empty command, unmatched parentheses |

The loader should catch `std::invalid_argument` from `EnemyScriptText` and rethrow it as `DataError` with the file name. Errors from `make_step` already use `DataError` and include the enemy index and script text.

## 13. Open Items

- **Enemy bullets against the player:** not yet checked. The player hitbox and damage rules go after the bullet update in `update_playing`.
- **Side exit:** `ExitStep` checks only y. Enemies leaving sideways are not removed.
- **Exit timing:** `screen_exit` uses the position from before the script runs, so an enemy is removed one frame late.
- **Muzzle offset for enemy shots:** needs the enemy's height in `WeaponShot`.
- **Aimed spread:** `shoot_aimed` fires along the player's position for one bullet per level's `bullet_count`, spread around that aim. Confirm this is wanted.
- **Loader validation:** spawns sorted by `start_frame`, and parse errors converted to `DataError` with the file name.
- **Wave finished:** `main.cpp` does nothing when `wave.finished()` is true. Next-wave logic is not written.
- **Hitbox:** enemy collision uses a circle of radius half the enemy's width. This is an assumption.
- **Bosses and the pattern layer:** not yet written. `transition_target` is still absent from `ActionContext`.

## 14. Change Log

- Command registry added in `behavior.cpp`. `make_step` is no longer a stub. The six commands are `set_speed`, `move`, `wait`, `shoot`, `shoot_aimed`, and `move_and_shoot`.
- `set_speed` takes units per second.
- `move_and_shoot` fires on the weapon's `fire_interval_frames`.
- `shoot` and `shoot_aimed` finish immediately and are not timed steps.
- Angles use 0 = right, 90 = down. `parse_direction` was changed to match.
- `end_behavior` (`"exit"` or `"loop"`) added to spawns, with `ExitStep` and loop validation.
- `ConditionContext` gained `playfield_bottom`, `player_x`, and `player_y`.
- `FireRequest` replaces the plain weapon-name list, and `WeaponShot` gained `aim_deg`.
- `update_enemies` is defined in `enemy.cpp`, not a separate file.
- Enemy bullets added in `enemy_fire.cpp`, with a separate `enemy_tracker`.
- `PlayState` and `update_playing` added. `main.cpp` no longer runs gameplay directly.
- Spawn key `script` is read as a string. The earlier `script_json` name is no longer used.
