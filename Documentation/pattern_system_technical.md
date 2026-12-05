# Pattern System: Technical Documentation

Status: Data loading, primitives, nesting, and runtime emission are implemented and compile. Enemy-fired patterns are not yet wired up. See section 10.

This document replaces `pattern_system_documentation.md`, which describes an earlier design (duration on primitives, pattern-level repeat, `shape`/`overrides` keys). Do not use it for reference.

Designer-facing syntax is in `pattern_designer_guide.md`. Loader field reference is in `Data_Files_and_Loader_Reference.md`.

## 1. Overview

A pattern is a fixed-length set of bullet spawns, described in `Data/patterns.json` and built from **layers**. Each layer is either a **primitive** (a C++ shape that produces spawn positions and velocities) or a **reference** to another pattern. Layers run in parallel. A layer's start can be delayed, and it can repeat at a fixed interval.

The system has four stages:

| Stage | Where | When it runs |
|---|---|---|
| Primitives | `gameplay/patterns.h/.cpp` | Each frame of a running pattern |
| Content parsing and resolution | `data/content_database.h/.cpp` | Once, at load |
| Runtime emission | `gameplay/pattern_runtime.h/.cpp` | Each frame, for each active instance |
| Bullet conversion | `gameplay/pattern_spawn.h/.cpp` | Called by the runtime, once per primitive emission |

Gameplay code does not call raylib. Rendering reads the bullet tracker.

## 2. Units and conventions

| Quantity | Unit | Notes |
|---|---|---|
| Positions | Logic units | The playfield is 384 × 448 logic units. Positions are relative to the layer origin inside primitives. |
| Velocities | Logic units per second | Same as the bullet tracker, which calls `update(dt)`. |
| Angles | Degrees | 0 is right. 90 is down, assuming screen y increases downward. |
| Durations in data | Frames | Field names end in `_frames`. |
| Seconds in data | Seconds, converted to frames | Only in a call's `Ns duration`. Converted with `lround(seconds × 60)`. |
| Frame rate | 60 frames per second | `kFramesPerSecond` in `patterns.cpp`. |
| Integer parameters | Stored as `float` | `ParamSpec` and `ResolvedParams` hold floats. `get_int` rounds to nearest. |

## 3. Files

| File | Contents |
|---|---|
| `gameplay/patterns.h/.cpp` | `SpawnRequest`, `ParamSpec`, `ResolvedParams`, `Primitive`, six primitives, registry functions |
| `gameplay/pattern_spawn.h/.cpp` | `spawn_pattern_bullets` |
| `gameplay/pattern_runtime.h/.cpp` | `EmitNode`, `PatternInstance`, `PatternRuntime` |
| `data/content_database.h/.cpp` | Pattern structs, call parser, layer and pattern parsing, `resolve_patterns` |
| `data/json_loader.h/.cpp` | `JsonNode`, `DataError`, `with_json_file` |
| `play_state.h/.cpp` | Owns `PatternRuntime patterns{100}` and calls `update` each frame |

Dependencies: `content_database.cpp` includes `gameplay/patterns.h` to validate shape names and parameters at load. `pattern_runtime` depends on `content_database.h` for definitions and on `pattern_spawn.h` for bullet conversion.

## 4. Primitives

### 4.1 Interface

```cpp
class Primitive {
public:
    virtual std::string name() const = 0;
    virtual std::vector<ParamSpec> params() const = 0;
    virtual bool requires_duration() const { return false; }
    virtual void emit(const ResolvedParams& p, int local_frame,
                      std::vector<SpawnRequest>& out) const = 0;
    virtual void validate(const ResolvedParams& p) const = 0;
};
```

- `params()` lists the overridable parameters with defaults. Nothing else can be set from data.
- `emit()` appends the spawns due on `local_frame`. `local_frame` is measured from the start of the layer's repeat. The caller passes only frames inside the active window. Primitives do not bounds-check the window themselves.
- `emit()` must be a pure function of its inputs. It keeps no state, so an instance can be rebuilt from its parameters and frame.
- `validate()` throws `DataError` with the message `primitive 'name': ...`.

`SpawnRequest` holds `x`, `y` (relative to the layer origin) and `vx`, `vy` (units per second). It has no bullet type. The layer supplies that.

### 4.2 Instant and timed shapes

`InstantPrimitive` is a base class for shapes that emit everything on local frame 0 and then nothing. Its `emit` calls `emit_burst` only when `local_frame == 0`. Subclasses override `emit_burst`.

`SineWavePrimitive` is the only timed primitive. It overrides `emit` directly and has `requires_duration() == true`.

### 4.3 Shapes

| Name | Class | Parameters (default) | Emission |
|---|---|---|---|
| `ring` | `RingPrimitive` | `count` (12), `speed` (120), `phase_deg` (0) | `count` bullets at `phase + 360·i/count`, all from the origin |
| `sector` | `SectorPrimitive` | `count` (5), `speed` (120), `start_deg` (-30), `end_deg` (30) | Fan from the origin. If `|end − start| ≥ 360`, step is `span/count` (no duplicate). Otherwise `span/(count−1)`. `count = 1` fires at `start_deg`. |
| `square` | `SquarePrimitive` | `count` (16), `half_size` (40), `speed` (120), `rotation_deg` (0) | Points spaced evenly along the perimeter, starting at the bottom-left corner. Each is rotated, then fired outward from the center. A point at the center is not fired. |
| `rectangle` | `RectanglePrimitive` | `columns` (8), `rows` (3), `width` (200), `height` (40), `angle_deg` (90), `speed` (120) | Grid from `−w/2` to `+w/2` and `−h/2` to `+h/2`. All fire along `angle_deg`. A single column or row sits at the center. |
| `line` | `LinePrimitive` | `count` (9), `length` (200), `angle_deg` (0), `fire_deg` (90), `speed` (120) | `count` points evenly spaced on a segment of `length` centered on the origin, oriented at `angle_deg`. All fire along `fire_deg`. |
| `sine_wave` | `SineWavePrimitive` | `amplitude` (40), `period_frames` (120), `emitter_speed` (60), `fire_interval_frames` (6), `fire_deg` (90), `bullet_speed` (120) | Emitter at `x = emitter_speed · t`, `y = amplitude · sin(2π·f/period)`, with `t = f/60` seconds. Fires when `f % fire_interval_frames == 0`. Bullets keep their own velocity. |

Validation rules:

| Shape | Checked |
|---|---|
| `ring`, `sector` | `count ≥ 1`, `speed ≥ 0` |
| `square` | `count ≥ 1`, `half_size > 0`, `speed ≥ 0` |
| `rectangle` | `columns ≥ 1`, `rows ≥ 1`, `width ≥ 0`, `height ≥ 0`, `speed ≥ 0` |
| `line` | `count ≥ 1`, `length ≥ 0`, `speed ≥ 0` |
| `sine_wave` | `amplitude ≥ 0`, `period_frames ≥ 1`, `fire_interval_frames ≥ 1`, `bullet_speed ≥ 0` |

`sine_wave` does not validate `fire_deg` or `emitter_speed`. Negative `emitter_speed` is allowed, so the emitter can travel left.

### 4.4 Registry and resolution

- `primitive_registry()` builds the list once, in a function-local static. It contains one instance of each shape.
- `find_primitive(name)` returns the primitive or `nullptr`.
- `resolve_params(prim, overrides)` starts from defaults, applies each override, throws `DataError` for an unknown name, then calls `validate`. It returns a `ResolvedParams`.
- `ResolvedParams::get` uses `std::map::at`, which throws `std::out_of_range` for a name the primitive does not declare. Primitives only request their own names, so this is a programming error, not a data error.

## 5. Content loading

### 5.1 Call grammar

A layer's `call` string is parsed by `parse_call` into a `ParsedCall`:

```
call      := name [ "(" arg { "," arg } ")" ]
arg       := number [ "s" ] keyword      (keyword "duration" requires "s")
           | identifier                  (bullet type name)
```

- The name is read as an identifier.
- A number is an optional `-`, then digits and dots, parsed with `std::stod`. A number directly followed by `s` and then `duration` is a duration. Any other number needs a keyword.
- Identifiers without a preceding number are bare names. For a shape, the single bare name is the bullet type.
- Whitespace is allowed around tokens. A trailing comma is an error, and so is text after the closing bracket.
- Each keyword can appear once. A duration can appear once.

`ParsedCall` fields: `name`, `has_args`, `keywords` (float map), `duration_seconds` (optional), `bare` (vector of strings).

### 5.2 Layer parsing

`parse_layer` in `content_database.cpp`:

1. Calls `parse_call`. A duration in seconds becomes `duration_frames = lround(seconds × 60)`, which must be at least 1.
2. If `find_primitive(name)` succeeds, the layer is a shape:
   - It must have brackets.
   - If `requires_duration()` is true, it must have a duration.
   - It must have exactly one bare name, which must exist in `db.bullet_types`.
   - Overrides are checked by calling `resolve_params` at load time. This catches unknown names and out-of-range values.
3. Otherwise the layer is a pattern reference (`is_pattern_ref = true`). It must not have brackets, bare names, keywords, or a duration. Its name is checked later.
4. Optional fields are read with `has()` and `ensure_key`:
   - `start_delay_frames` ≥ 0 (default 0)
   - `origin` via `parse_offset` (default zero)
   - `aim` via `check_aim` (`fixed`, `at_target`, `tracking`). Stored as an optional string.
   - `rotate_deg` (default 0), `mirror_x`, `mirror_y` (default false), `speed_scale` > 0 (default 1)
   - `repeat` ≥ 1 (default 1)
   - `interval_frames` ≥ 0 (default 0), and must be > 0 when `repeat > 1`

Fields that are parsed but not applied at runtime: `aim`, `rotate_deg`, `mirror_x`, `mirror_y`, `speed_scale`. See section 10.

### 5.3 Pattern parsing

`parse_pattern` reads `id`, `origin`, `aim` (default `"fixed"` in the struct), `tags`, and `layers`. Every tag must be in `known_pattern_tags()`, which is currently empty, so any tag is rejected. At least one layer is required.

`load_content_database` reads `patterns.json` into `db.patterns`, keyed by `id` through `add_unique`, which rejects duplicates. It then calls `resolve_patterns`.

### 5.4 Resolution

`resolve_patterns(db)` iterates over every pattern and calls `resolve_pattern` on each. `resolve_pattern` is a depth-first walk with three bookkeeping sets:

- `done`: patterns already resolved. A second visit returns immediately.
- `path`: the current recursion stack. A name found on the stack is a loop, and the error names the pattern.
- `levels`: computed per pattern as `max(1 + child.nesting_levels)` over its references, starting at 1.

For each layer it computes `unit`:

- Pattern reference: the child's `duration_frames` after the child has been resolved. The child is looked up with `find`. A missing name throws `unknown shape or pattern`.
- Shape with duration: the duration. Shape without: 1 frame.

Then:

```
layer.length_frames = (repeat − 1) × interval_frames + unit
pattern.duration    = max over layers of (start_delay_frames + layer.length_frames)
```

After all layers, `levels > db.tuning.max_pattern_levels` throws. On success the pattern records `duration_frames` and `nesting_levels` and is added to `done`.

Resolution assumes a pattern's references are resolved before the pattern itself. The recursion guarantees this. Because `resolve_patterns` runs over the whole map, the order of iteration does not matter.

## 6. Data structures

```cpp
struct PatternLayer {
    std::string name;                       // shape or pattern name
    bool is_pattern_ref = false;
    std::string bullet_type;                // shapes only
    std::map<std::string, float> overrides; // shapes only
    std::optional<int> duration_frames;     // from "Ns duration"
    int start_delay_frames = 0;
    Offset origin{};
    std::optional<std::string> aim;
    double rotate_deg = 0.0;
    bool mirror_x = false;
    bool mirror_y = false;
    double speed_scale = 1.0;
    int repeat = 1;
    int interval_frames = 0;
    int length_frames = 0;                  // set by resolve_patterns
};

struct PatternDef {
    std::string id;
    std::string where;                      // file and location, for messages
    Offset origin{};
    std::string aim = "fixed";
    std::vector<std::string> tags;
    std::vector<PatternLayer> layers;
    int duration_frames = 0;                // set by resolve_patterns
    int nesting_levels = 0;                 // set by resolve_patterns
};
```

`Offset` holds two integer components. Its member names are defined in `content_database.h`, and the runtime uses them to read the origin.

## 7. Runtime

### 7.1 Emit tree

When a pattern starts, `build_node` converts each `PatternLayer` into an `EmitNode`, once, per instance:

```cpp
struct EmitNode {
    const PatternLayer* layer;              // points into ContentDatabase
    const Primitive* prim;                  // null for a pattern reference
    std::optional<ResolvedParams> params;   // shapes only
    const BulletTypeDef* bullet_type;       // shapes only
    std::vector<EmitNode> children;         // references only
};
```

For a shape, the node stores the primitive, resolved parameters, and the bullet type pointer. For a reference, it recursively builds nodes for the referenced pattern's layers. A pattern with three nested levels produces a tree of the same depth.

### 7.2 Instance

```cpp
struct PatternInstance {
    const PatternDef* def;
    std::vector<EmitNode> layers;
    double x, y;          // pattern origin in world space, including def.origin
    OwnerId owner;        // placeholder, see section 10
    int frame;            // frames since start
};
```

### 7.3 PatternRuntime

```cpp
class PatternRuntime {
public:
    explicit PatternRuntime(std::size_t max_instances);
    bool start(const PatternDef& def, const ContentDatabase& db,
               double x, double y, OwnerId owner);
    void update(BulletTracker& tracker,
                const std::function<bool(OwnerId)>& owner_alive);
    std::size_t active_count() const;
    std::size_t failed_starts() const;
};
```

**`start`** returns `false` and increments `failed_starts` if the instance count is at the cap. Otherwise it stores `def`, sets the instance origin to `(x + def.origin.x, y + def.origin.y)`, stores the owner, builds the node tree, and appends the instance.

**`update`** processes instances in order, using index `i`:

1. If `owner_alive(owner)` is false, or `frame >= def.duration_frames`, the instance is removed with `remove_at(i)` and the loop continues without advancing `i`. The instance swapped into slot `i` is checked on the next pass.
2. Otherwise `emit_nodes` emits this frame's spawns into the tracker, `frame` increments, and `i` advances.

A removed instance's bullets stay in the tracker.

`remove_at` moves the last instance into the removed slot and pops the back. Instance order can therefore change between frames. This does not affect bullet positions, because each instance's output depends only on its own state.

### 7.4 Emission

`emit_nodes(nodes, frame, ox, oy, tracker, scratch)` processes a list of nodes for one frame:

```
for each node:
    since_start = frame − layer.start_delay_frames
    if since_start < 0: continue
    unit = layer.length_frames − (repeat − 1) × interval_frames
    lx = ox + layer.origin.x
    ly = oy + layer.origin.y
    for k in 0 .. repeat − 1:
        local = since_start − k × interval_frames
        if local < 0 or local ≥ unit: continue
        if node is a shape:
            scratch.clear()
            prim.emit(params, local, scratch)
            if scratch not empty:
                spawn_pattern_bullets(tracker, scratch, lx, ly, bullet_type)
        else:
            emit_nodes(children, local, lx, ly, tracker, scratch)
```

Points to note:

- The origin accumulates down the tree. Each level adds its layer origin to the parent's position.
- A repeat is an independent copy of the layer, started `k × interval_frames` later. Each repeat sees its own local frame.
- A reference node passes `local` to its children. The children compute their own delays and repeats relative to that.
- The shared `scratch` vector avoids an allocation per primitive call.

### 7.5 Cost

Each frame, the runtime walks every node of every active instance. For a shape with `repeat = R`, it checks `R` windows, and `emit` runs only in windows that are active. Reference nodes are walked each frame even when their children are idle, so cost grows with the size of the tree, not only with the number of bullets.

Building nodes happens once per `start`. Starting many instances of a large pattern allocates a tree per instance. The cost is not cached across instances.

## 8. Bullet conversion

```cpp
std::size_t spawn_pattern_bullets(BulletTracker& tracker,
                                  const std::vector<SpawnRequest>& requests,
                                  double origin_x, double origin_y,
                                  const BulletTypeDef& type);
```

For each request it builds a `RectBullet`:

- Position: `origin + (r.x, r.y)`.
- Velocity: `(r.vx, r.vy)`, copied as is. Both are in logic units per second.
- Angle: `atan2(vy, vx)` in degrees, so the bullet is drawn along its direction of travel.
- Length: `type.height`. Width: `type.width`.
- The bullet stores `&type`, a raw pointer.

`tracker.add` returns `false` at the cap, and the tracker counts the failure. The function returns the number of successful adds.

**Bullet speed.** Pattern bullets use the speed in the request. The bullet type's `base_speed` is not read for pattern bullets. This is the intended behaviour.

**Lifetime.** `RectBullet::bullet_type` is a raw pointer into `ContentDatabase`. The database must not be reloaded or copied while bullets reference it. Returning the database by value is safe when the maps move, because moving a `std::map` keeps its nodes in place. Copying it is not safe for pointers taken from the original.

**Tracker choice.** The caller passes the tracker. Enemy patterns will pass the enemy-bullet tracker. Player weapons use the player-bullet tracker.

## 9. Integration

`PlayState` owns the runtime:

```cpp
PatternRuntime patterns{100};   // placeholder cap
```

The current per-frame call in `update_playing`:

```cpp
s.patterns.update(s.enemy_tracker, [](OwnerId) { return true; });
```

This is placed after enemy shots are spawned and before the bullet trackers update. The owner callback always returns `true`, so instances end only when their duration is reached.

Nothing calls `patterns.start` yet. The runtime runs, but no pattern is started during gameplay.

## 10. Status

### Implemented and compiling

- All six primitives, parameter resolution, and validation.
- Call grammar and layer parsing, with load-time checks for shape names, parameters, bullet types, and duration requirements.
- Pattern references, loop detection, nesting limit, and length computation in `resolve_patterns`.
- Runtime emission for delays, repeats, intervals, layer origins, and nested references.
- Bullet conversion, using the speed from each request.
- Instance cap and failed-start counting.
- Duration cutoff and removal of finished instances.

### Parsed but not applied

- `rotate_deg`, `mirror_x`, `mirror_y`, `speed_scale` (`emit_nodes` does not read them).
- `aim` at both levels. `at_target` and `tracking` have no effect. Layer aim does not inherit the pattern's aim.

### Placeholder

- `OwnerId` is `std::uint64_t`. It is replaced by an enemy handle when enemies have handles.
- The owner callback in `play_state.cpp` always returns `true`.
- The instance cap (`100`) and the tracker capacities (`2048`) are constants. They should come from `tuning.json`.

### Not started

- Enemy handles and the owner position lookup. Patterns will follow their enemy by reading its position each frame, which `update` does not yet support.
- The `fire_pattern(name)` enemy command and the request path from enemies to `start`.
- Suspend and resume of instances.
- `cancel_patterns` for boss spell states.
- Screen clear on enemy death and on bombs. Screen clears remove all bullets, so pattern owner tags are not needed.
- Tests. No runtime or loader tests exist yet.

## 11. Known limitations and edge cases

- **Duplicate names in calls.** A shape's bullet type is the single bare name in its call. A typo that adds a second name produces `a shape needs exactly one bullet type`, but a reference such as `ring(16count, basic_pellet, other)` is caught only by this count.
- **Float arithmetic.** Positions and velocities are `float`. Angles near 360° and very large repeat counts accumulate rounding error. Results are deterministic for the same inputs, which is what suspend needs.
- **Square at zero size.** `half_size` must be positive, so the perimeter is never zero. The `idx > 3` guard handles float rounding at the end of the perimeter.
- **Rectangle and line with one element.** A single column, row, or count places the element at the center, not at an edge.
- **Sector with span zero.** `count > 1` with `start == end` places all bullets at the same angle. This is allowed and is a data choice, not an error.
- **Repeat with reference.** A repeating layer that references a pattern restarts the child every interval. The child's full duration is used as the unit, so a child longer than the interval overlaps with its own next repeat. This is intended.
- **Origin integer components.** Layer and pattern origins are integers in `Offset`. Fractional offsets must be expressed in whole cells or changed to `float` in `Offset`.
- **Instance order.** Removal reorders instances. Anything that depends on order, such as which instance is updated first, must not be assumed.
- **Pattern changes at runtime.** `PatternDef` and `PatternLayer` are read by pointer while instances run. The content database must not change during gameplay.
