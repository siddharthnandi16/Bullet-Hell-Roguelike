# Object Designer's Guide

This guide is for anyone creating the things that appear in the game: ships, enemies, weapons, bullets, shop upgrades, colours, and the balance numbers that tie them together. You edit simple text files to make these changes. You don't need to write code.

Some parts of the game are still being built. Each one is marked in section 10.

---

## 1. The objects at a glance

| Object | What it is | File |
|---|---|---|
| **Ship** | The craft the player flies | `ships.json` |
| **Enemy** | Something that attacks the player | `enemies.json` |
| **Weapon** | A gun that fires bullets | `weapons.json` |
| **Bullet type** | The look and behaviour of one kind of bullet | `bullet_types.json` |
| **Upgrade** | An item the player can buy in the shop | `upgrades.json` |
| **Colour** | A named colour used by everything else | `palette.json` |
| **Balance settings** | Game-wide numbers, such as lives and shop size | `tuning.json` |

Other files, such as waves, stages, bullet patterns, and bosses, are covered in the Level Designer's Guide and the pattern guide.

---

## 2. How the objects connect

Think of the objects as a chain, where each one points to the next:

```
Colour  ->  Bullet type  ->  Weapon  ->  Ship or Enemy
                                  ^
                                  |
                              Upgrade (can give the player a weapon)
```

- A **colour** is used by bullet types and enemies.
- A **bullet type** is what a weapon fires.
- A **weapon** is what a ship or an enemy uses to shoot.
- An **upgrade** can hand the player a new weapon, or improve the one they have.

**The rule of the chain:** to use a name, the thing it names must already exist. For example, a weapon can only fire a bullet type that is in the bullet file, and an enemy can only use a colour that is in the colour file. If you misspell a name, the game will tell you when it starts.

---

## 3. Colours (palette)

The colour file gives each colour a name. Everything else refers to colours by these names, so you can change how the whole game looks by editing this one file.

```json
{
  "white": [255, 255, 255],
  "red": [230, 60, 60],
  "cyan": [80, 220, 255, 200]
}
```

- Each colour is three numbers for red, green, and blue, from 0 to 255.
- A fourth number is optional. It sets transparency, where 0 is invisible and 255 is solid.
- To recolour a bullet or enemy, change the colour it names, or change the numbers behind that name.

---

## 4. Balance settings (tuning)

These are game-wide numbers. There is one set for the whole game.

| Setting | What it controls | Limits |
|---|---|---|
| `max_lives` | Lives a ship starts with | Whole number |
| `continues` | Continues available per run | 0 or more |
| `bombs_start` | Bombs at the start of a run | Cannot be more than `bombs_max` |
| `bombs_max` | The most bombs a player can hold | Whole number |
| `lives_penalty` | How much the score bonus drops for each life lost | 0 or more |
| `multiplier_min`, `multiplier_max` | The lowest and highest score bonus multiplier | Minimum must be above 0 and not more than the maximum |
| `shop_size` | Upgrades offered in each shop visit | At least 1 |
| `max_bullets` | The most bullets allowed on screen at once. Extra bullets are not created. | At least 1 |
| `speed_floor_ratio` | How slow the speed factor can drop, as a multiple of a wave's par time | Must be above 1.0 |
| `max_pattern_levels` | How deeply bullet patterns can be nested | At least 1. Default 8. |

**Tip:** `max_bullets` is a performance limit as well as a design limit. Raising it lets more bullets fill the screen, but busy stages may then lose bullets once the cap is reached.

---

## 5. Bullet types

A bullet type is the look and basic behaviour of one kind of bullet. Weapons and enemies fire bullet types. Bullet patterns (covered in the pattern guide) create their own bullets with their own speeds, but they still use a bullet type for the look.

```json
{
  "id": "basic_pellet",
  "width": 2,
  "height": 6,
  "color": "white",
  "shape": "rect",
  "base_speed": 240,
  "damage": 1,
  "tags": [],
  "children": [],
  "script": { "rules": [] }
}
```

| Field | What it means |
|---|---|
| `id` | The bullet's name. Weapons and patterns refer to it by this name. |
| `width`, `height` | Size on the playing field, in grid cells. Both must be at least 1. |
| `color` | A colour name from the colour file |
| `shape` | How the bullet looks. See the list below. |
| `base_speed` | How fast a weapon's bullet travels. Must be above 0. Pattern bullets use the speed written in the pattern instead. |
| `damage` | How much harm the bullet does on hit. 0 or more. |
| `tags` | Always-on behaviours such as timeout, homing, and jitter. See section 5.1. Leave as `[]` if none. |
| `children` | Other bullet types this one can create. Each must exist. Used by `spawn_bullets` in scripts. See section 5.2. |
| `script` | Timed or conditional actions for the bullet, such as splitting or despawning. See section 5.2. Leave as `{ "rules": [] }` if none. |

**Shapes you can use:** `rect`, `circle`, `ring`, `triangle`, `hexagon`, `ellipse`, `line`.

Note: the names `ring` and `line` are also used for bullet patterns. Here they describe how a single bullet looks. In patterns they describe a whole arrangement of bullets.

Shapes that point in a direction (`rect`, `triangle`, `hexagon`, `line`) turn to face their direction of travel. Circles, rings, and ellipses do not turn.

### 5.1 Tags

A tag is a named behaviour that stays active for the whole life of the bullet. Use a tag when the bullet should always do something: expire after a while, steer toward a target, or wobble. Tags are combined in the `tags` list, and they run in the order you write them.

Each tag is an object. Its `name` picks the behaviour, and every other key is a number that sets one of its settings:

```json
"tags": [
  { "name": "timeout", "frames": 240 },
  { "name": "homing", "turn_rate_deg": 180 }
]
```

Leave out a setting and its default is used. Give a setting a value outside its range, or a name the tag doesn't have, and the game refuses to load the file.

**The tags available now:**

| Tag | Setting | Default | Range | What it does |
|---|---|---|---|---|
| `timeout` | `frames` | 300 | 1 or more | Removes the bullet once it is `frames` frames old. |
| `homing` | `turn_rate_deg` | 0 | 0 to 3600 | Turns the bullet toward a target by at most this many degrees per second. |
| `jitter` | `amplitude_deg` | 0 | 0 to 180 | Every `interval_frames` frames, picks a new random heading change of up to this many degrees either way. |
| `jitter` | `interval_frames` | 1 | 1 or more | How often the jitter picks a new change, in frames. |

**`timeout`** is the usual way to stop a bullet from staying on screen forever. A bullet with `frames: 300` is removed after 300 frames, about 5 seconds.

**`homing`** works differently depending on who fired the bullet:

- A **player** bullet turns toward the nearest enemy. The target is picked again every frame, so the bullet can switch targets as enemies move.
- An **enemy** bullet turns toward the player.
- If a player bullet has no enemy to aim at, it keeps its current heading.

A higher `turn_rate_deg` makes the bullet follow its target more closely. A low value makes it curve slowly.

**`jitter`** makes a bullet wobble. Its heading is changed by a random amount each time the interval comes round. The change is added to whatever the bullet is already doing, so jitter and homing can be used together. Set `amplitude_deg` to 0 to turn the jitter off.

**Example: a wobbling shot that expires:**

```json
{
  "id": "jitter_wisp",
  "width": 4,
  "height": 4,
  "base_speed": 90,
  "damage": 1,
  "color": "acid_green",
  "shape": "circle",
  "tags": [
    { "name": "timeout", "frames": 300 },
    { "name": "jitter", "amplitude_deg": 25, "interval_frames": 12 }
  ],
  "children": [],
  "script": { "rules": [] }
}
```

### 5.2 Scripts

A script is a list of rules. Each rule waits for a condition, then runs a list of actions. Use a script when something should happen at a particular moment in the bullet's life, such as splitting into other bullets after a set time, or slowing down and turning. Tags are always on. Scripts happen at set times or when a condition is met.

```json
"script": {
  "rules": [
    {
      "when": { "condition": "lifetime", "frames": 90 },
      "mode": "once",
      "actions": [
        { "action": "spawn_bullets", "child": "homing_seeker", "count": 4, "spread_deg": 360 },
        { "action": "despawn" }
      ]
    }
  ]
}
```

**Rules.** Rules are checked in the order they are written, every frame. Each rule has three parts:

- `when`: the condition that must hold.
- `mode`: how often the rule may run.
- `actions`: what to do, in order. There must be at least one.

**Conditions.** All times are in frames, counted from when the bullet was created.

| Condition | Holds when | Fields |
|---|---|---|
| `lifetime` | The bullet's age is `frames` or more | `frames` (1 or more) |
| `every` | The bullet's age is a multiple of `frames`, and not zero | `frames` (1 or more) |

**Modes.**

| Mode | Meaning |
|---|---|
| `once` | The rule runs the first time its condition holds, and never again for this bullet. |
| `repeat` | The rule runs every frame its condition holds. Only allowed with `every`. |

A `lifetime` rule must use `once`, because the age keeps going up and the condition would hold forever.

**Actions.**

| Action | Fields | What it does |
|---|---|---|
| `set_speed` | `speed` (0 or more, units per second) | Sets the bullet's speed and keeps its direction. |
| `set_direction` | `angle_deg` (0 = right, 90 = down) | Sets the bullet's direction and keeps its speed. |
| `spawn_bullets` | `child` (required), `count` (default 1), `spread_deg` (default 0, 0 to 360) | Creates `count` bullets of the child type, spread across `spread_deg` and centred on the bullet's direction. At 360 they form an even ring. |
| `despawn` | none | Removes the bullet. Any actions and rules after it don't run. |

**Child bullets.** The `child` in `spawn_bullets` must be listed in the bullet's `children`. A child uses its own `base_speed` and its own tags and script. Each generation of children is one deeper than its parent. Once a bullet reaches the generation limit, which is 4 by default, it creates no more children. So a chain of splits always ends.

**Limits.** A bullet type can have up to 32 rules. Any action that is not in the table is refused when the file loads.

**Example: a bullet that turns, then splits into a ring:**

```json
"script": {
  "rules": [
    {
      "when": { "condition": "lifetime", "frames": 60 },
      "mode": "once",
      "actions": [
        { "action": "set_direction", "angle_deg": 90 },
        { "action": "set_speed", "speed": 40 }
      ]
    },
    {
      "when": { "condition": "lifetime", "frames": 180 },
      "mode": "once",
      "actions": [
        { "action": "spawn_bullets", "child": "basic_pellet", "count": 8, "spread_deg": 360 },
        { "action": "despawn" }
      ]
    }
  ]
}
```

In this example, the bullet moves at its starting speed for one second, turns to point down and slows to 40 units per second, then splits into eight pellets after three seconds.

---

## 6. Weapons

A weapon fires a bullet type. It can grow stronger through levels, and each level changes how many bullets it fires and how wide they spread.

```json
{
  "id": "basic_blaster",
  "display_name": "Basic Blaster",
  "bullet_type": "basic_pellet",
  "fire_interval_frames": 8,
  "starting_level": 1,
  "tags": [],
  "levels": [
    { "bullet_count": 1, "angle_deg": 0 },
    { "bullet_count": 2, "angle_deg": 10 },
    { "bullet_count": 3, "angle_deg": 20 }
  ]
}
```

| Field | What it means |
|---|---|
| `id` | The weapon's name. Ships, enemies, scripts, and upgrades refer to it by this name. |
| `display_name` | The name the player sees in the shop and on screen |
| `bullet_type` | The bullet type this weapon fires. Must exist in the bullet file. |
| `fire_interval_frames` | Frames between shots. Must be above 0. **Smaller is faster.** At 60 frames per second, `8` means about 7.5 shots per second. |
| `starting_level` | The level the weapon begins at. Level 1 is the first level in the list. |
| `tags` | Special behaviour names. Not active yet. Leave empty. |
| `levels` | The list of levels. Give at least one. |

**Levels:**

- The first entry in `levels` is level 1, the second is level 2, and so on.
- `bullet_count` is how many bullets fire at once. It must be at least 1.
- `angle_deg` is the **total** spread across all the bullets, not the gap between each one. A single bullet ignores this and flies straight ahead.
- Each level should be stronger than the last, so the player feels the upgrade.

**Example reading:** at level 2, the weapon fires two bullets that spread across 10 degrees in total.

**Important:** a weapon with an empty `levels` list cannot be used. Always include at least one level.

---

## 7. Ships

A ship is what the player flies. It has a size, a speed, its starting bombs, and its starting weapon.

```json
{
  "id": "fighter_jet",
  "width": 5,
  "height": 6,
  "speed": 200,
  "starting_bombs": 2,
  "bomb_type": "basic_bomb",
  "special_rules": "none",
  "starting_weapon": "basic_blaster"
}
```

| Field | What it means |
|---|---|
| `id` | The ship's name |
| `width`, `height` | The size of the ship's hit area, in grid cells. This is how close a bullet must come before it hits. |
| `speed` | How fast the ship moves. Must be above 0. |
| `starting_bombs` | Bombs the ship starts with. Cannot be more than the `bombs_max` setting. |
| `bomb_type` | The name of the bomb effect. Not active yet. |
| `special_rules` | The name of a special ability. Not active yet. Use `"none"` if you have no special ability. |
| `starting_weapon` | The weapon the ship begins with. Must exist in the weapon file. |

**Current status:** the game currently flies only the `fighter_jet` ship. Other ships can be written now, but they won't appear in play until ship selection is built.

---

## 8. Enemies

An enemy is something that attacks the player. Enemies are defined in `enemies.json`.

```json
{
  "id": "spitter",
  "width": 30,
  "height": 30,
  "max_health": 5,
  "weapons": ["spit_blaster"],
  "glyph": ["s"],
  "color": "acid_green",
  "contact_damage": 1,
  "bomb_immune": false,
  "required_to_clear": true,
  "tags": []
}
```

### 8.1 Size

`width` and `height` are the enemy's size in logic units. The playfield is 384 by 448 units. Most enemies should be around 30 by 30 units. Make an enemy larger or smaller to suit its role.

### 8.2 Looks: the glyph

The glyph is the enemy's picture, made from keyboard characters.

- It is a list of strings, one per row. A single-letter glyph such as `["s"]` is valid.
- The picture is stretched to fill the enemy's box, so it does not need to match `width` and `height` in character count.
- Use only standard keyboard characters: letters, numbers, and symbols. Accented letters and emoji are not allowed.
- A space is see-through.
- In the file, a backslash is written as two backslashes (`\\`).

### 8.3 Stats

| Field | What it means |
|---|---|
| `width`, `height` | The enemy's size in logic units. |
| `max_health` | Hit points. Must be above 0. Each bullet takes away its damage. |
| `weapons` | The weapons this enemy can fire. Each must exist in the weapon file. Use an empty list if the enemy fires only through patterns. |
| `color` | A colour name from the colour file. |
| `contact_damage` | Harm dealt to the player when they touch the enemy. Not applied yet. |
| `bomb_immune` | `true` means bombs cannot harm this enemy. Bombs are not built yet. |
| `required_to_clear` | `true` means the wave cannot end until this enemy is destroyed. |
| `tags` | Special behaviour names. Not checked yet. Leave empty. |

---

## 9. Upgrades (shop items)

An upgrade is something the player can buy between stages. Each one has a name, a description, a price, and one or more effects.

```json
{
  "id": "extra_blaster_level",
  "display_name": "Blaster Boost",
  "description": "Your main weapon gains a level.",
  "kind": "weapon",
  "price": 150,
  "max_purchases": 2,
  "effects": [
    { "type": "raise_main_weapon_level", "amount": 1 }
  ],
  "rules": []
}
```

| Field | What it means |
|---|---|
| `id` | The upgrade's name |
| `display_name` | The name shown in the shop |
| `description` | The text shown in the shop |
| `kind` | `stat`, `special`, `weapon`, or `life`. This sorts the upgrade. |
| `price` | Cost in currency. 0 or more. |
| `max_purchases` | How many times one run may buy it. Defaults to 1. |
| `cooldown_frames` | For special upgrades only. The wait between uses, in frames. **Required** on special upgrades and not allowed on others. |
| `effects` | What the upgrade does. At least one. |
| `rules` | Special behaviour names. Not checked yet. Leave empty. |

### 9.1 Effect types

| Effect | What it does | Fields |
|---|---|---|
| `stat_change` | Changes one of the ship's stats | `stat`, `amount` |
| `grant_special` | Gives the player a special ability | `special` |
| `grant_weapon` | Gives the player a new weapon. The weapon must exist. | `weapon` |
| `raise_main_weapon_level` | Raises the level of the main weapon | `amount` |
| `grant_life` | Adds lives | `amount` |

Example of a weapon grant:

```json
{
  "id": "spread_shot",
  "display_name": "Spread Shot",
  "description": "Adds a spread weapon to your ship.",
  "kind": "weapon",
  "price": 200,
  "max_purchases": 1,
  "effects": [
    { "type": "grant_weapon", "weapon": "spread_blaster" }
  ],
  "rules": []
}
```

**Kinds at a glance:**

- **Stat:** a permanent change to the ship.
- **Weapon:** adds a weapon or improves the current one.
- **Life:** adds lives.
- **Special:** a usable ability with a cooldown.

---

## 10. What works now

| Object or feature | Status |
|---|---|
| Colours | Working |
| Bullet types (look, size, colour, shape, damage) | Working |
| Weapons and their levels | Working |
| Enemy looks, health, weapons, and the "required to clear" rule | Working |
| Ship size, speed, and starting weapon | Working. Only `fighter_jet` is flown for now. |
| Balance settings in `tuning.json` | Working. Some limits are only checked when the game starts. |
| Upgrade effect: grant a weapon | Working |
| Upgrade effect: raise the main weapon's level | Planned |
| Upgrade effects: stat change, special, life | Planned |
| Upgrade prices | Stored, but not charged yet. Currency is not built. |
| Bomb type, bomb immunity, starting bombs | Stored, but bombs are not built yet |
| Enemy contact damage | Stored, but not applied yet |
| Bullet tags: `timeout`, `homing`, `jitter` | Working |
| Bullet scripts: `lifetime` and `every` conditions; `set_speed`, `set_direction`, `spawn_bullets`, `despawn` actions | Working |
| Bullet `children` (used by `spawn_bullets`) | Working |
| Special rules on ships | Stored, not active yet |
| Endings text (`endings.json`) | Loaded, but the ending screen shows fixed headings for now |
| Bosses, cutscenes, and the map file | Covered in other guides. Bosses are in progress. Cutscenes and the map are not loaded yet. |

---

## 11. Checklist before testing

**Colours**
- [ ] Every colour has three numbers (plus an optional fourth), each from 0 to 255.

**Bullet types**
- [ ] The `id` is unique.
- [ ] `width` and `height` are at least 1.
- [ ] The `color` exists in the colour file.
- [ ] The `shape` is one of the seven allowed shapes.
- [ ] `base_speed` is above 0.
- [ ] Every child listed exists.
- [ ] Every tag's `name` is one of the tags in section 5.1, and its settings are in range.
- [ ] Every `spawn_bullets` action names a child that is in `children`.
- [ ] Every `lifetime` rule uses mode `once`.
- [ ] The bullet has no more than 32 rules.

**Weapons**
- [ ] The `bullet_type` exists.
- [ ] `fire_interval_frames` is above 0.
- [ ] There is at least one level.
- [ ] Every level has at least one bullet.
- [ ] `starting_level` points to a real level.

**Ships**
- [ ] `speed` is above 0.
- [ ] `starting_bombs` is no more than `bombs_max`.
- [ ] `starting_weapon` exists.

**Enemies**
- [ ] `max_health` is above 0.
- [ ] Every weapon listed exists.
- [ ] The glyph uses only standard keyboard characters.
- [ ] The `color` exists in the colour file.

**Upgrades**
- [ ] `price` is 0 or more.
- [ ] `max_purchases` is at least 1.
- [ ] Special upgrades have a `cooldown_frames` above 0. Other kinds do not.
- [ ] Each upgrade has at least one effect.
- [ ] Any weapon named in a grant effect exists.

**Balance settings**
- [ ] `starting_bombs` on each ship is no more than `bombs_max`.
- [ ] `multiplier_min` is above 0 and no more than `multiplier_max`.
- [ ] `shop_size` is at least 1.
- [ ] `speed_floor_ratio` is above 1.0.

---

## 12. Common problems

| What you see | What it means | How to fix it |
|---|---|---|
| The game won't start and names a colour | A colour name doesn't match one in the colour file | Check the spelling against `palette.json` |
| The game names a weapon or bullet type | The name is misspelled, or the object doesn't exist yet | Check the spelling, or create the object first |
| The game names a shape | The bullet shape is not one of the seven allowed | Use one of the shapes in section 5 |
| The game names a glyph problem | A character is not a standard keyboard character, or a row has the wrong length | Keep every row the same length, and use standard characters only |
| An upgrade won't buy | Its price is above the player's currency, or currency is not built yet | Set the price to 0 while testing, or wait for currency |
| A weapon does nothing | It has no levels, or its fire interval is missing | Add at least one level, and set a fire interval above 0 |
| A special upgrade is rejected | It has no cooldown, or a non-special upgrade has one | Add or remove `cooldown_frames` to match its kind |

---

## 13. Not covered here

- **Waves, enemy scripts, and stages** are in the Level Designer's Guide.
- **Bullet patterns** are in the pattern guide.
- **Boss files** are in the boss documentation and the Level Designer's Guide.
- **Ending text** and **cutscenes** are covered elsewhere, and cutscenes are not loaded yet.
