# Gameplay Logic Documentation

Last updated: 2026-12-04

This document covers the gameplay logic written so far: bullet tracking, bullet movement, bullet collision, and player weapon firing. Gameplay logic does not call raylib. Rendering is documented separately in `render_documentation.md`.

## Conventions

- **Positions and sizes** are in logic units. The playfield is `kPlayW` by `kPlayH` (384 by 448), defined in `render/layout.h`.
- **Velocities** are in logic units per second. `update(dt)` multiplies velocity by `dt` in seconds.
- **Angles** are in degrees. 0 is right, -90 is up. Screen y grows downward.
- **Bullets are referenced by index or value, never by pointer across frames.** Removal uses swap-with-last, so indices change after a removal.

---

## `src/gameplay/bullets.h` / `bullets.cpp`

### Structs

#### `RectBullet`
A rectangular bullet.

| Field | Type | Meaning |
|---|---|---|
| `x`, `y` | `double` | Centre position, logic units |
| `vx`, `vy` | `double` | Velocity, logic units per second |
| `angle_deg` | `double` | Direction of travel, degrees |
| `length` | `double` | Size along the direction of travel |
| `width` | `double` | Size across the direction of travel |

#### `Circle`
A circular hitbox used for enemies and bosses.

| Field | Type | Meaning |
|---|---|---|
| `x`, `y` | `double` | Centre position, logic units |
| `r` | `double` | Radius, logic units |

### `BulletTracker`

Stores all active bullets in a vector with a fixed cap. It does not depend on the rest of the game beyond the bullet and circle structs.

#### `BulletTracker(std::size_t max_bullets, double play_w, double play_h)`
Constructor. Sets the bullet cap, stores the playfield size used for off-screen checks, and reserves vector capacity.

- `max_bullets`: the cap. Comes from `tuning.json` (`max_bullets`).
- `play_w`, `play_h`: playfield size. Pass `kPlayW` and `kPlayH`.

#### `bool add(const RectBullet& b)`
Adds a bullet.

- Returns `true` if the bullet was added.
- At the cap, returns `false` and increments the failed-spawn counter. The existing bullets are not changed.

#### `void update(double dt)`
Moves every bullet and removes those that leave the playfield.

- `dt`: elapsed time in seconds. Pass `GetFrameTime()`, clamped in `main`.
- Each bullet's position increases by `velocity * dt`.
- A bullet is removed when it is outside the playfield by more than its own size (the margin is `max(length, width)`).

#### `std::vector<std::size_t> collide(const std::vector<Circle>& targets)`
Tests every bullet against every target. Each bullet that hits a target is removed.

- Returns the index of each target that was hit. The same target index can appear more than once if several bullets hit it in the same frame.
- Bullets are checked from the last to the first, so swap-with-last removal never skips a bullet that hasn't been checked yet.
- Call this after `update(dt)`, so collisions use the bullets' new positions.

#### `const std::vector<RectBullet>& bullets() const`
Read-only access to the bullets. Used by rendering.

#### `std::size_t size() const`
Number of active bullets.

#### `std::size_t failed_spawns() const`
Number of `add` calls that were rejected because the tracker was at its cap.

#### `void remove_at(std::size_t i)` (private)
Removes the bullet at index `i` by copying the last bullet into its slot and shrinking the vector by one. Order is not preserved.

#### `bool off_screen(const RectBullet& b) const` (private)
Returns `true` when the bullet is outside the playfield by more than its margin.

### Anonymous namespace (`bullets.cpp`)

#### `bool circle_hits_rect(const Circle& c, const RectBullet& b)`
Tests whether a circle overlaps a rotated rectangle.

1. The circle centre is moved into the bullet's frame. `u` is the distance along the direction of travel, and `v` is the distance across it.
2. The point on the rectangle closest to the circle centre is found by clamping `u` and `v` to the half-extents.
3. The circle hits if the distance from the centre to that point is no more than the radius.

This works for any angle, so bullets fired in any direction are tested correctly.

Constants `PI` and `DEG2RAD` are defined here in an anonymous namespace.

---

## `src/gameplay/player.h` / `player.cpp`

### `WeaponSlot`

Runtime state for one equipped weapon.

| Field | Type | Meaning |
|---|---|---|
| `def` | `const WeaponDef*` | Static weapon data from `weapons.json` |
| `bullet` | `const BulletTypeDef*` | Bullet type the weapon fires |
| `level` | `int` | Current level, 1-based. Indexes `def->levels[level - 1]` |
| `cooldown` | `int` | Frames until this weapon can fire again |

The pointers refer into `ContentDatabase`, which must stay alive for the whole run.

### `Player` (weapon and aiming members)

The existing movement and ship members are unchanged and are listed at the end of this section.

#### `Player(const ShipDef& ship, int max_lives, BulletTracker& tracker)`
Constructor. Copies the ship's stats (`id`, `width`, `height`, `max_speed`, `starting_bombs`, `bomb_type`, `starting_weapon`) and stores a reference to the bullet tracker. The player's position starts at (192, 224).

#### `void add_weapon(const std::string& weapon_id, const ContentDatabase& db)`
Looks up the weapon and its bullet type by id, clamps the starting level to the range of available levels, and adds a `WeaponSlot`.

- Throws `std::out_of_range` if the weapon id or its bullet type is not in `db`.
- Each call adds a new slot, so calling it twice with the same id gives two slots.
- Currently writes debug output to `stderr` (weapon data, level, and the slot count). Remove these lines when they are no longer needed.

#### `void update_shooting(bool fire_held)`
Advances all weapon cooldowns by one frame and fires every weapon that is ready.

- Each slot's cooldown is decremented by one frame.
- If `fire_held` is `true` and the cooldown is zero, the weapon fires and its cooldown is reset to `fire_interval_frames`.
- All weapons with a ready cooldown fire on the same frame.
- Cooldowns are counted in frames, so this must be called once per frame.

#### `void set_aim(double deg)`
Sets the aim direction used by all weapons. 0 is right, -90 is up.

#### `void fire(const WeaponDef& weapon, const BulletTypeDef& bullet, int level)` (private)
Creates the bullets for one shot at the given level.

- Reads `levels[level - 1]` for `bullet_count` and `angle_deg`.
- Spawns the bullets from the nose of the ship (`height / 2` ahead of the centre, along the aim direction).
- Spreads the bullets evenly across an arc of `angle_deg` centred on the aim direction. A single bullet points along the aim direction.
- Each bullet's velocity is `base_speed` (units per second) along its direction.
- Each bullet's `length` is the bullet type's `height`, and its `width` is the bullet type's `width`.
- Bullets that do not fit under the cap are counted by the tracker as failed spawns.

#### Existing members (unchanged)

- `void move(double dx, double dy, double dt, double min_x, double max_x, double min_y, double max_y)`: moves the player by `current_speed * dt` in the input direction. The move is cancelled if it would take the player outside the given bounds.
- `double x() const`, `double y() const`: position getters.
- `void compute_current_speed(bool diagonal, bool slow_mode)`: sets `current_speed` from `max_speed`, reduced by about 0.707 for diagonal movement and by half in slow mode.
- `int get_width() const`, `int get_height() const`.

Member `id` is public and holds the ship id. It is used to look up the ship in `db.ships`.

### Anonymous namespace (`player.cpp`)

Constants `PI` and `DEG2RAD`, the same as in `bullets.cpp`.

---

## Per-frame order (logic only)

```
1. read input            (direction, fire, slow mode)
2. compute_current_speed (diagonal, slow)
3. move                  (uses dt)
4. update_shooting       (cooldowns, spawn bullets)
5. tracker.update(dt)    (move bullets, remove off-screen)
6. collide(hitboxes)     (remove bullets that hit enemies; returns hit indices)
```

`compute_current_speed` runs before `move` so the speed is current for this frame. `update_shooting` runs after `move` so bullets spawn from the player's new position. `collide` runs after `update` so it tests the bullets' new positions.

---

## Known gaps

- `RectBullet` has no damage field. `BulletTypeDef::damage` is not used yet.
- Enemies are not stored yet, so the hit indices from `collide` are not applied to anything.
- The loader does not reject a weapon with an empty `levels` array. `fire` would read out of bounds.
- `add_weapon` has no duplicate check. Upgrades that grant a weapon the player already has will create a second slot.
- Stage-clear power-ups that raise `slot.level` are not written yet.
- Enemy-side bullets, bombs, and specials are not implemented.

---

## Update 2026-12-04: basic player system complete

The basic player system is complete: the player holds weapons, fires them, its bullets move and collide with enemies, and enemies take damage from them. The sections above describe the first version. The changes below replace parts of it.

### `RectBullet` (updated)

| Field | Type | Meaning |
|---|---|---|
| `x`, `y` | `double` | Centre position, logic units |
| `vx`, `vy` | `double` | Velocity, logic units per second |
| `angle_deg` | `double` | Direction of travel, degrees |
| `length` | `double` | Size along the direction of travel |
| `width` | `double` | Size across the direction of travel |
| `bullet_type` | `const BulletTypeDef*` | The bullet type. Holds damage, shape, colour, speed, and size |

The `damage` field was removed. Damage is read through `bullet_type->damage`. The bullet stores only the pointer, so shape, colour, and damage are not copied into each bullet.

`bullets.h` forward-declares `BulletTypeDef`. `bullets.cpp` includes `data/content_database.h`, because it reads `damage` through the pointer. Every bullet must have `bullet_type` set. A null pointer would crash `collide`.

### `BulletHit` (new)

```cpp
struct BulletHit {
    std::size_t target;   // index into the targets vector
    double damage;        // damage carried by the bullet that hit
};
```

### `BulletTracker::collide` (updated)

```cpp
std::vector<BulletHit> collide(const std::vector<Circle>& targets);
```

It returns a `BulletHit` for each hit, not just the target index. Each hit bullet is removed. Bullets are checked from last to first, so swap-with-last removal is safe.

The earlier version returning `std::vector<std::size_t>` was removed. Two `collide` declarations that differ only in return type cannot coexist.

### `Player::fire` (updated)

Each bullet sets `b.bullet_type = &bullet;` and no other type data. `damage` is no longer copied.

### `Enemy` (new)

```cpp
struct Enemy {
    double x, y;
    double radius;
    int health;
};
```

### `resolve_player_hits` (replaces the commented-out version in `main.cpp`)

```cpp
void resolve_player_hits(BulletTracker& tracker, std::vector<Enemy>& enemies);
```

It does three things in order:

1. Builds a `Circle` hitbox for each enemy.
2. Calls `tracker.collide` and subtracts each hit's damage from the enemy's health. Several bullets can hit one enemy in the same frame, and each applies its own damage.
3. Removes enemies with `health <= 0` using `std::remove_if` and `erase`. This runs after all damage, so the indices used in step 2 stay valid.

Call it after `tracker.update(dt)`. The function needs `#include <algorithm>`.

### Bullet type validation (new)

`BulletTypeDef` has a `shape` string. `content_database.cpp` validates each bullet type's shape at load, using `validate_bullet_shapes`. An unknown shape throws `DataError` naming the file, the bullet id, and the shape.

Allowed shapes: `rect`, `circle`, `ring`, `triangle`, `hexagon`, `ellipse`, `line`. The same list is in the renderer, so the two must be kept in step.

### Resolved from the earlier known gaps

- `RectBullet` now reaches damage through `bullet_type`.
- Enemies have a health value and take damage from collisions.

### Remaining known gaps

- `BulletTypeDef::damage` is an `int`, and `BulletHit::damage` is a `double`. The conversion is explicit at `push_back`. Fractional damage is not supported.
- `bullet_type` is not checked for null. Every creation path must set it.
- `Player::fire` still has the `stderr` debug output in `add_weapon`. Remove it when no longer needed.
- Enemy bullets have no tracker yet. The plan is a second `BulletTracker` for enemy bullets.
- Enemy drawing is not implemented.
- Per-bullet colour within one type is not supported. Each type has one colour.
- Enemy shape and pattern registry work from the enemy-behavior plan is not started.
