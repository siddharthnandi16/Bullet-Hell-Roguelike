# Enemy and Wave Documentation

This document covers the runtime enemy system and the wave runner: what each piece does, how to call it, and what is still unfinished. It is written for a programmer who will add content or extend the code.

## 1. Overview

A wave is a timed list of spawns defined in JSON. At runtime, a `WaveRunner` creates enemies when their `start_frame` is reached, runs each enemy's script every frame, collects the weapon shots the scripts request, and reports when the wave is finished.

```
Data/waves/*.json  ->  WaveDef  ->  WaveRunner  ->  Enemy (x N)  ->  EnemyScriptRunner  ->  ScriptStep (x M)
                                        |
                                        +-> WeaponShot list (returned to the caller)
```

Frames run at 60 per second. Every duration in the data is in frames unless the field name says otherwise.

## 2. Files

| File | Contents |
|---|---|
| `content_database.h` | Data structs: `WaveDef`, `SpawnDef`, `EnemyDef`, `WeaponDef`, `WeaponLevel`, `ContentDatabase` |
| `enemy_script.h/.cpp` | Script text, step interface, step runner, the context structs, and the command parser |
| `enemy.h/.cpp` | Runtime `Enemy` class, `WeaponShot` |
| `update_enemies.cpp` | `update_enemies()`, the per-frame update for a list of enemies |
| `wave_runner.h/.cpp` | `WaveCursor`, spawn functions, and the `WaveRunner` class |

Gameplay code does not call raylib. Rendering reads the enemies and shots, and never changes them.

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
    { "enemy": "grunt", "start_frame": 60,  "x": 10, "y": 0, "script": "move(down), shoot" },
    { "enemy": "grunt", "start_frame": 120, "x": 40, "y": 0, "script": "" }
  ]
}
```

- `enemy` must match an `id` in `Data/enemies.json`.
- `spawns` must be sorted by `start_frame`. The spawner stops at the first spawn that is not yet due.
- `script` is a comma-separated list of commands. An empty string means the enemy does nothing.

**Known mismatch:** the file uses `"script"`, but `SpawnDef` currently names the field `script_json`. Rename one so they match before loading real files.

## 4. Scripts

### 4.1 EnemyScriptText

Stores one enemy's script text and splits it into commands.

```cpp
EnemyScriptText text("move(down), shoot", owner_index);
const auto& cmds = text.commands();   // {"move(down)", "shoot"}
```

- Commas inside parentheses do not split commands.
- Whitespace around each command is trimmed.
- An empty or whitespace-only source gives zero commands, which is valid.
- An empty command (`"a,,b"` or a trailing comma) throws `std::invalid_argument`.
- Unmatched parentheses throw `std::invalid_argument`.
- `owner_index` identifies the enemy in error messages.

This class only splits text. It does not check whether a command name is known.

### 4.2 ScriptStep

The interface for one command. Each command becomes one step.

```cpp
class ScriptStep {
public:
    virtual void apply(ActionContext& actx, const ConditionContext& cond) = 0;
    virtual bool finished(const ActionContext& actx, const ConditionContext& cond) const = 0;
};
```

- `apply` runs once per frame while the step is active.
- `finished` returns true when the runner should move to the next step.

### 4.3 EnemyScriptRunner

Runs steps in order.

```cpp
EnemyScriptRunner runner = build_runner(EnemyScriptText(script_text, index));
runner.tick(actx, cond);     // once per frame
if (runner.finished()) { }   // true after the last step finishes
```

- `tick` does nothing once the script is finished.
- The runner sets `frame_in_action` in the condition context to the number of frames the current step has been running.
- It is move-only because it owns `unique_ptr`s.

### 4.4 build_runner and make_step

`build_runner` turns an `EnemyScriptText` into an `EnemyScriptRunner`, calling `make_step` for each command.

**Current status:** `make_step` is a stub that throws `std::invalid_argument` for every command. Any enemy with a non-empty script fails at load until the action registry is written. Only empty scripts load today.

The planned registry will live in `enemy_script.cpp`. Each command, such as `move(...)` and `shoot`, maps to a class derived from `ScriptStep`. Those classes stay in an anonymous namespace.

## 5. Contexts

Both are plain structs defined in `enemy_script.h`.

### ConditionContext

Facts a condition can read this frame. The owner fills them in before its script runs.

| Field | Meaning |
|---|---|
| `frame_in_action` | Frames since the current step began. Set by the runner. |
| `lifetime_frames` | Frames since the owner was created. |
| `x`, `y` | Owner's position. Set by `Enemy::tick`. |
| `wall_hit`, `screen_exit`, `player_hit`, `bullet_collided` | Event flags. The caller sets them. |
| `health_fraction` | Health from 0 to 1. Set by `Enemy::tick`. |

### ActionContext

What an action may read and change. Actions record requests here. They do not spawn anything.

| Field | Meaning |
|---|---|
| `x`, `y`, `vx`, `vy` | Owner's position and velocity. |
| `type_name`, `sprite` | Used by bullets. Unused by enemies for now. |
| `fire_requests` | Weapon names to fire this frame. The enemy converts them into shots. |
| `despawn_requested` | Set by an action to remove the owner. |

`speed_of(const ActionContext&)` returns the velocity magnitude.

`transition_target` (boss state changes) is intentionally absent until the boss code is written.

## 6. Enemies

### 6.1 Construction

```cpp
Enemy enemy = Enemy::from_spawn(spawn, db, owner_index);
```

`from_spawn` looks up the enemy definition, parses the script, and creates the enemy at the spawn's `x` and `y`. It throws `DataError` if the enemy id is unknown. The owner index is unique per enemy in a wave, so each script's errors can be traced.

Enemies are move-only. Use `std::vector<Enemy>` and avoid copying. If the vector reallocates and the compiler complains, call `reserve` first or store `std::unique_ptr<Enemy>`.

Each enemy holds pointers into `ContentDatabase`. The database must outlive every enemy.

### 6.2 Per-frame update

```cpp
std::vector<WeaponShot> shots;
enemy.tick(world, shots);
```

`tick` does the following, in order:

1. Returns immediately if the enemy is dead or already marked for despawn.
2. Copies `world` and fills in the enemy's position and health fraction.
3. Runs the script. Movement happens through `move` steps.
4. Converts each entry in `fire_requests` into a `WeaponShot` at the enemy's current position.
5. Marks the enemy for despawn if the script asked for it or has finished.

Enemies fire only when a script requests it. Nothing fires on a timer inside `Enemy`.

### 6.3 Damage and despawn

```cpp
bool destroyed = enemy.take_damage(amount, from_bomb);
enemy.request_despawn();
```

- `take_damage` returns true if this hit killed the enemy. Bomb damage is ignored when `bomb_immune` is set.
- `request_despawn` marks the enemy for removal. Use it for off-screen removal or player collision rules, which the caller checks.

### 6.4 Queries

`alive()`, `wants_despawn()`, `required_to_clear()`, `contact_damage()`, `bomb_immune()`, `id()`, `tags()`, `glyph()`, `color()`, `x()`, `y()`, `width()`, `height()`, `health()`, `max_health()`.

Use `contact_damage()` for player collision. Nothing applies it automatically.

### 6.5 WeaponShot

```cpp
struct WeaponShot {
    const WeaponDef* weapon;
    const WeaponLevel* level;
    float x;
    float y;
};
```

A shot is a request to create bullets. The bullet layer turns it into bullets using `weapon->bullet_type` and `level`.

## 7. Updating a List of Enemies

```cpp
void update_enemies(std::vector<Enemy>& enemies,
                    const ConditionContext& world,
                    std::vector<WeaponShot>& out_shots);
```

Calls `tick` on every enemy, appends the shots to `out_shots`, then removes enemies that are dead or marked for despawn. Shots are appended, so clear `out_shots` before calling if you want only this frame's shots.

This function does not check screen bounds or player position. The caller must set `screen_exit` and `player_hit` in `world`, or call `request_despawn` and `take_damage`, before or after calling it.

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

`spawn_due_enemies` creates every enemy whose `start_frame <= frame` and advances the cursor. `frame` counts from the wave's start. Each spawn gets a new `owner_index`.

### 8.2 WaveRunner

The usual way to run a wave:

```cpp
const WaveDef& wave = db.waves.at("placeholder");
WaveRunner runner(wave, db);

// each frame
ConditionContext world;
world.player_hit = /* ... */;
runner.tick(world);

for (const WeaponShot& s : runner.shots()) {
    // create bullets for s
}
if (runner.finished()) {
    // wave over
}
```

| Member | Behavior |
|---|---|
| `tick(world)` | Clears last frame's shots, spawns due enemies, updates enemies, advances the frame counter. |
| `finished()` | True when the timeout is reached, or when all spawns are made and no enemies remain. |
| `enemies()` | Read-only access to active enemies, for rendering and collision. |
| `shots()` | This frame's shots. Valid until the next `tick`. |
| `wave_frame()` | Frames elapsed. |

**Lifetime rules:**

- `WaveRunner` stores references to the wave and database. Both must outlive the runner.
- Taking the wave from `db.waves` satisfies this. A local copy does not, because the runner would refer to a destroyed object.
- `db.waves` is keyed by the `id` field in the JSON, not by the filename. `db.waves.at("x")` throws `std::out_of_range` if no wave has that id. Use `find` to check first.

## 9. Per-Frame Order

For each frame in a stage:

1. Fill in the event flags on `ConditionContext` that come from the game (player hit, bullet collision, and so on).
2. Call `runner.tick(world)`.
3. Read `runner.shots()` and create bullets.
4. Apply the enemies' contact damage to the player, and handle damage from player bullets.
5. Check `runner.finished()`.

Bullet and boss updates are not yet described here.

## 10. Errors

| Source | Type | When |
|---|---|---|
| `Enemy::from_spawn` | `DataError` | Unknown enemy id |
| `Enemy` constructor | `DataError` | Non-positive `max_health`, unknown palette color, unknown weapon, bad `starting_level` |
| `Enemy::shot_for` | `DataError` | Script fires a weapon the enemy does not have |
| `EnemyScriptText` | `std::invalid_argument` | Empty command, unmatched parentheses |
| `make_step` | `std::invalid_argument` | Unknown command (currently all commands) |

`EnemyScriptText` and `make_step` throw `std::invalid_argument`, not `DataError`. The loader should catch these and rethrow them as `DataError` with the file name.

## 11. Open Items

- **Action registry:** `make_step` must map `move` and `shoot` (and later commands) to step classes. Until then, any non-empty script fails at load.
- **Field name:** `SpawnDef::script_json` must match the JSON key `script`.
- **Validation:** the loader should reject spawn lists that are not sorted by `start_frame`, reject `fire_weapon` or `shoot` commands that name a weapon the enemy does not have, and convert parse exceptions into `DataError`.
- **Declaration:** `update_enemies` needs a declaration in `enemy.h` so `wave_runner.cpp` can see it. `wave_runner.cpp` must include `enemy.h`.
- **Off-screen and collision:** not yet in `update_enemies` or `WaveRunner`. The stage code must set `screen_exit` and `player_hit`, or call `request_despawn` and `take_damage`.
- **Bullets, bosses, and the pattern layer:** not yet written. `WeaponShot` is their input.
