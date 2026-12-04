# Code Documentation

## Overview

`main.cpp` runs the window, the title screen, and the playing screen. The title screen has a START GAME button. Starting a run creates a `PlayState`, which owns the player, the trackers, and the wave. Each frame, `main.cpp` reads the keyboard, calls `update_playing`, and draws the result. Gameplay logic lives in `play_state.cpp`, not in `main.cpp`.

## Files

| File | Role |
|---|---|
| `main.cpp` | Window, title screen, input reading, drawing, main loop |
| `play_state.h/.cpp` | `PlayerInput`, `PlayState`, `update_playing`: gameplay with no raylib calls |
| `render/layout.h` | `Layout`, `ComputeLayout`, `ToScreen` |
| `render/player_render.h` | `draw_player` |
| `render/bullet_render.h` | `draw_bullets` |
| `render/enemy_render.h` | `draw_enemies` |

Render headers must include the gameplay headers for any type they name. For example, `player_render.h` includes `gameplay/player.h` for `Player`.

## Constants

- `kPlayW`, `kPlayH`: playfield size in logic units, 384 × 448 (Touhou's 6:7 playfield). One unit is one original Touhou pixel. Declared in a gameplay or layout header that `play_state.cpp` includes.
- `kWindowH`, `kHudW`: initial window height and the HUD width in screen pixels.
- `kWindowW`: initial window width, computed from the two values above.

## Layout

`struct Layout` holds:

- `scale`: screen pixels per logic unit.
- `play`: the playfield rectangle on screen.
- `hud`: the HUD rectangle on screen, to the right of the playfield.

`ComputeLayout(winW, winH)` picks the largest scale that fits the playfield height and leaves `kHudW` for the HUD. It clamps the scale to at least 1.0. The playfield is anchored at the top-left.

`ToScreen(layout, x, y)` converts logic coordinates to screen pixels. Use it only when drawing.

## Input

`main.cpp` builds a `PlayerInput` each frame while playing:

```cpp
struct PlayerInput {
    double dx, dy;             // movement direction
    bool moving_diagonally;
    bool slow_mode;
    bool fire_held;            // Space
};
```

The direction comes from `read_direction()` in `platform/input.h`. Gameplay code never reads the keyboard. It only receives `PlayerInput`.

## Gameplay State

### PlayState

Defined in `play_state.h`. Owns everything one run needs:

| Member | Type | Notes |
|---|---|---|
| `db` | `const ContentDatabase&` | Must outlive the state |
| `player_tracker` | `BulletTracker` | Player bullets, capacity 2048 |
| `enemy_tracker` | `BulletTracker` | Enemy bullets, capacity 2048 |
| `player` | `Player` | Fires into `player_tracker` |
| `wave` | `WaveRunner` | Runs the wave named in the constructor |

Members are declared in construction order. `player_tracker` comes before `player` because `Player` keeps a reference to it.

The constructor takes the wave id and selects the ship. The ship is hardcoded to `"fighter_jet"` until ship selection exists. The player gets the ship's starting weapon.

### update_playing

```cpp
void update_playing(PlayState& s, const PlayerInput& input, double dt);
```

Runs one frame of gameplay in this order:

1. Player speed, movement within the playfield, and shooting.
2. Build a `ConditionContext` with the player's position and `playfield_bottom = kPlayH`.
3. `wave.tick(world)`: spawns enemies, updates them, and records their shots.
4. `spawn_enemy_bullets`: turns the shots into enemy bullets.
5. Moves player bullets and enemy bullets.
6. `resolve_player_hits`: applies player bullet hits to enemies.

Enemy bullets are not yet checked against the player. That step goes after step 5.

### Where the state lives

`main.cpp` holds a `std::optional<PlayState> play`. The title screen creates it with `play.emplace(db, "placeholder")` when a run starts. Each run therefore starts from fresh state. The playing screen uses `*play` and does nothing when it is empty.

## Drawing

- `DrawPlayfieldFrame(layout)`: fills the playfield with black and draws a blue border.
- `DrawHudFrame(layout)`: fills the HUD area and draws a separator line. The HUD is empty for now.
- `DrawTitle(winW, winH, button, hovered)`: draws the title text and the START GAME button, centred on the window.

While playing, `main.cpp` draws in this order:

1. Playfield frame.
2. HUD frame.
3. `draw_player(play->player, layout)`.
4. `draw_bullets(play->player_tracker, layout, db.palette)`.
5. `draw_bullets(play->enemy_tracker, layout, db.palette)`.
6. `draw_enemies(play->wave.enemies(), layout)`.

Drawing reads state and never changes it.

## Title Screen

- `enum class Screen { Title, Playing, Shop, Paused, Map_Screen }` tracks the current screen. Only `Title` and `Playing` are used. `Shop`, `Paused`, and `Map_Screen` are placeholders.
- `StartButtonRect(winW, winH)` returns the button rectangle in screen space.
- Enter or a left click on the button creates the run and switches to `Playing`.
- There is no way back to the title screen yet.

## Main Loop

1. Read the frame time, capped at 0.05 seconds, and the window size.
2. Compute the layout, the button rectangle, and the hover state.
3. On the title screen, start a run on Enter or a click.
4. On the playing screen, read the keyboard into `PlayerInput` and call `update_playing`. If `wave.finished()` is true, nothing happens yet.
5. Begin drawing. The title screen draws the title. The playing screen draws the frames, the player, both bullet trackers, and the enemies.
6. End drawing.

## Known Limitations

- Enemy bullets do not hit the player yet. The player has no lives, and the HUD shows nothing.
- The wave-finished case is a placeholder. The game does not move to another wave or stage.
- The title screen is the only screen that works. `Shop`, `Paused`, and `Map_Screen` are not implemented.
- The window's initial size (858 × 721) is the smallest size with no unused space at the current layout. Other sizes show a gap.
- Resizing rescales drawing only. Gameplay positions stay in logic units.

## Change Log

- Gameplay moved out of `main.cpp` into `PlayState` and `update_playing`.
- `main.cpp` builds a `PlayerInput` from the keyboard and no longer touches the trackers or wave directly.
- The playing screen draws enemy bullets as well as player bullets.
- The run state is created when a run starts, held in a `std::optional`.
- `resolve_player_hits` moved from `main.cpp` to `play_state.cpp`.
