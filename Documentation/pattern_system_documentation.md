# Pattern System: Code Documentation

Status: Code written, not yet compiled or tested.
Files: `gameplay/patterns.h/.cpp`, `gameplay/pattern_spawn.h/.cpp`
Related: `bullet_hell_roguelike_design.md`, `2026-11-25-enemy-bullet-behavior-design.md`, pattern system design decisions (this session)

## 1. Overview

A pattern is a fixed-length set of bullet spawns. This code provides the bottom layer: the primitives (shapes) that produce spawn positions and velocities, and the function that turns those spawns into real bullets in a tracker.

The code does not yet cover:

- Layers and pattern composition (nesting, delays, transforms, aim modes).
- Pattern instances (running state, owner handles, cancel, suspend).
- JSON loading of patterns and bullet type names.
- Spawn estimation and runtime caps.

## 2. Units and Conventions

- **Positions:** logic units, relative to the pattern origin unless noted.
- **Velocities:** logic units per second. This matches `BulletTracker::update(dt)`.
- **Time:** frames at 60 per second for durations and local frame numbers. Use `kFramesPerSecond` in `patterns.cpp`.
- **Angles:** degrees, 0 = right. The same convention as the existing bullet angle.
- **Integer parameters:** stored as `float` in `ParamSpec` and `ResolvedParams`, and rounded to the nearest integer with `get_int`. This keeps the JSON override format uniform.

## 3. patterns.h

### 3.1 SpawnRequest

```cpp
struct SpawnRequest {
    float x;   // position relative to pattern origin, logic units
    float y;
    float vx;  // velocity, logic units per second
    float vy;
};
```

One bullet to spawn. Carries no bullet type. The layer assigns the type.

### 3.2 ParamSpec

```cpp
struct ParamSpec {
    std::string name;
    float default_value;
};
```

Declares one parameter of a primitive, with its default.

### 3.3 ResolvedParams

```cpp
class ResolvedParams {
public:
    explicit ResolvedParams(std::map<std::string, float> values);
    float get(const std::string& name) const;
    int get_int(const std::string& name) const;  // rounds to nearest
};
```

Holds final parameter values after defaults and overrides have been applied and checked. `get` on an unknown name throws `std::out_of_range`. A primitive only asks for names it declares, so this indicates a programming error.

### 3.4 Primitive

```cpp
class Primitive {
public:
    virtual std::string name() const = 0;
    virtual std::vector<ParamSpec> params() const = 0;
    virtual int duration_frames(const ResolvedParams& p) const = 0;
    virtual void emit(const ResolvedParams& p, int local_frame,
                      std::vector<SpawnRequest>& out) const = 0;
    virtual void validate(const ResolvedParams& p) const = 0;
};
```

A shape. Its contract:

- `name()` is the JSON name used to refer to it.
- `params()` lists the parameters a designer may override, with defaults. Nothing else can be overridden.
- `duration_frames()` is how long the primitive is active. The layer uses this to compute pattern duration.
- `emit()` appends the spawns due on `local_frame` (0 is the pattern start). It is a pure function of its inputs. It holds no state, so a pattern can be rebuilt from its frame number and parameters after a suspend.
- `validate()` throws `DataError` for out-of-range values.

### 3.5 Registry functions

```cpp
const std::vector<std::unique_ptr<Primitive>>& primitive_registry();
const Primitive* find_primitive(const std::string& name);
ResolvedParams resolve_params(const Primitive& prim,
                              const std::map<std::string, float>& overrides);
```

- `primitive_registry()` returns the list of all primitives. It is built once.
- `find_primitive()` returns `nullptr` if the name is unknown.
- `resolve_params()` starts from the defaults, applies overrides, and validates the result. An unknown parameter name throws `DataError`.

## 4. Primitives

All primitives use the same convention: positions relative to the origin, and velocities in logic units per second.

| Name | Behaviour | Duration | Parameters (default) |
|---|---|---|---|
| `ring` | Evenly spaced bullets on a circle, fired outward | 1 frame | `count` (12), `speed` (120), `phase_deg` (0) |
| `sector` | Fan from the origin, spread evenly from `start_deg` to `end_deg`. A span of 360 or more is a full circle with no duplicate at the end. | 1 frame | `count` (5), `speed` (120), `start_deg` (-30), `end_deg` (30) |
| `square` | Bullets spaced evenly around a square's perimeter, each fired outward from the center | 1 frame | `count` (16), `half_size` (40), `speed` (120), `rotation_deg` (0) |
| `rectangle` | Grid of bullets all firing in one direction, like a wall | 1 frame | `columns` (8), `rows` (3), `width` (200), `height` (40), `angle_deg` (90), `speed` (120) |
| `line` | Bullets evenly spaced on a segment centered on the origin. Orientation (`angle_deg`) and fire direction (`fire_deg`) are separate. | 1 frame | `count` (9), `length` (200), `angle_deg` (0), `fire_deg` (90), `speed` (120) |
| `sine_wave` | An emitter moves horizontally at `emitter_speed` and oscillates vertically. Every `fire_interval_frames` it fires a bullet along `fire_deg`. | `length_frames` (300) | `amplitude` (40), `period_frames` (120), `emitter_speed` (60), `length_frames` (300), `fire_interval_frames` (6), `fire_deg` (90), `bullet_speed` (120) |

Notes:

- Primitives marked "1 frame" emit everything on local frame 0 and then finish. Repetition over time is handled by the layer (repeat count and interval), not by the primitive.
- `sine_wave` is the only time-varying primitive. Its bullets do not inherit the emitter's velocity.
- Default values are placeholders for a 384 × 448 playfield.
- The default `fire_deg` of 90 points down the screen, assuming screen-space y increases downward. This needs to be confirmed against the bullet system.

### 4.1 Validation rules

| Primitive | Rules |
|---|---|
| `ring`, `sector`, `line` | `count` ≥ 1; `speed` ≥ 0 (`line` also: `length` ≥ 0) |
| `square` | `count` ≥ 1; `half_size` > 0; `speed` ≥ 0 |
| `rectangle` | `columns` ≥ 1; `rows` ≥ 1; `width` ≥ 0; `height` ≥ 0; `speed` ≥ 0 |
| `sine_wave` | `amplitude` ≥ 0; `period_frames` ≥ 1; `length_frames` ≥ 1; `fire_interval_frames` ≥ 1; `bullet_speed` ≥ 0 |

Validation errors are `DataError` with a message of the form `primitive 'name': message`. The file and key are added by the loader once it is written.

## 5. pattern_spawn.h/.cpp

### 5.1 spawn_pattern_bullets

```cpp
std::size_t spawn_pattern_bullets(BulletTracker& tracker,
                                  const std::vector<SpawnRequest>& requests,
                                  double origin_x,
                                  double origin_y,
                                  const BulletTypeDef& type);
```

Converts one layer's spawn requests into bullets and adds them to `tracker`.

For each request:

- Position is `origin + request position`.
- Velocity is copied directly. Both use logic units per second.
- Angle is `atan2(vy, vx)` in degrees, so the bullet is drawn along its direction of travel.
- Length and width come from the bullet type.
- The bullet stores a pointer to the type.

Returns the number of bullets actually added. Adds refused by the tracker's cap are counted by the tracker in `failed_spawns()`, not here.

### 5.2 Choosing the tracker

The caller passes the tracker. Enemy patterns pass the enemy-bullet tracker. Player weapons pass the player-bullet tracker. The function does not choose.

### 5.3 Lifetime of the bullet type

`RectBullet` stores a raw pointer to its `BulletTypeDef`. The type must outlive every bullet that uses it. Types should be owned by the content database and loaded once, and not reloaded during a run.

## 6. Dependencies on Existing Code

- `BulletTracker`, `RectBullet`, `BulletTypeDef` from `gameplay/bullets.h`. `BulletTypeDef` is assumed to provide `length`, `width`, and `damage`.
- `DataError` from `data/json_loader.h`. Assumed to take a `std::string` constructor argument.

## 7. Not Yet Implemented

| Item | Where it will go |
|---|---|
| Layers: source, overrides, start delay, origin offset, aim mode, transforms, bullet type, repeat and interval | `gameplay/pattern_layer` (to be written) |
| Pattern duration computed from layers | Layer and pattern loader |
| Nesting up to 8 levels (limit in `tuning.json`) | Pattern loader |
| Aim modes: `fixed`, `at_target`, `tracking` | Layer |
| JSON name to `BulletTypeDef*` resolution | JSON loader |
| Owner handle on `RectBullet` | `bullets.h` |
| Pattern instances, owner death, cancel, `keep_bullets` | Pattern runtime |
| `screen_clear` effect | Bullet tracker |
| Spawn estimate with warning and limit | Pattern loader |
| Per-frame spawn and active-instance caps | Pattern runtime |
| Tags (registry empty for now) | Pattern loader |

## 8. Open Items to Confirm

1. `DataError` constructor signature.
2. Speed units. The uploaded `patterns.json` uses `"speed": 2.0`. If this was meant per frame, it is about 120 per second. Confirm before the JSON loader is written.
3. Angle convention: 0 = right, and 90 points down the screen.
4. `BulletTypeDef` fields: `length`, `width`, `damage`, and the owner field name.
5. Whether `spawn_pattern_bullets` should check that the bullet type's owner matches the tracker's owner.
