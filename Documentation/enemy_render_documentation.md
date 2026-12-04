# Enemy Rendering Documentation

This document covers the code that draws enemies on screen: `draw_enemies` and its helper. It is written for a programmer who will change how enemies look or add a texture path.

## 1. Overview

Rendering reads enemy state and draws it. It never changes an enemy. Gameplay code does not call raylib, so all drawing lives in `src/render/`.

```
WaveRunner::enemies()  ->  draw_enemies(enemies, layout)  ->  raylib DrawText per glyph character
```

## 2. Files

| File | Contents |
|---|---|
| `src/render/layout.h` | Playfield size in logic units, `Layout`, `ComputeLayout`, `ToScreen` |
| `src/render/enemy_render.h` | Declaration of `draw_enemies` |
| `src/render/enemy_render.cpp` | `draw_enemies` and the anonymous-namespace helper `draw_one_enemy` |

## 3. Coordinate Systems

Two coordinate systems are involved:

- **Logic units.** Enemy positions, sizes, and hitboxes use logic units. The playfield is 384 by 448 units (Touhou's 6:7 playfield, where one unit is one original Touhou pixel). These values come from `layout.h` as `kPlayW` and `kPlayH`.
- **Screen pixels.** The window size varies. `ComputeLayout` picks a scale that fits the playfield in the window, leaving `kHudW` (240 pixels) on the right for the HUD.

`ToScreen(layout, x, y)` converts a logic position to screen pixels:

```
screen = layout.play.origin + logic * layout.scale
```

`layout.scale` is never less than 1.0, so the playfield does not shrink below its logic size.

## 4. Public Interface

```cpp
void draw_enemies(const std::vector<Enemy>& enemies, const Layout& layout);
```

Draws every enemy for which `alive()` is true. Dead enemies are skipped. Enemies waiting to be removed (`wants_despawn()`) are still drawn until `update_enemies` removes them, which happens within the same frame.

The function is `const` with respect to the enemies. It cannot change them.

Usage:

```cpp
Layout layout = ComputeLayout(GetScreenWidth(), GetScreenHeight());
draw_enemies(runner.enemies(), layout);
```

Call it after `runner.tick(world)` so the enemies are drawn in their updated positions.

## 5. How One Enemy Is Drawn

`draw_one_enemy` in the anonymous namespace does the work:

1. Reads `glyph()`, which is a list of strings, one per row. If it is empty, nothing is drawn.
2. Splits the enemy's logic height evenly across the rows to get the row height in logic units.
3. Multiplies by `layout.scale` to get row height and character width in screen pixels:
   - `cell_h` is the row height in pixels.
   - `cell_w` is `cell_h * 0.6`, an approximation of a monospace character's width-to-height ratio.
4. Sets the font size to `cell_h`, with a minimum of 1.
5. Converts the enemy's top-left logic position to screen pixels with `ToScreen`.
6. For each character in each row, draws it with `DrawText` at `origin + (col * cell_w, row * cell_h)`. Spaces are skipped, so gaps in the glyph stay transparent.

The enemy's color comes from `color()`, converted from the palette's `Rgba` to raylib's `Color`.

## 6. Glyph Format

A glyph is a list of strings, one per row:

```json
"glyph": [
  " /^\\ ",
  "<[@]>",
  " \\_/ "
]
```

- All rows should be the same length. Shorter rows are drawn left-aligned, and their missing columns are simply empty.
- Spaces are transparent.
- The glyph's rows fill the enemy's `height()` in logic units. Its columns are not tied to `width()` directly, because the character width is set by `cell_w`. A glyph with more columns than the enemy's width will extend past its hitbox.

## 7. Known Limitations

- **Per-character drawing.** Each character is one `DrawText` call. This is simple but slow when many enemies are on screen. If it becomes a bottleneck, render each glyph once to a texture and draw that texture instead.
- **Approximate character width.** `cell_w = cell_h * 0.6` is an estimate. Glyphs using a font with a different width ratio will drift horizontally. Measure the font with `MeasureText` if exact alignment matters.
- **Top-left origin assumed.** `x()` and `y()` are treated as the top-left corner. If `Enemy` positions represent the center, shift the origin by half the width and height in `draw_one_enemy`.
- **Default font.** `DrawText` uses raylib's default font. A monospace font loaded with `LoadFontEx` will align better, but that requires passing a `Font` into `draw_enemies`.

## 8. Texture Path (Not Yet Used)

`Enemy::texture_path()` returns a file path, which may be empty. The rendering code does not use it yet. When an enemy has a texture path, the renderer should:

1. Load the texture once and cache it, keyed by path. Gameplay code never loads textures.
2. Draw the texture at the enemy's position and size instead of the glyph.
3. Fall back to glyph drawing when the path is empty or the file fails to load.

## 9. Open Items

- Texture loading, caching, and drawing (section 8).
- Choosing between `DrawText` and a monospace `Font` for glyph alignment.
- Confirming whether `Enemy` positions are top-left or center.
- Drawing enemy bullets and the player's ship, which are outside this document.
