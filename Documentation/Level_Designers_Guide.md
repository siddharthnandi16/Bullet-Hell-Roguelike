# Level Designer's Guide

This guide explains how to design levels by editing the game's JSON files. It covers waves, enemy behavior, bullet patterns, wave pools, stages, and bosses, with an example for each feature. You don't need to write code.

Some features are not active yet. Each one is marked in the status section (section 10).

---

## 1. The big picture

A run is a sequence of **stages**. Each stage plays a set of **waves** of enemies, then ends with a **boss**. Waves are picked at random each visit from a **wave pool**, so no two visits are identical.

You build a stage from these files:

| Folder or file | What it holds |
|---|---|
| `waves/*.json` | One wave: its enemies, when they appear, and how long the wave lasts |
| `wave_pools/*.json` | The waves a stage can draw from, with a weight for each difficulty |
| `stages/*.json` | The stage: its variants, cutscene points, place in the chain, and start or final status |
| `bosses/*.json` | A boss: its health, its attack states, and when it changes attacks |
| `patterns.json` | Reusable bullet patterns that enemies and bosses can fire |
| `enemies.json` | Enemy bodies (size, look, health, weapons). Covered outside this guide |
| `bullet_types.json` | Bullet appearance and speed. Referenced by name in patterns and scripts |
| `cutscenes/*.json` | Text scenes played at set points. Not built yet |

Work from the inside out: patterns first, then enemy scripts and waves, then wave pools, then bosses, then stages. Each file can only refer to names that already exist, so a typo in a name is reported when the game loads.

---

## 2. Units and conventions

| Thing | Unit |
|---|---|
| Positions and distances | Logic units. The playfield is 384 wide and 448 tall. Position (0, 0) is the top-left corner. |
| Speeds (enemies, bullets) | Logic units per second |
| Angles | Degrees. 0 points right, 90 points down the screen, 180 left, 270 (or -90) up. |
| Time in JSON fields ending in `_frames` | Frames. The game runs at 60 frames per second. |
| Time in scripts (`wait`, `move`, and so on) | Seconds. Converted to frames automatically. |
| Durations in patterns | Written as seconds, for example `5s duration` (300 frames). |
| Health fractions | From 0 to 1. `0.5` means half health. |

---

## 3. Waves

A wave is a timed list of enemy spawns. Each wave is one file in `waves/`.

### 3.1 Wave format

```json
{
  "id": "drones_left_right",
  "difficulty": 1,
  "base_payout": 100,
  "par_seconds": 30.0,
  "timeout_frames": 3600,
  "tags": [],
  "spawns": [
    {
      "enemy": "scout_drone",
      "start_frame": 60,
      "x": 100,
      "y": 80,
      "script": "set_speed(60), move_and_shoot(left, basic_blaster, 2), wait(1), move_and_shoot(right, basic_blaster, 2)",
      "end_behavior": "exit"
    },
    {
      "enemy": "scout_drone",
      "start_frame": 240,
      "x": 290,
      "y": 80,
      "script": "set_speed(60), move_and_shoot(right, basic_blaster, 2), wait(1), move_and_shoot(left, basic_blaster, 2)",
      "end_behavior": "exit"
    }
  ]
}
```

| Field | Meaning |
|---|---|
| `id` | Unique name. Wave pools use it. |
| `difficulty` | Whole number from 1 to 5. `1` marks an **intro wave** (see section 6). Higher numbers are harder. |
| `base_payout` | Currency before the multiplier. 0 or more. |
| `par_seconds` | The clear time the wave is designed around, in seconds. Must be above 0. |
| `timeout_frames` | The wave ends after this many frames even if enemies remain. Must be above 0. |
| `tags` | Special behavior names. Not active yet. Leave as `[]`. |
| `spawns` | The list of enemy spawns. Must be in order of `start_frame`. |

### 3.2 Spawn fields

| Field | Meaning |
|---|---|
| `enemy` | Enemy name from `enemies.json` |
| `start_frame` | Frame at which the enemy appears, counted from the start of the wave. Must be less than `timeout_frames`. |
| `x`, `y` | Starting position in logic units |
| `script` | The enemy's behavior (section 4). May be an empty string `""`, which makes the enemy do nothing. |
| `end_behavior` | `"exit"` (default): the enemy leaves the screen when its script ends. `"loop"`: the script repeats until the enemy is destroyed. |

### 3.3 Rules

- Spawns must be listed in order of `start_frame`. The game stops at the first spawn that isn't due yet, so an out-of-order spawn will appear late.
- A wave is over when all enemies marked as required are gone, or when the timeout is reached.
- The same enemy can appear many times in one wave, and one enemy template can be used with `"exit"` in one spawn and `"loop"` in another.

### 3.4 Timing example

At 60 frames per second:

| Want | Frames |
|---|---|
| Enemy appears after 1 second | `60` |
| Wave lasts 1 minute | `3600` |
| Wave lasts 90 seconds | `5400` |

---

## 4. Enemy scripts

A script is a comma-separated list of commands. The enemy runs them in order, one after another.

```
"set_speed(40), move(down, 2), wait(1), move_and_shoot(left, basic_blaster, 2)"
```

- Commas inside the brackets do not split commands.
- Spaces around commands are fine.
- An empty script is allowed.
- A missing `)`, an empty command (two commas in a row, or a trailing comma), or an unknown command name is reported at load.

### 4.1 Command reference

| Command | Arguments | What it does | Finishes |
|---|---|---|---|
| `set_speed(v)` | speed in units per second, above 0 | Sets the speed for later `move` steps and for leaving the screen | Immediately |
| `move(dir, t)` | direction, seconds above 0 | Moves at the current speed for `t` seconds | After `t` seconds |
| `wait(t)` | seconds above 0 | Does nothing | After `t` seconds |
| `shoot(weapon)` | weapon name | One shot straight down | Immediately |
| `shoot_aimed(weapon)` | weapon name | One shot toward the player's position at that moment | Immediately |
| `move_and_shoot(dir, weapon, t)` | direction, weapon name, seconds above 0 | Moves for `t` seconds, firing straight down repeatedly at the weapon's fire rate | After `t` seconds |
| `fire_pattern(pattern)` | pattern name | Starts a bullet pattern at the enemy's position, facing right (0 degrees) | Immediately |
| `fire_pattern_aimed(pattern)` | pattern name | Starts a bullet pattern at the enemy's position, turned to face the player | Immediately |

Directions can be a word or an angle:

| Word | Angle |
|---|---|
| `right` | 0 |
| `down` | 90 |
| `left` | 180 |
| `up` | 270 |

Any number of degrees also works, for example `move(45, 2)` moves down and to the right.

**Important:**

- The speed starts at zero. A script that moves without `set_speed` won't move. Always set a speed first.
- `shoot`, `shoot_aimed`, and `fire_pattern` happen instantly and don't take time in the script.
- Weapon names come from `weapons.json`. Pattern names come from `patterns.json`.

### 4.2 Examples

Drone that sweeps across the top and shoots as it goes:

```
"set_speed(50), move_and_shoot(right, basic_blaster, 3), move_and_shoot(left, basic_blaster, 3)"
```

Turret that stays put, fires straight down, then aims at the player:

```
"wait(1), shoot(basic_blaster), wait(0.5), shoot_aimed(basic_blaster), wait(0.5), shoot_aimed(basic_blaster)"
```

Enemy that drops down and fires a ring pattern:

```
"set_speed(30), move(down, 2), fire_pattern(ring_burst), wait(1)"
```

Enemy that fires a pattern aimed at the player:

```
"wait(0.5), fire_pattern_aimed(aimed_wall)"
```

### 4.3 Exit and loop behavior

- **`exit`**: after the script's last command, the enemy moves straight down at its current speed (or at 4 units per second if no speed was set) and leaves the screen. Use this for enemies that pass through.
- **`loop`**: the script starts again from the top when it reaches the end. A looping script **must** contain at least one timed command (`move`, `move_and_shoot`, or `wait`), or the game rejects it. Use this for enemies that patrol.

Enemies that leave through the side of the screen are not removed by the exit movement. Design side-exiting enemies to move down, or to leave with a `loop` script that is stopped by the wave timeout.

### 4.4 What happens to patterns when an enemy dies

- A pattern started with `fire_pattern` or `fire_pattern_aimed` stays where it was started. It does **not** follow the enemy.
- If the enemy is destroyed, the pattern stops producing new bullets, but bullets it already fired stay on screen.
- A script can start the same pattern many times. Each one runs separately.

---

## 5. Bullet patterns

A pattern is a reusable set of bullets with a fixed length. Enemies fire them with `fire_pattern`, and bosses fire them from boss states. Patterns live in `patterns.json`.

Examples of patterns: a ring of bullets, a fan, a spiral, a wave of shots that travels sideways.

### 5.1 Pattern file format

```json
{
  "id": "ring_burst",
  "layers": [
    { "call": "ring(16count, 120speed, basic_pellet)" }
  ]
}
```

| Field | Meaning |
|---|---|
| `id` | Unique name. Scripts and other patterns use this name. |
| `origin` | Optional. Moves the whole pattern, for example `{ "offset_x": 0, "offset_y": -20 }`. |
| `layers` | Required. One or more layers. All layers run at the same time, unless delayed. |

### 5.2 Layers

Each layer is either a **shape** or a **reference** to another pattern.

| Layer setting | Default | Meaning |
|---|---|---|
| `call` | (required) | The shape or pattern name, with arguments |
| `start_delay_frames` | 0 | Frames to wait before this layer starts |
| `origin` | none | Moves this layer, for example `{ "offset_x": 40, "offset_y": 0 }` |
| `repeat` | 1 | How many times the layer fires |
| `interval_frames` | 0 | Frames between repeats. Must be above 0 when `repeat` is above 1. |

Example: a ring fired four times, every 20 frames:

```json
{ "call": "ring(12count, 120speed, basic_pellet)", "repeat": 4, "interval_frames": 20 }
```

Example: a ring, then a second ring one second later, offset to the right:

```json
{
  "id": "two_rings",
  "layers": [
    { "call": "ring(12count, 120speed, basic_pellet)" },
    { "call": "ring(12count, 120speed, basic_pellet)",
      "start_delay_frames": 60,
      "origin": { "offset_x": 80, "offset_y": 0 } }
  ]
}
```

### 5.3 Writing a shape call

```
ring(16count, 120speed, basic_pellet)
```

- The shape name comes first: `ring`.
- Inside the brackets, each setting is a number followed by its name: `16count`. A space is optional: `16 count` also works.
- Settings are separated by commas.
- The bullet type is written by name with no number: `basic_pellet`. Every shape needs exactly one bullet type, from `bullet_types.json`.
- Settings you leave out use their defaults.
- Shapes that take a duration also accept `5s duration`.

### 5.4 Shapes

#### `ring`

A circle of bullets, all fired outward.

| Setting | Default | Meaning |
|---|---|---|
| `count` | 12 | Number of bullets |
| `speed` | 120 | Bullet speed |
| `phase_deg` | 0 | Rotates the ring |

#### `sector`

A fan of bullets between two angles.

| Setting | Default | Meaning |
|---|---|---|
| `count` | 5 | Number of bullets |
| `speed` | 120 | Bullet speed |
| `start_deg` | -30 | First angle |
| `end_deg` | 30 | Last angle. A span of 360 or more gives a full ring with no doubled bullet. |

Example, a downward fan: `sector(7count, 100speed, 45start_deg, 135end_deg, basic_pellet)`

#### `square`

Bullets spaced evenly around the edge of a square, each fired outward from the center.

| Setting | Default | Meaning |
|---|---|---|
| `count` | 16 | Number of bullets |
| `half_size` | 40 | Half the width of the square. Must be above 0. |
| `speed` | 120 | Bullet speed |
| `rotation_deg` | 0 | Turns the square |

#### `rectangle`

A grid of bullets that all fire in one direction, like a wall.

| Setting | Default | Meaning |
|---|---|---|
| `columns` | 8 | Bullets across |
| `rows` | 3 | Bullets down |
| `width` | 200 | Width of the grid |
| `height` | 40 | Height of the grid |
| `angle_deg` | 90 | Direction of fire |
| `speed` | 120 | Bullet speed |

Example, a falling wall of bullets: `rectangle(10columns, 2rows, 300width, 20height, 90angle_deg, 100speed, basic_pellet)`

#### `line`

Bullets evenly spaced along a straight line, all firing in one direction.

| Setting | Default | Meaning |
|---|---|---|
| `count` | 9 | Number of bullets |
| `length` | 200 | Length of the line |
| `angle_deg` | 0 | Direction of the line. 0 is horizontal. |
| `fire_deg` | 90 | Direction of fire |
| `speed` | 120 | Bullet speed |

Example, a vertical wall that fires to the right (good for `fire_pattern_aimed`, see 5.6): `line(9count, 200length, 90angle_deg, 0fire_deg, basic_pellet)`

#### `sine_wave`

A moving emitter that travels sideways while bobbing up and down, firing every few frames. **Requires a duration.**

| Setting | Default | Meaning |
|---|---|---|
| `amplitude` | 40 | How far up and down the emitter moves |
| `period_frames` | 120 | Frames for one full up-and-down cycle |
| `emitter_speed` | 60 | How fast the emitter moves sideways. Negative values move it left. |
| `fire_interval_frames` | 6 | Frames between shots |
| `fire_deg` | 90 | Direction of fire |
| `bullet_speed` | 120 | Bullet speed |

Example: `sine_wave(40amplitude, 6fire_interval_frames, basic_pellet, 5s duration)`

Bullets from `sine_wave` move on their own. They do not carry the emitter's motion.

#### Setting limits

- Counts, rows, columns, and frame values must be at least 1.
- Speeds, lengths, and widths cannot be negative.
- `half_size` must be above 0.

### 5.5 Durations and length

- An instant shape such as `ring` fires everything on its first frame. Without a duration it lasts one frame.
- A duration makes a layer last longer, which can make the pattern longer too.
- A pattern's length is worked out for you: the longest of its layers, counting each layer's delay. You never set it.
- A pattern reference (a layer that names another pattern) cannot have a duration or settings. Its length comes from the pattern it calls.

### 5.6 Combining patterns

Once a pattern exists, any other pattern can use it by name:

```json
{
  "id": "spiral_volley",
  "layers": [
    { "call": "ring_burst" },
    { "call": "ring_burst", "start_delay_frames": 30 },
    { "call": "ring_burst", "start_delay_frames": 60 }
  ]
}
```

- Patterns can use patterns that use other patterns. The limit is 8 levels by default, set as `max_pattern_levels` in `tuning.json`.
- A pattern cannot use itself, directly or through others. Loops are rejected.
- A pattern reference does not name a bullet type. Each layer inside it uses its own.

### 5.7 Aiming patterns

- `fire_pattern` fires a pattern facing right (0 degrees).
- `fire_pattern_aimed` turns the whole pattern toward the player when it starts. The turn is fixed at that moment and does not track the player afterwards.
- A pattern built to fire **down** (the default) will fire 90 degrees away from the player when aimed. To make a pattern work with `fire_pattern_aimed`, author its bullets to fire along 0 degrees. For example, a vertical wall: `line(9count, 200length, 90angle_deg, 0fire_deg, basic_pellet)`.
- The same pattern used with `fire_pattern` fires right, so use separate patterns for aimed and fixed attacks if you need both.

### 5.8 Bullet types

Every shape names a bullet type from `bullet_types.json`. Different layers in one pattern can use different bullet types. A typo in the name is reported at load.

---

## 6. Wave pools

A wave pool is the list of waves a stage can draw from, with a weight for each difficulty.

```json
{
  "id": "placeholder_pool",
  "entries": [
    { "wave_id": "drones_left_right", "weight": { "easy": 1, "hard": 1 } },
    { "wave_id": "turrets_single",    "weight": { "easy": 1, "hard": 1 } },
    { "wave_id": "drones_and_turrets","weight": { "easy": 2, "hard": 1 } },
    { "wave_id": "siren_swarm",       "weight": { "easy": 0, "hard": 3 } }
  ]
}
```

- **Weight** controls how likely a wave is to be picked. Higher means more likely.
- **Weight 0** means the wave is never picked at that difficulty. In the example, `siren_swarm` never appears on easy.
- **No repeats.** A wave cannot appear twice in one visit, so each wave is listed only once per pool.

### 6.1 Intro waves

Waves with `difficulty: 1` are **intro waves**. Each stage opens with two intro waves, then mixes in harder ones, so players meet new enemies gently.

Each pool must have **at least two intro waves with weight above 0 on easy, and at least two with weight above 0 on hard**. Otherwise the pool is rejected.

### 6.2 Size rule

A stage variant's `max_waves` cannot be more than the number of waves in its pool with weight above 0 at that difficulty. In the example above, the pool has at most four waves on hard, so a hard variant can have up to four waves. Add waves to the pool if you need more.

---

## 7. Stages

A stage is one place in the run. It has a set of waves and ends with a boss.

### 7.1 Stage types

| Type | How many | Variants | Notes |
|---|---|---|---|
| Start stage | Exactly one | One | Stage 1. Unlocked at the start of every run. |
| Final stage | Exactly one | One | Ends in the ending, not the shop. |
| Normal stage | Everything else | Two: one easy, one hard | |

A stage cannot be both start and final.

### 7.2 Stage format

```json
{
  "id": "stage_01",
  "name": "Placeholder Start",
  "background": "backgrounds/placeholder.png",
  "image": "stage_01.png",
  "is_start": true,
  "is_final": false,
  "next_stage": "stage_02",
  "variants": [
    {
      "difficulty": "easy",
      "wave_pool": "placeholder_pool",
      "boss": "placeholder_boss",
      "min_waves": 2,
      "max_waves": 2,
      "requires_no_continue": false
    }
  ],
  "cutscene_triggers": []
}
```

| Field | Meaning |
|---|---|
| `id` | Unique name |
| `name` | Name shown to the player |
| `background` | Background image path |
| `image` | Optional. Picture file in `Data/textures/`, shown in the stage's frame on the stage select screen. Leave it out for a blank frame. |
| `is_start`, `is_final` | Mark the start and final stages. Exactly one of each in the whole game. |
| `next_stage` | The stage unlocked when this one is cleared. The final stage uses bare `null`, with no quotation marks. |
| `variants` | One for start and final stages, two for normal stages |
| `cutscene_triggers` | Cutscene points (section 7.4). May be empty. |

### 7.3 Variants

Each variant is one way to play the stage.

| Field | Meaning |
|---|---|
| `difficulty` | `"easy"` or `"hard"` |
| `wave_pool` | The wave pool to draw from |
| `boss` | The boss fought at the end of the stage (section 8) |
| `min_waves`, `max_waves` | Each visit draws a wave count in this range. `min_waves` must be at least 2, and `max_waves` at least `min_waves`. |
| `requires_no_continue` | `true` for hard, `false` for easy. Hard variants can only be played in a run that has used no continues. |

Both difficulties of a normal stage lead to the same next stage. Difficulty changes the waves and the continue lock, not the path.

Example, a stage with an easy and a hard variant:

```json
"variants": [
  { "difficulty": "easy", "wave_pool": "stage_02_pool", "boss": "stage_02_boss",
    "min_waves": 4, "max_waves": 6, "requires_no_continue": false },
  { "difficulty": "hard", "wave_pool": "stage_02_pool", "boss": "stage_02_boss_hard",
    "min_waves": 6, "max_waves": 8, "requires_no_continue": true }
]
```

### 7.4 Cutscene points

A cutscene point plays at the end of a numbered wave in this visit's sequence.

```json
"cutscene_triggers": [
  { "after_wave": 3, "cutscene": "siren_intro" }
]
```

- The cutscene plays after wave 3 ends, whether the wave was cleared or ran out of time.
- The number must be between 1 and the shortest `min_waves` among the stage's variants. This guarantees the point is reached on every visit.
- Gameplay pauses while the cutscene plays, then the next wave starts.
- Cutscenes are not built yet. Cutscene ids are stored but not played.

### 7.5 The stage chain

Stages form one chain from the start stage to the final stage through `next_stage`:

```
stage_01 -> stage_02 -> stage_03 -> final_stage (next_stage: null)
```

Rules:

- The chain must reach the final stage with no loops.
- Every stage that is not final must name a real stage.
- A stage the chain never reaches gives a warning. It loads, but no player can ever unlock it.
- The stage select screen lays stages out in chain order, so the chain also sets the on-screen layout.

### 7.6 Stage picture

```json
"image": "stage_01.png"
```

- The file lives in `Data/textures/`. Write only the file name, relative to that folder.
- The picture is scaled to fit the frame and keeps its proportions.
- A missing file is not an error. The frame stays blank and the game shows a warning.

---

## 8. Bosses

A boss is the fight at the end of each stage. It is a state machine: the boss moves through **states**, each running its own script, and **transitions** move it between states when a condition is met.

Boss files live in `bosses/*.json`. The `id` is what stages refer to, not the file name.

### 8.1 Boss format

```json
{
  "id": "example_boss",
  "concept": "Placeholder: a swarm that splits and reforms",
  "portrait": "textures/portraits/example_boss.png",
  "body_enemy": "scout_drone",
  "start_x": 192,
  "start_y": 100,
  "max_health": 300,
  "clear_bonus": 500,
  "start_state": "opening",
  "states": [ ... ]
}
```

| Field | Meaning |
|---|---|
| `id` | Unique name. Stages refer to it. |
| `concept` | Design note only. Not used by the game. |
| `portrait` | Portrait image path, shown in the boss UI |
| `body_enemy` | Enemy from `enemies.json` that the boss uses for its body. Sets size, look, and weapons. |
| `start_x`, `start_y` | Where the boss appears, in logic units |
| `max_health` | Starting health. Must be above 0. Health thresholds are measured against this. |
| `clear_bonus` | Currency paid when the fight ends, by defeat or by a timeout on the final spell. 0 or more. |
| `start_state` | The state the fight begins in |
| `states` | One or more states |

### 8.2 States

```json
{
  "id": "spell_one",
  "kind": "spell",
  "end_behavior": "loop",
  "capture_bonus": 200,
  "script": "set_speed(30), move(left, 1), move(right, 1), fire_pattern_aimed(aimed_wall), wait(1.5)",
  "transitions": [
    { "when": "health", "at_or_below": 0.5, "to": "final_spell" },
    { "when": "timer", "frames": 3600, "to": "final_spell" }
  ]
}
```

| Field | Meaning |
|---|---|
| `id` | Unique within the boss. `"end"` is reserved. |
| `kind` | `"plain"` or `"spell"`. Only spells can earn a capture bonus. |
| `end_behavior` | `"loop"`: the script repeats. `"hold"`: the boss stays on the last command and does nothing more. |
| `script` | The same commands as enemy scripts (section 4). |
| `capture_bonus` | Required on spells, not allowed on plain states. 0 or more. |
| `transitions` | Checked in order. The first one whose condition holds wins. |

**Speed carries over.** The boss's speed is not reset when it changes state. Start each state with a `set_speed` so the boss moves as you intend.

**Hold behavior.** Use `"hold"` on a state that should freeze the boss after its script finishes, for example while waiting for the player to hit a threshold. Otherwise use `"loop"`.

### 8.3 Transitions

Health transition: fires when health is at or below a fraction of `max_health`.

```json
{ "when": "health", "at_or_below": 0.5, "to": "next_state" }
```

Timer transition: fires after a number of frames in the current state.

```json
{ "when": "timer", "frames": 1800, "to": "next_state" }
```

| Field | Used with | Meaning |
|---|---|---|
| `when` | always | `"health"` or `"timer"` |
| `at_or_below` | `health` only | Health fraction from 0 to 1 |
| `frames` | `timer` only | Frames in the state. Must be above 0. |
| `to` | always | A state id, or `"end"` to finish the fight |

A health transition cannot have `frames`, and a timer transition cannot have `at_or_below`.

**Timing note:** a transition does not fire on the very first frame of a new state. This stops one big hit from skipping several states at once.

### 8.4 Structure rules

- The **last state must be a spell**. A boss always finishes on a spell.
- Only the last state may transition to `"end"`.
- Every state must be reachable from `start_state` through the transitions.
- Spells need `capture_bonus`. Plain states must not have one.
- Every state's script must follow the script rules in section 4, including the rule that a looping script needs a timed command.

### 8.5 Spell capture

A spell can be **captured** for its `capture_bonus`. A spell is captured only if all of these are true:

- It ends because health reached its threshold, not because the timer ran out.
- The player used no bomb during that spell.
- The player lost no life during that spell.

A timer end never captures. A defeat never captures.

### 8.6 Screen clears

When a spell ends, every bullet and pattern on screen is cleared. Use this as a visual reset between spells.

### 8.7 Defeat and timeouts

- Defeating the boss in any state ends the fight immediately, including in the middle of a spell. That spell is not captured.
- A timeout on the final spell, meaning its timer transition to `"end"` fires, ends the fight in the same way as a defeat. The stage clears and the clear bonus is paid.

### 8.8 Example boss

A three-state boss: an opening that moves and shoots, a first spell, and a final spell.

```json
{
  "id": "example_boss",
  "concept": "Placeholder",
  "portrait": "textures/portraits/example_boss.png",
  "body_enemy": "scout_drone",
  "start_x": 192,
  "start_y": 100,
  "max_health": 300,
  "clear_bonus": 500,
  "start_state": "opening",
  "states": [
    {
      "id": "opening",
      "kind": "plain",
      "end_behavior": "loop",
      "script": "set_speed(40), move(left, 2), shoot_aimed(basic_blaster), move(right, 2), shoot_aimed(basic_blaster)",
      "transitions": [
        { "when": "timer", "frames": 1800, "to": "spell_one" }
      ]
    },
    {
      "id": "spell_one",
      "kind": "spell",
      "end_behavior": "loop",
      "capture_bonus": 200,
      "script": "set_speed(30), move(left, 1), move(right, 1), fire_pattern_aimed(aimed_wall), wait(1.5)",
      "transitions": [
        { "when": "health", "at_or_below": 0.5, "to": "final_spell" },
        { "when": "timer", "frames": 3600, "to": "final_spell" }
      ]
    },
    {
      "id": "final_spell",
      "kind": "spell",
      "end_behavior": "loop",
      "capture_bonus": 500,
      "script": "set_speed(40), move(left, 1.5), move(right, 1.5), fire_pattern(ring_burst), wait(1)",
      "transitions": [
        { "when": "timer", "frames": 5400, "to": "end" }
      ]
    }
  ]
}
```

In this example:

- The opening ends after 30 seconds and starts the first spell.
- The first spell is captured if the player brings health to half without a bomb or a lost life. It also moves on to the final spell after 60 seconds if it isn't captured.
- The final spell lasts 90 seconds. If the player survives it, the fight ends and the stage clears.
- Defeating the boss at any point ends the fight.

---

## 9. Progression and the player's run

This section explains how your stage design plays out for the player. You don't edit these rules in the JSON, but your design depends on them.

### 9.1 Unlocking

- The start stage is open at the start of every run.
- Clearing a stage unlocks its `next_stage` for the rest of the run.
- A run that ends without clearing a stage unlocks nothing.
- Practice mode (planned) unlocks nothing.

### 9.2 Replays

A cleared stage can be played again in the same run.

- A replay costs one life, and the game asks for confirmation first.
- A replay needs at least two lives. With fewer, the stage shows "Not enough lives".
- A replay unlocks nothing new.
- A replay counts as the most recent clear. This matters for endings and for the stage select line.

This stops players from farming easy stages for currency.

### 9.3 Stage select

The stage select screen shows the chain from left to right, in `next_stage` order.

- The start stage and final stage each have one large frame. Every other stage has two frames: hard above easy.
- A line joins the stage just cleared to the frame under the cursor. Red goes to hard, blue to easy. On the final stage, the line takes the colour of the difficulty played before it.
- Each frame is either open or greyed out. The status box shows why:

| Shown as | Status box text |
|---|---|
| Open | "Stage unlocked" |
| Open, marked as a replay | "Stage unlocked" |
| Greyed out, not reached | "Not reached yet" |
| Greyed out, hard frame after a continue | "Continue used this run" |
| Greyed out, replay with too few lives | "Not enough lives" |

Greyed-out frames can be selected to read their reason, but they do not start.

Controls: arrow keys or WASD move the cursor. Left and right follow the chain. Up and down switch between hard and easy. Enter starts the stage. Escape asks whether to leave the run.

### 9.4 After a stage

| | Non-final stage | Final stage |
|---|---|---|
| **Real run** | Results, then shop, then stage select | Results, then ending |
| **Practice** (planned) | Results, then stage select. No shop. | Results, then ending, then stage select |

### 9.5 Endings

- **Secret ending:** the stage before the final stage was played on hard, and the whole run used no continues (a 1CC, one credit clear).
- **Bad ending:** every other case.

The stage before the final stage is the most recent clear, so replays count. Replaying an easy stage right before the final stage gives the bad ending.

Practice always gives the bad ending.

### 9.6 The shop

The shop opens after each non-final stage in a real run.

- It offers up to 8 upgrades, chosen at random from those the run doesn't own yet.
- The player can buy one upgrade per visit.
- Upgrades not bought can appear again on a later visit.

Upgrade definitions are not covered in this guide.

---

## 10. Feature status

| Feature | Status |
|---|---|
| Shapes: `ring`, `sector`, `square`, `rectangle`, `line`, `sine_wave` | Active |
| Shape settings with defaults | Active |
| Bullet type per shape | Active |
| Pattern references and nesting | Active |
| Automatic pattern length | Active |
| `start_delay_frames`, `origin`, `repeat`, `interval_frames` | Active |
| `5s duration` | Active |
| Enemy script commands (section 4) | Active |
| `fire_pattern` and `fire_pattern_aimed` | Active |
| Waves, wave pools, and stage chain | Active |
| Stage picture (`image`) | Active |
| Replays and lives cost | Active |
| Bosses: states, transitions, spell capture, defeat, clear bonus | Active, but still in progress. Remaining: contact damage from the boss body; cutscenes during boss fights; bomb interaction (bombs are not built yet); checking boss names in stage files on load; checking portrait paths on load. Until the last two land, check boss names and portrait paths by hand. |
| Rotation (`rotate_deg`) | Not active yet |
| Mirror (`mirror_x`, `mirror_y`) | Not active yet |
| Speed scale (`speed_scale`) | Not active yet |
| Aim settings (`aim`, pattern-level or layer-level) | Not active yet. Bullets fire along their set angles. |
| Tags on waves and patterns | Not active. Leave `tags` empty. |
| Enemies ending their patterns when they die | Not active yet. Patterns run until their length is up. |
| Bomb and screen-clear effects (outside boss spells) | Not active yet |
| Cutscenes | Not built. Cutscene ids are stored and ignored. |
| Timed-out waves triggering cutscenes | Not built |
| Continues | Not built. The continue lock never turns on. |
| Lives reaching zero | Not built. The run continues at zero lives. |
| Currency and shop purchases | Not built. Only free items can be bought. |
| Shop screen | Placeholder |
| Results and ending screens | Placeholder text. The ending does not yet show text from `endings.json`. |
| Practice mode | Planned, not reachable from the title screen |
| Saving progress and suspend | Not built |

---

## 11. Quick-start: building a stage

1. **Patterns.** Add the bullet patterns you need to `patterns.json`. Start with one or two.
2. **Enemy scripts and waves.** Create wave files in `waves/`. Give each spawn an enemy, a start frame, a position, and a script.
3. **Wave pool.** Create a pool in `wave_pools/`. List your waves with weights. Make sure there are at least two intro waves (difficulty 1) with weight above 0 on both easy and hard.
4. **Boss.** Create a boss file in `bosses/`. Make the last state a spell with a `capture_bonus`, and make sure every state is reachable.
5. **Stage.** Create the stage file in `stages/`. Add two variants (easy and hard), point them at the pool and boss, set the wave count range, and set `next_stage`.
6. **Check the chain.** Make sure the new stage is reachable from the start stage and leads on to the final stage.
7. **Run the checklist** (section 12) and test.

---

## 12. Checklists

### Patterns
- [ ] The `id` is unique.
- [ ] Every shape has its brackets and exactly one bullet type.
- [ ] The bullet type exists in `bullet_types.json`.
- [ ] Every `sine_wave` has a duration.
- [ ] Setting names match section 5.4.
- [ ] Any repeating layer has `interval_frames` above 0.
- [ ] No pattern refers back to itself.
- [ ] No feature from the "Not active yet" list is relied on.

### Enemy scripts and waves
- [ ] Each wave has a difficulty from 1 to 5.
- [ ] Every enemy named exists in `enemies.json`.
- [ ] Spawns are listed in order of `start_frame`.
- [ ] Every `start_frame` is less than `timeout_frames`.
- [ ] A speed is set before any `move`.
- [ ] Every looping script has a timed command.
- [ ] Every weapon and pattern named in a script exists.
- [ ] The wave's timeout is long enough for its enemies to appear and be dealt with.

### Wave pools
- [ ] At least two intro waves with weight above 0 on easy.
- [ ] At least two intro waves with weight above 0 on hard.
- [ ] No wave is listed twice.
- [ ] Each variant's `max_waves` is no more than the eligible waves for its difficulty.

### Bosses
- [ ] The boss id is spelled the same in the stage file.
- [ ] `start_state` names a real state.
- [ ] The last state is a spell.
- [ ] Only the last state transitions to `"end"`.
- [ ] Every state is reachable from `start_state`.
- [ ] Every spell has `capture_bonus`, and no plain state has one.
- [ ] Health thresholds are between 0 and 1.
- [ ] `body_enemy` exists in `enemies.json`.

### Stages
- [ ] Exactly one start stage and exactly one final stage in the whole game.
- [ ] Start and final stages have one variant. Other stages have one easy and one hard.
- [ ] Hard variants have `requires_no_continue` set to true. Easy variants have it set to false.
- [ ] `min_waves` is at least 2, and `max_waves` is at least `min_waves`.
- [ ] Every cutscene point is between 1 and the shortest `min_waves`.
- [ ] Every non-final stage has a `next_stage` that names a real stage.
- [ ] The final stage has `next_stage` set to bare `null`.
- [ ] Following `next_stage` from the start stage reaches the final stage with no loops.
- [ ] No stage is unreachable.
- [ ] Picture file names are spelled correctly.

---

## 13. Common errors

The game reports the file and the key for each error. Expect these messages.

| Message contains | Meaning | Fix |
|---|---|---|
| `missing key 'x'` | A required field is missing | Add the field |
| `unknown key` or `has no parameter 'x'` | A name is misspelled, or not valid for that shape or file | Check the spelling against this guide |
| `unknown bullet type 'x'` | Bullet name not in `bullet_types.json` | Check the spelling |
| `unknown shape or pattern 'x'` | Pattern name not found | Check the spelling, or create the pattern first |
| `needs a duration` | `sine_wave` has no duration | Add `5s duration` |
| `is a pattern and takes no arguments or duration` | A pattern reference has brackets, a bullet type, or a duration | Remove them |
| `needs arguments` | A shape call has no brackets | Add brackets and a bullet type, for example `ring(basic_pellet)` |
| `refers back to itself` | A pattern uses itself, directly or through others | Remove one link |
| `nests N levels; the limit is 8` | Nesting is too deep | Simplify the nesting |
| `duplicate id` | Two entries share an id | Rename one |
| `needs interval_frames above 0` | A repeating layer has no gap | Set `interval_frames` above 0 |
| `must be at least 1`, `must be positive` | A value is out of range | Check the limits in section 5.4 |
| `unknown enemy`, `unknown weapon`, `unknown pattern` in a script | A name in a script doesn't exist | Check the name |
| `loop script has no timed command` | A looping script has no `move`, `move_and_shoot`, or `wait` | Add a timed command |
| `needs at least two intro waves` | A pool lacks two difficulty-1 waves with weight above 0 on easy or hard | Add waves or raise weights |
| `listed twice` | A wave appears twice in one pool | Remove the duplicate |
| `fewer waves with weight > 0 than max_waves` | `max_waves` is larger than the eligible waves | Lower `max_waves` or add waves |
| `must be at least 2` | `min_waves` is below 2 | Set it to 2 or more |
| `hard variants must require no continue` | A hard variant has `requires_no_continue` false | Set it to true |
| `exactly one start stage` / `exactly one final stage` | Wrong count of start or final stages | Mark exactly one of each |
| `start and final stages need exactly 1 variant` | A start or final stage has two variants | Keep one |
| `this stage needs exactly 2 variants` | A normal stage has one variant | Add the missing difficulty |
| `unknown wave` / `unknown wave pool` | An id is misspelled or the file is missing | Check the name and the file |
| `does not name a stage` | `next_stage` names a stage that doesn't exist | Check the spelling, or create the stage |
| `only the final stage may have next_stage null` | A normal stage has `null` | Name the next stage |
| `the final stage must have next_stage null` | The final stage names another stage | Set it to bare `null` |
| `next_stage must not be empty` | `next_stage` is `""` | Name a stage, or use `null` on the final stage |
| `progression loops back to` | The chain returns to an earlier stage | Remove one link |
| `not on the progression` (warning) | A stage can never be unlocked | Point an earlier `next_stage` at it, or remove it |

---

## 14. Not built yet

These affect what you can test:

- **Cutscenes.** Cutscene points are stored but nothing plays them. Timed-out waves don't trigger them.
- **Endings text.** The ending screen shows fixed headings, not the text in `endings.json`.
- **Continues and run over.** No run can use a continue, so the hard lock is never on. Lives at zero don't end the run.
- **Currency and shop purchases.** The shop can't charge for items yet.
- **Shop and results screens.** These are placeholders.
- **Practice mode.** Planned, with its own title button. Not reachable yet.
- **Saving progress.** Unlocks and clears are lost when a run ends. Saving and suspend are not built.
