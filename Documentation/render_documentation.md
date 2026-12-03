# Rendering Documentation

Last updated: 2026-12-04

This document covers the rendering code written so far: the screen layout, bullet drawing, and the frame and title drawing functions in `main.cpp`. Rendering reads game state and never changes it. Raylib calls are allowed here and in `main.cpp`, and not in gameplay code.

Gameplay logic is documented separately in `logic_documentation.md`.

---

## `src/render/layout.h`

Maps logic units to screen pixels. Already existed before this work; it is listed here because the bullet renderer depends on it.

### Constants

| Name | Value | Meaning |
|---|---|---|
| `kPlayW` | 384.0f | Playfield width, logic units |
| `kPlayH` | 448.0f | Playfield height, logic units |
| `kHudW` | 240 | Width reserved on the right for the HUD, screen pixels |

### `struct Layout`

| Field | Type | Meaning |
|---|---|---|
| `scale` | `float` | Screen pixels per logic unit |
| `play` | `Rectangle` | Playfield rectangle on screen |
| `hud` | `Rectangle` | HUD rectangle on screen |

### `Layout ComputeLayout(int winW, int winH)`

Chooses the largest scale that fits the playfield in the window while leaving `kHudW` pixels for the HUD. The scale is never below 1.0.

- The playfield is drawn at the top left of the window.
- The HUD fills the rest of the window to the right of the playfield.
- Cheap enough to call every frame, so it is recomputed each frame to follow window resizes.

### `Vector2 ToScreen(const Layout& l, float x, float y)`

Converts a logic-unit position to a screen-pixel position. Adds the playfield origin and multiplies by `scale`.

---

## `src/render/bullet_render.h` / `bullet_render.cpp`

### `struct BulletGraphic`

Describes how bullets look. Passed to `draw_bullets` so the appearance can change without changing the drawing code.

| Field | Type | Default | Meaning |
|---|---|---|---|
| `color` | `Color` | `WHITE` | Rectangle fill colour, or tint when a texture is used |
| `texture` | `const Texture2D*` | `nullptr` | If set, the texture is drawn instead of a rectangle |

### `void draw_bullets(const BulletTracker& tracker, const Layout& layout, const BulletGraphic& graphic)`

Draws every bullet in the tracker.

For each bullet:

1. The centre is converted to screen pixels with `ToScreen`.
2. The width and height are the bullet's `length` and `width` multiplied by `layout.scale`. Each is at least 1 pixel, so very small bullets stay visible.
3. The rotation is the bullet's `angle_deg`. Raylib rotates clockwise on a y-down screen, which matches the logic angle convention.
4. The origin is the rectangle's centre, so the bullet rotates around its middle.
5. If `graphic.texture` is set, the texture is drawn with `DrawTexturePro`. Otherwise a filled rectangle is drawn with `DrawRectanglePro`.

The function takes `const BulletTracker&`, so it cannot change bullet state.

**Usage:**

```cpp
draw_bullets(tracker, layout, BulletGraphic{});                 // white squares
draw_bullets(tracker, layout, BulletGraphic{ RED, nullptr });   // red squares
draw_bullets(tracker, layout, BulletGraphic{ WHITE, &tex });    // sprite
```

Different bullet types can be drawn with separate calls and different graphics.

---

## `src/main.cpp`: rendering functions

These functions draw the title screen and the playfield frame. They are defined before `main`.

### `Rectangle StartButtonRect(int winW, int winH)`

Returns the start button rectangle. It is 240 by 56 pixels, centred horizontally, and placed at 60% of the window height.

### `void DrawTitle(int winW, int winH, Rectangle button, bool hovered)`

Draws the title screen.

- The title text is centred horizontally at 30% of the window height.
- The button has a lighter fill when `hovered` is `true`, with a border and a centred "START GAME" label.
- Does not clear the background. `main` clears once per frame.

### `void DrawPlayfieldFrame(const Layout& l)`

Draws the playfield background (black) and its border.

### `void DrawHudFrame(const Layout& l)`

Draws the HUD background and a vertical separator line between the playfield and the HUD. The HUD has no content yet.

---

## Frame drawing order

Drawing happens after logic each frame, between `BeginDrawing` and `EndDrawing`:

```
BeginDrawing
ClearBackground(BLACK)
if title screen:
    DrawTitle
else:
    DrawPlayfieldFrame
    DrawHudFrame
    draw_player
    draw_bullets
EndDrawing
```

`draw_bullets` runs after `draw_player`, so bullets are drawn on top of the ship.

`layout` is computed once per frame at the top of the loop and used for every draw call in that frame.

---

## Not yet implemented

- Enemy drawing.
- HUD contents: lives, bombs, score, currency, and weapon display.
- Bullet textures. `BulletGraphic` supports them, but no texture is loaded yet.
- Per-bullet-type graphics. Bullet types currently share one default graphic.
- Enemy bullet drawing, with a different colour from player bullets as the palette requires.
- Screen drawing for the shop, map, pause, and results screens.
- The `draw_player` function is referenced from `render/player_render.h`. It is not documented here because it was not written in this work.
