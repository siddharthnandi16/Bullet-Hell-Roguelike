# Pattern Designer Guide

This guide is for building bullet patterns in `Data/patterns.json`. You don't need to write code. You describe patterns by combining shapes, and the game plays them.

Some features described here are not active yet. Each one is marked in the status table in section 8.

## 1. What a pattern is

A pattern is a set of bullets that an enemy fires, with a fixed length. Examples are a ring of bullets, a spiral, or a wave of shots that moves across the screen.

A pattern is made of **layers**. Each layer is one shape, or a reference to another pattern. All layers run at the same time, and a layer can start later than the others using a delay. Because patterns can contain other patterns, you can build complex attacks from small parts.

## 2. Units

| Thing | Unit |
|---|---|
| Positions and distances | Logic units. The playfield is about 384 wide and 448 tall. |
| Bullet speed | Logic units per second |
| Angles | Degrees. 0 points right. 90 points down the screen. |
| Time | Frames in JSON fields named `_frames`. The game runs at 60 frames per second. |
| Seconds | Only in a duration, written as `5s duration`. That is 300 frames. |

## 3. The file

`Data/patterns.json` has one list called `patterns`. Each entry looks like this:

```json
{
  "id": "circle_burst",
  "layers": [
    { "call": "ring(16count, 120speed, basic_pellet)" }
  ]
}
```

- **`id`** is the pattern's name. It must be unique. Enemies and other patterns use this name to refer to it.
- **`layers`** is the list of layers. There must be at least one.
- **`origin`** (optional) moves the whole pattern by an offset, for example `{ "offset_x": 0, "offset_y": -20 }`.

The file is checked when the game loads. If something is wrong, the game stops and names the file and the key. Section 9 explains the common messages.

## 4. Writing a call

Each layer has a `call`. It's a shape or a pattern name, followed by its arguments in brackets.

### Shapes

```
ring(16count, 120speed, basic_pellet)
```

- The shape name comes first: `ring`.
- Inside the brackets, write each parameter as a number followed by its name: `16count`. A space between them is optional: `16 count` also works.
- Parameters are separated by commas.
- The bullet type is written by name, with no number: `basic_pellet`. Every shape needs exactly one bullet type.
- Any parameter you leave out uses its default value.
- Shapes marked as needing a duration also take `5s duration`.

### Pattern references

```
circle_burst
```

- Write the name of another pattern with no brackets.
- A pattern reference cannot take arguments, bullet types, or a duration. Its length comes from the pattern it calls.

### Duration

```
sine_wave(40amplitude, 6fire_interval_frames, basic_pellet, 5s duration)
```

- Write `5s duration`, `2.5s duration`, and so on.
- A duration is the time the layer runs.
- Instant shapes such as `ring` fire everything on their first frame. Without a duration they last one frame. A duration makes the layer last longer, which can make the whole pattern longer.
- `sine_wave` needs a duration. The game rejects it without one.
- A pattern reference cannot have a duration.

## 5. Shapes and their parameters

Defaults are used when you don't write a parameter.

### `ring`

A circle of bullets, all fired outward from the origin.

| Parameter | Default | Meaning |
|---|---|---|
| `count` | 12 | Number of bullets |
| `speed` | 120 | Bullet speed |
| `phase_deg` | 0 | Rotates the ring |

### `sector`

A fan of bullets spread between two angles.

| Parameter | Default | Meaning |
|---|---|---|
| `count` | 5 | Number of bullets |
| `speed` | 120 | Bullet speed |
| `start_deg` | -30 | First angle |
| `end_deg` | 30 | Last angle. A span of 360 or more gives a full ring with no doubled bullet. |

### `square`

Bullets spaced evenly around the edge of a square, each fired outward from the center.

| Parameter | Default | Meaning |
|---|---|---|
| `count` | 16 | Number of bullets |
| `half_size` | 40 | Half the width of the square. The full width is twice this. |
| `speed` | 120 | Bullet speed |
| `rotation_deg` | 0 | Turns the square |

### `rectangle`

A grid of bullets that all fire in one direction, like a wall.

| Parameter | Default | Meaning |
|---|---|---|
| `columns` | 8 | Bullets across |
| `rows` | 3 | Bullets down |
| `width` | 200 | Width of the grid |
| `height` | 40 | Height of the grid |
| `angle_deg` | 90 | Direction of fire |
| `speed` | 120 | Bullet speed |

### `line`

Bullets evenly spaced along a straight line, all firing in one direction.

| Parameter | Default | Meaning |
|---|---|---|
| `count` | 9 | Number of bullets |
| `length` | 200 | Length of the line |
| `angle_deg` | 0 | Direction of the line. 0 is horizontal. |
| `fire_deg` | 90 | Direction of fire |
| `speed` | 120 | Bullet speed |

### `sine_wave`

A moving emitter that travels sideways while it bobs up and down. It fires a bullet every few frames. **Needs a duration.**

| Parameter | Default | Meaning |
|---|---|---|
| `amplitude` | 40 | How far up and down the emitter moves |
| `period_frames` | 120 | Frames for one full up-and-down cycle |
| `emitter_speed` | 60 | How fast the emitter moves sideways |
| `fire_interval_frames` | 6 | Frames between shots |
| `fire_deg` | 90 | Direction of fire |
| `bullet_speed` | 120 | Bullet speed |

Bullets from `sine_wave` move on their own. They don't take the emitter's motion.

### Limits

Parameters have rules that the game checks:

- Counts, rows, columns, and frame values must be at least 1.
- Speeds, lengths, and widths can't be negative.
- `half_size` must be above 0.

If a value breaks a rule, the game names the shape and says what's wrong.

## 6. Layer settings

These go next to `call` in a layer.

| Setting | Default | Meaning |
|---|---|---|
| `start_delay_frames` | 0 | Frames to wait before this layer starts |
| `origin` | none | Moves this layer, for example `{ "offset_x": 40, "offset_y": 0 }` |
| `repeat` | 1 | How many times the layer fires |
| `interval_frames` | 0 | Frames between repeats. Must be above 0 when `repeat` is above 1. |

Example: a ring fired four times, every 20 frames:

```json
{ "call": "ring(12count, 120speed, basic_pellet)", "repeat": 4, "interval_frames": 20 }
```

Example: a pattern that fires a ring, then another ring a second later, offset to the right:

```json
{
  "id": "two_rings",
  "layers": [
    { "call": "ring(12count, 120speed, basic_pellet)" },
    { "call": "ring(12count, 120speed, basic_pellet)", "start_delay_frames": 60,
      "origin": { "offset_x": 80, "offset_y": 0 } }
  ]
}
```

The settings `rotate_deg`, `mirror_x`, `mirror_y`, `speed_scale`, and `aim` are accepted by the file but **not active yet** (section 8). You can write them now, and they will start working when they are added.

## 7. Building complex patterns

### Combining patterns

Once a pattern exists, any other pattern can use it by name:

```json
{
  "id": "spiral_volley",
  "layers": [
    { "call": "circle_burst" },
    { "call": "circle_burst", "start_delay_frames": 30 },
    { "call": "circle_burst", "start_delay_frames": 60 }
  ]
}
```

A pattern can use patterns that use other patterns. This is called nesting. Each level of nesting adds one to the count. The limit is set in `Data/tuning.json` as `max_pattern_levels`, which is 8 by default. A pattern that goes deeper is rejected.

### Length

- A layer's length is its duration (or 1 frame for an instant shape), plus the gaps from `repeat`.
- A pattern's length is the longest of its layers, counting each layer's `start_delay_frames`.
- You don't set a pattern's length. The game works it out.

### Loops are not allowed

A pattern cannot use itself, directly or through other patterns. For example, if `A` uses `B` and `B` uses `A`, the game rejects both.

### Bullet types

Every shape layer names a bullet type from `Data/bullet_types.json`. Different layers in the same pattern can use different bullet types. Pattern references don't name a bullet type. Each layer inside them uses its own.

If a bullet type name doesn't exist, the game reports `unknown bullet type`. Check the spelling against `bullet_types.json`.

## 8. What is active now

| Feature | Status |
|---|---|
| Shapes: `ring`, `sector`, `square`, `rectangle`, `line`, `sine_wave` | Active |
| Parameter overrides with defaults | Active |
| Bullet type per shape | Active |
| Pattern references and nesting | Active |
| Automatic length | Active |
| `start_delay_frames`, `origin`, `repeat`, `interval_frames` | Active |
| `5s duration` | Active |
| Rotation (`rotate_deg`) | Not active yet |
| Mirror (`mirror_x`, `mirror_y`) | Not active yet |
| Speed scale (`speed_scale`) | Not active yet |
| Aim (`aim`, pattern-level or layer-level) | Not active yet. Bullets fire along their set angles only. |
| Tags | Not active. Any tag is rejected for now. |
| Enemies ending their patterns when they die | Not active yet. Patterns run until their length is up. |
| Bomb and screen-clear effects | Not active yet |
| Warning for patterns that create too many bullets | Not active yet. Designers should keep counts modest. |

Names from older notes, such as `ring` with `radius` or `square` with `side`, are not supported. Use the parameter names in section 5.

## 9. Error messages

The game names the file, the pattern position, and the problem. Common messages:

| Message contains | What to do |
|---|---|
| `missing key 'x'` | A required setting is missing. Add it. |
| `unknown key` or `has no parameter 'x'` | The name is misspelled or not valid for that shape. Check section 5. |
| `unknown bullet type 'x'` | Check the name against `bullet_types.json`. |
| `unknown shape or pattern 'x'` | Check the name, or create the pattern first. |
| `needs a duration` | Add `5s duration` to `sine_wave`. |
| `is a pattern and takes no arguments or duration` | Remove the brackets, bullet type, or duration from the pattern reference. |
| `needs arguments` | Add the brackets and at least the bullet type, for example `ring(basic_pellet)`. |
| `refers back to itself` | A pattern uses itself, directly or through others. Remove one link. |
| `nests N levels; the limit is 8` | Simplify the nesting, or ask a programmer to raise the limit. |
| `duplicate id` | Two patterns have the same `id`. Rename one. |
| `needs interval_frames above 0` | A repeating layer needs a gap between repeats. |
| `must be at least 1`, `must be positive` | The value is out of range. Check section 5. |

## 10. Checklist before testing

1. The `id` is unique.
2. Every shape has its brackets and exactly one bullet type.
3. The bullet type exists in `bullet_types.json`.
4. Every `sine_wave` has a duration.
5. Parameter names match section 5.
6. Any repeating layer has `interval_frames` above 0.
7. No pattern refers back to itself.
8. Nothing uses a feature from the "Not active yet" list and expects it to work.
