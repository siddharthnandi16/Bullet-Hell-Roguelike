# Data Files and Loader Reference

Reference for the JSON loader and the data files in `Data/`.

Pattern authoring for designers is covered separately in `pattern_designer_guide.md`. This document describes how the loader reads pattern data.

## Loader

### `src/data/json_loader.h` / `.cpp`

A thin wrapper around cJSON. It reads files and reports errors with the file name and key path.

| Name | What it does |
|---|---|
| `DataError` | The exception type for every data problem: missing files, bad JSON, wrong types, unknown keys, and failed range checks. |
| `JsonDocument` | Opens a file, parses it, and frees the tree when it goes out of scope. `root()` returns the top-level node. |
| `JsonNode` | A read-only view of one JSON value. It is valid only while its `JsonDocument` is alive. |
| `with_json_file(path, f)` | Opens a file, passes its root to `f`, and frees the tree after `f` returns. |

`JsonNode` methods:

| Method | What it does |
|---|---|
| `where()` | Returns the file and key path, used in error messages. |
| `fail(msg)` | Throws a `DataError` with that location prefixed. |
| `require_only({...})` | Throws if the object has any key not in the list. This catches typos. |
| `has(key)` | True if the key exists. Use it for optional fields. |
| `child(key)` | Returns the node for a key, throwing if it is missing. |
| `items()` | Returns the elements of an array. |
| `members()` | Returns the key and value pairs of an object. |
| `as_int()`, `as_number()`, `as_string()`, `as_bool()` | Read a value and throw if its type is wrong. `as_int` rejects decimals. |
| `as_raw()` | Returns the node as compact JSON text. Used for scripts, which are parsed later. |
| `get_int(key)` and similar | Shortcut for `child(key).as_int()`, with the same family for number, string, bool, raw, array, and string list. |

### `src/data/content_database.h` / `.cpp`

Turns the JSON files into plain structs, stored in maps keyed by id. It runs once at startup.

`load_content_database(dir)` loads files in dependency order. Each file can only refer to files loaded before it, so references are checked as the data is read. It reads:

1. `tuning.json`
2. `palette.json`
3. `bullet_types.json`. Each bullet's shape is checked against the allowed list, then each bullet's children are checked.
4. `weapons.json`
5. `patterns.json`, then `resolve_patterns` runs (see below)
6. `enemies.json`, `ships.json`, `upgrades.json`
7. Every `.json` file in `waves/`
8. Every `.json` file in `wave_pools/`. Pools refer to waves, so they load after them.
9. Every `.json` file in `stages/`. Stages refer to pools, so they load after them.
10. `check_start_and_final` confirms exactly one stage has `is_start` and exactly one has `is_final`.
11. `check_progression` checks the `next_stage` chain. Every `next_stage` must name a real stage, and following the chain must not loop. Stages off the chain from the start stage produce a warning and still load.

`content_database.cpp` includes `gameplay/patterns.h` so it can check pattern shape names and parameters at load time. This is the one place where data loading depends on a gameplay header.

Helper functions in the same file:

| Function | What it does |
|---|---|
| `ensure(ok, node, msg)` | Throws a `DataError` with the node's location if `ok` is false. |
| `ensure_key(ok, parent, key, msg)` | Like `ensure`, but takes the key name as a string. Use this for optional keys. See the note below. |
| `require_ref(table, node, name, kind)` | Throws if `name` is not a key in `table`. |
| `add_unique(table, def, where)` | Inserts a definition, throwing on a duplicate id. |
| `check_aim(aim, node)` | Accepts `fixed`, `at_target`, or `tracking`. Used for pattern-level and layer-level aim. |
| `parse_call(text, node)` | Splits a pattern call such as `ring(16count, 120speed, basic_pellet)` into a name, keyword parameters, a duration, and bare names. Throws with the node's location on bad syntax. |
| `parse_layer(node, db)` | Reads one layer. Checks the call against the shape registry or the bullet type list, validates parameters, and reads the layer settings. |
| `parse_pattern(node, db)` | Reads one pattern: id, origin, aim, tags, and its layers. |
| `known_pattern_tags()` | The set of allowed pattern tags. Empty for now, so any tag is rejected. |
| `resolve_patterns(db)` | Runs after all patterns are parsed. Resolves references, rejects loops, computes each pattern's length, and enforces the nesting limit. Details below. |
| `parse_difficulty(node)` | Reads `"easy"` or `"hard"` into a `Difficulty`. Anything else is an error. |
| `parse_variant(node, db)` | Reads one stage variant and checks its pool reference and wave counts. Details below. |
| `parse_stage(node, db)` | Reads one stage file: id, name, background, optional image, start and final flags, `next_stage`, variants, and cutscene triggers. Checks variant count and trigger ranges. Details below. |
| `check_progression(stages)` | Runs after all stages are read. Checks that every `next_stage` names a real stage and that the chain does not loop. Warns about stages the chain never reaches. |
| `weighted_count(pool, difficulty)` | Counts a pool's entries with weight above 0 at one difficulty. |
| `parse_wave_pool(node, db)` | Reads one wave pool and checks its entries and intro-wave count. Details below. |
| `check_start_and_final(stages)` | Confirms exactly one start stage and exactly one final stage across all stage files. |
| `parse_*` | One per file type. Reads the fields, runs range and reference checks, and returns the struct. |
| `load_table` | Opens a file, reads its array under a given key, and parses each entry. |
| `json_files_in(dir, folder)` | Lists the `.json` files in a subfolder of `dir`, sorted by name. Throws if the folder is missing. Used for `waves/`, `wave_pools/`, and `stages/`. |

#### Note on `ensure` and optional keys

`ensure` takes its node argument by value, so `node.child("key")` runs before the check does. If the key is missing, `child` throws `missing key 'key'` even when the check itself would have passed.

Use `ensure` with `child` only for keys that are required and always present. For an optional key, guard the read with `has()`, and use `ensure_key` for the check:

```cpp
layer.start_delay_frames = l.has("start_delay_frames") ? l.get_int("start_delay_frames") : 0;
ensure_key(layer.start_delay_frames >= 0, l, "start_delay_frames", "must be 0 or more");
```

To find any unsafe call, search for `ensure(` lines that contain `.child(` and confirm each key is required.

#### Pattern resolution

`resolve_patterns` runs once, after every pattern has been parsed. It works through each pattern in turn, and for each layer:

- **Pattern references** are looked up. An unknown name is an error. The referenced pattern is resolved first, so its length is known.
- **Shapes** use their duration if the layer gives one, and otherwise last 1 frame.
- **Loops** are detected by tracking which patterns are currently being resolved. A pattern that refers back to itself, directly or through others, is an error.
- **Nesting depth** is counted for each pattern. A pattern nested deeper than `max_pattern_levels` in `tuning.json` is an error.
- **Length** is computed for each layer as `(repeat - 1) * interval_frames + unit`. The pattern's length is the largest of its layers' `start_delay_frames` plus their lengths.

After this pass, each `PatternDef` has its computed `duration_frames` and `nesting_levels`, and each layer has its `length_frames`.

Scripts are stored as raw JSON text in `script_json` and are not interpreted yet. Stat names, `bomb_type` values, and `special_rules` are not checked yet either. Those checks come when their registries exist.

#### Stage and wave pool checks

These run as the files are read.

Wave pools:

- Each `wave_id` must exist in the loaded waves.
- A wave can appear only once in a pool.
- Weights are whole numbers, 0 or more. A missing difficulty means weight 0.
- Each pool needs at least two difficulty-1 waves with weight above 0 at **both** difficulties. This guarantees the two intro waves can always be picked, even though a given pool may be used at only one difficulty.

Stage variants:

- `wave_pool` must exist in the loaded pools.
- `min_waves` is at least 2, so both intro waves fit. `max_waves` is at least `min_waves`.
- The pool must have at least `max_waves` entries with weight above 0 at the variant's difficulty.
- `requires_no_continue` must be `true` for hard variants and `false` for easy variants.

Stages:

- A stage cannot be both `is_start` and `is_final`.
- `next_stage` must be a stage id, and must not be empty. Only the final stage may use bare `null`, and the final stage must use it.
- Unknown keys are rejected. The allowed stage keys are listed under `stages/*.json` below.
- Start and final stages have exactly one variant. Every other stage has exactly two, one easy and one hard.
- Each cutscene trigger's `after_wave` is between 1 and the shortest `min_waves` among the stage's variants, so the trigger fires in every variant.

Not yet checked: `boss` and `cutscene` references, which need bosses and cutscenes maps; and `background` and `image` paths. The loader does not check that these files exist.

## Data Files

Most files are in `Data/`. The subfolders are `waves/`, `wave_pools/`, and `stages/`.

### `tuning.json`

Global balance values. One object, no array. Every field is required.

| Field | Meaning |
|---|---|
| `continues` | Continues per run. Must be 0 or more. |
| `bombs_start` | Bombs at the start of a run. Must not exceed `bombs_max`. |
| `bombs_max` | Bomb cap. |
| `lives_penalty` | Multiplier reduction per life lost. Must be 0 or more. |
| `multiplier_min`, `multiplier_max` | Clamp range for the payout multiplier. `multiplier_min` must be positive and no greater than `multiplier_max`. |
| `shop_size` | Number of upgrades offered per shop. At least 1. |
| `max_bullets` | Size of the bullet pool. At least 1. |
| `speed_floor_ratio` | Multiple of a wave's `par_seconds` where the speed factor reaches its floor. Must be above 1.0. |
| `max_lives` | Lives a ship starts with. |
| `max_pattern_levels` | Deepest allowed nesting of pattern references. At least 1. Default 8. |

### `palette.json`

Maps color role names to colors. Each value is `[r, g, b]` or `[r, g, b, a]`, with channels from 0 to 255. Other files refer to colors by role name, so you can recolor the game by editing this file.

### `ships.json`

The `"ships"` array. Each ship is one playable ship.

| Field | Meaning |
|---|---|
| `id` | Unique name, used by other files. |
| `width`, `height` | Hitbox size in grid cells. |
| `speed` | Movement speed. Must be positive. |
| `starting_bombs` | Bombs the ship starts with. Must be between 0 and `bombs_max`. |
| `bomb_type` | Name of the bomb effect. Not checked yet. |
| `special_rules` | Name of the ship's special behavior. Not checked yet. |
| `starting_weapon` | Weapon id from `weapons.json`. |

### `enemies.json`

The `"enemies"` array. These are reusable enemy bodies. Their behavior scripts live in wave files.

| Field | Meaning |
|---|---|
| `id` | Unique name. |
| `width`, `height` | Body size in cells. |
| `max_health` | Hit points. Must be positive. |
| `weapons` | Weapon ids this enemy fires. |
| `glyph` | One string per row, each exactly `width` characters, with `height` rows. Each character must be printable ASCII. |
| `color` | Palette role name. |
| `contact_damage` | Damage dealt on touching the player. |
| `bomb_immune` | If true, bombs do not damage it. |
| `required_to_clear` | If true, the wave cannot end until this enemy is dead. |
| `tags` | Special behavior names. Not checked yet. |

### `bullet_types.json`

The `"bullets"` array. Bullet templates, which any entity can fire.

| Field | Meaning |
|---|---|
| `id` | Unique name. |
| `width`, `height` | Size in cells. Each must be at least 1. |
| `color` | Palette role name. |
| `shape` | How the bullet is drawn. Must be one of `rect`, `circle`, `ring`, `triangle`, `hexagon`, `ellipse`, or `line`. Checked at load. |
| `base_speed` | Cells per frame. Must be positive. |
| `damage` | Damage per hit. 0 or more. |
| `tags` | Special behavior names. |
| `children` | Bullet ids this bullet can spawn. Each must exist. |
| `script` | An object with a `rules` list, run each frame. Stored as raw JSON for now. |

The bullet `shape` values are drawing shapes. They are separate from the pattern shapes (`ring`, `sector`, and so on) used in `patterns.json`. The names `ring` and `line` appear in both lists, but they refer to different things.

### `weapons.json`

The `"weapons"` array. Each weapon fires one bullet type.

| Field | Meaning |
|---|---|
| `id`, `display_name` | Internal name and shop/HUD label. |
| `bullet_type` | Bullet id from `bullet_types.json`. |
| `fire_interval_frames` | Frames between shots. Must be positive. Smaller is faster. |
| `starting_level` | Level the weapon starts at, counting from 1. |
| `tags` | Special behavior names. |
| `levels` | List of `{bullet_count, angle_deg}`. The first entry is level 1. `bullet_count` must be at least 1. `angle_deg` is the total spread across all bullets. |

### `patterns.json`

The `"patterns"` array. A pattern is a set of bullets that run for a fixed length. It is made of one or more layers. Each layer is either a shape call or a reference to another pattern.

The full syntax is in `pattern_designer_guide.md`. This section covers what the loader reads.

Pattern fields:

| Field | Meaning |
|---|---|
| `id` | Unique name. Other patterns and enemy scripts use it to refer to this pattern. |
| `origin` | Optional `{offset_x, offset_y}`, moving the whole pattern, in cells. Defaults to 0, 0. |
| `aim` | Optional. `fixed`, `at_target`, or `tracking`. Defaults to `fixed`. Parsed, not applied yet. |
| `tags` | Optional list of tag names. Any tag is rejected for now. |
| `layers` | Required. At least one layer. |

Pattern-level `duration_frames`, `emission_interval_frames`, `repeat`, and `aim_angle_deg` are no longer allowed. Duration is computed from the layers, and repeat and interval belong to each layer.

Layer fields. Each layer is an object with a `call`:

| Field | Meaning |
|---|---|
| `call` | Required. A shape name with arguments, such as `ring(16count, 120speed, basic_pellet)`, or a pattern name such as `circle_burst`. |
| `start_delay_frames` | Optional. Frames to wait before the layer starts. 0 or more. Defaults to 0. |
| `origin` | Optional `{offset_x, offset_y}`, moving this layer relative to the pattern. |
| `aim` | Optional. Same values as the pattern-level `aim`. Parsed, not applied yet. |
| `rotate_deg`, `mirror_x`, `mirror_y`, `speed_scale` | Optional transforms. Parsed, not applied yet. `speed_scale` must be positive. |
| `repeat` | Optional. How many times the layer fires. At least 1. Defaults to 1. |
| `interval_frames` | Optional. Frames between repeats. 0 or more. Must be above 0 when `repeat` is above 1. |

The `call` text is parsed by `parse_call`:

- A shape call names one primitive, its keyword parameters written as a number followed by the parameter name (`16count`), an optional duration (`5s duration`), and exactly one bullet type name (`basic_pellet`). Keyword parameter names are checked against the primitive's parameter list, and their values against its range rules.
- A pattern reference is a bare name. It takes no brackets, bullet type, or duration.
- The name is looked up as a shape first. If no shape has that name, it is treated as a pattern reference and checked during resolution.

Shapes that require a duration (currently `sine_wave`) are rejected without one.

Shape names available: `ring`, `sector`, `square`, `rectangle`, `line`, and `sine_wave`. Their parameters are listed in the designer guide.

### `upgrades.json`

The `"upgrades"` array. Items sold in the shop.

| Field | Meaning |
|---|---|
| `id`, `display_name`, `description` | Internal name, shop label, and shop text. |
| `kind` | `stat`, `special`, `weapon`, or `life`. |
| `price` | Cost in currency. 0 or more. |
| `max_purchases` | Times it can be bought per run. Defaults to 1. At least 1. |
| `cooldown_frames` | Cooldown for special upgrades. Only allowed when `kind` is `special`, and required then. Must be positive. |
| `effects` | List of effects, each with a `type`. At least one. |
| `rules` | Special behavior names. |

Effect types:

| Type | Fields |
|---|---|
| `stat_change` | `stat`, `amount` |
| `grant_special` | `special` |
| `grant_weapon` | `weapon`, which must exist in `weapons.json` |
| `raise_main_weapon_level` | `amount` |
| `grant_life` | `amount` |

### `waves/*.json`

One file per wave. Each file is a single object.

| Field | Meaning |
|---|---|
| `id` | Unique name. |
| `difficulty` | Integer from 1 to 5. A wave with difficulty 1 is an intro wave: it has one threat type and introduces new enemies. Stage wave pools use this value to order waves and to find the two intro waves. |
| `base_payout` | Currency before the multiplier. 0 or more. |
| `par_seconds` | Clear time that earns full speed factor. Must be positive. |
| `timeout_frames` | The wave ends after this many frames even if enemies remain. Must be positive. |
| `tags` | Special behavior names. |
| `spawns` | List of enemy spawns. |

Each spawn has:

| Field | Meaning |
|---|---|
| `enemy` | Enemy id from `enemies.json`. |
| `start_frame` | Frame at which it appears. At least 0 and below `timeout_frames`. |
| `x`, `y` | Starting position in cells. |
| `script` | The enemy's behavior, as a string of comma-separated commands such as `set_speed(40), fire_pattern(ring), wait(1)`. Stored as text and parsed later by the behavior loader, so syntax errors in it are not caught at load yet. |
| `end_behavior` | Not yet interpreted. Defaults to `exit`. |

### `wave_pools/*.json`

One file per pool. A pool is the set of waves a stage variant can draw from, with a weight per difficulty. Weight 0 means the wave is never picked at that difficulty.

| Field | Meaning |
|---|---|
| `id` | Unique name. Stage variants refer to it through `wave_pool`. |
| `entries` | List of wave entries. |

Each entry:

| Field | Meaning |
|---|---|
| `wave_id` | Wave id from `waves/`. Must exist, and may appear only once in the pool. |
| `weight` | Object with `easy` and `hard` whole numbers, 0 or more. A missing key means 0. |

Each pool needs at least two difficulty-1 waves with weight above 0 at both `easy` and `hard`.

Waves are chosen from a pool and ordered by their `difficulty`, so the stage gets harder over time. The first two picks are always difficulty 1. Selection is declared in `wave_pool.h` but not implemented yet.

### `stages/*.json`

One file per stage. Each file is a single object.

| Field | Meaning |
|---|---|
| `id` | Unique name. |
| `name` | Display name. |
| `background` | Path to the background image. Not checked yet. |
| `image` | Optional. File name of the stage's picture, relative to `Data/textures/`. Shown in its frame on the stage select screen, scaled to fit. Absent or empty means the frame is left blank. A missing file logs a warning and does not stop the game. Not checked at load. |
| `next_stage` | Stage id unlocked when this stage is cleared. Must name a real stage. Bare `null` on the final stage only. |
| `is_start` | True for stage 1. Exactly one stage must have this. |
| `is_final` | True for the final stage. Exactly one stage must have this. Cannot be combined with `is_start`. |
| `variants` | Start and final stages have one variant. Every other stage has two, one `easy` and one `hard`. |
| `cutscene_triggers` | List of cutscene triggers. May be empty. |

Each variant:

| Field | Meaning |
|---|---|
| `difficulty` | `"easy"` or `"hard"`. |
| `wave_pool` | Pool id from `wave_pools/`. |
| `boss` | Boss id. Not checked yet, because bosses are not loaded yet. |
| `min_waves`, `max_waves` | Range the wave count is drawn from. `min_waves` is at least 2. `max_waves` is at least `min_waves`, and the pool needs that many entries with weight above 0 at this difficulty. |
| `requires_no_continue` | Must be `true` for hard variants and `false` for easy variants. |

Each cutscene trigger:

| Field | Meaning |
|---|---|
| `after_wave` | Fires after the wave at this 1-based position in the stage's sequence ends cleared. Must be between 1 and the shortest `min_waves` among the stage's variants. |
| `cutscene` | Cutscene id. Not checked yet, because cutscenes are not loaded yet. |

### Not yet loaded

`endings.json` is loaded. Its fields are not documented here yet, and the ending screen still shows fixed headings ("SECRET ENDING" or "BAD ENDING") rather than the text from the file.

These files are described in the design docs but the loader does not read them yet: `bosses/*.json`, `cutscenes/*.json`, and `map.json`. Stage `boss` and `cutscene` references will be checked against them once they load.
