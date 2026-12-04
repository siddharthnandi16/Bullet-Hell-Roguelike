# Enemy Rendering Documentation

This document covers the code that draws enemies on screen: `draw_enemies`, its helpers, and the texture cache. It is written for a programmer who will change how enemies look or add a texture path.

## 1. Overview

Rendering reads enemy state and draws it. It never changes an enemy. Gameplay code does not call raylib, so all drawing lives in `src/render/`.

Each enemy's glyph is baked once into a render texture, then drawn as a textured quad each frame:

```
WaveRunner::enemies()  ->  draw_enemies(enemies, layout)
                              -> glyph_texture(enemy)   // cached; baked on first use
                              -> DrawTexturePro          // stretched to width x height
```

## 2. Files

| File | Contents |
|---|---|
| `src/render/layout.h` | Playfield size in logic units, `Layout`, `ComputeLayout`, `ToScreen` |
| `src/render/enemy_render.h` | Declarations of `draw_enemies` and `unload_enemy_textures` |
| `src/render/enemy_render.cpp` | `draw_enemies`, `unload_enemy_textures`, and the anonymous-namespace helpers that bake and cache glyph textures |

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
void unload_enemy_textures();
```

`draw_enemies` draws every enemy for which `alive()` is true. Dead enemies are skipped. Enemies waiting to be removed (`wants_despawn()`) are still drawn until `update_enemies` removes them, which happens within the same frame. The function is `const` with respect to the enemies and cannot change them.

`unload_enemy_textures` frees every cached glyph texture and empties the cache. It must be called while the window is still open, before `CloseWindow()`, because render textures live on the GPU.

Usage:

```cpp
Layout layout = ComputeLayout(GetScreenWidth(), GetScreenHeight());
draw_enemies(runner.enemies(), layout);

// at shutdown, before CloseWindow():
unload_enemy_textures();
CloseWindow();
```

Call `draw_enemies` after `runner.tick(world)` so the enemies are drawn in their updated positions.

## 5. How One Enemy Is Drawn

`draw_one_enemy` in the anonymous namespace does the work:

1. Reads `glyph()`. If it is empty, or its first row is empty, nothing is drawn.
2. Gets the glyph's texture from `glyph_texture`, which bakes it on first use (section 6).
3. Converts the enemy's top-left logic position to screen pixels with `ToScreen`.
4. Draws the texture with `DrawTexturePro`, stretched to `width() * layout.scale` by `height() * layout.scale` pixels, with a white tint so the baked color is shown unchanged.

The texture is stored upside down, so the source rectangle uses a negative height. The texture uses bilinear filtering.

## 6. Glyph Textures and the Cache

`glyph_texture(enemy)` returns a cached `RenderTexture2D`. The cache is keyed by:

- the glyph rows (`std::vector<std::string>`), and
- the enemy's color, packed into a 32-bit RGBA value.

The color is part of the key because it is baked into the texture. Two enemies with the same glyph but different colors use two textures.

`bake_glyph` builds a texture once per key:

1. Creates a render texture of `cols * kCellW` by `rows * kCellH` texels, where `cols` is the length of the first row.
2. Clears it to transparent (`BLANK`).
3. Draws each non-space character with `DrawText` at `(col * kCellW, row * kCellH)`, using font size `kFontSize`.

Constants (texel size only, since the final size comes from the enemy's dimensions):

| Constant | Value | Meaning |
|---|---|---|
| `kCellW` | 10 | texels per glyph column |
| `kCellH` | 16 | texels per glyph row |
| `kFontSize` | 16 | font size used when baking |

Because the texture is stretched to the enemy's size, these constants affect only the sharpness of the glyph, not its on-screen size.

## 7. Glyph Format

A glyph is a list of strings, one per row:

```json
"glyph": [
  " /^\\ ",
  "<[@]>",
  " \\_/ "
]
```

The loader (`parse_glyph` in `content_database.cpp`) enforces:

- At least one row.
- Every row is the same length, and that length is at least 1.
- Every character is printable ASCII (0x20 to 0x7E). Each character is one cell, so multi-byte UTF-8 characters are rejected.

The loader does not check the glyph's size against `width` and `height`. The glyph is stretched to fill the enemy's box, so a glyph whose proportions differ from the box will look distorted.

Spaces are transparent.

## 8. Known Limitations

- **Stretching.** The glyph is scaled to `width x height` with no regard for its own aspect ratio. Keep the glyph's proportions close to the enemy's box if the art matters.
- **Texture lifetime.** The cache lives in a static map. Textures are not released until `unload_enemy_textures` runs. Forgetting that call leaks GPU memory and can fail at shutdown.
- **Key cost.** Each call to `glyph_texture` copies the glyph rows to build the lookup key. This is cheap for small glyphs. If profiling shows it matters, key the cache on the enemy definition's address instead.
- **One glyph per enemy.** The renderer draws one glyph per enemy. Animation frames or alternate looks would need a new field and renderer support.
- **Top-left origin assumed.** `x()` and `y()` are treated as the top-left corner. If `Enemy` positions represent the center, shift the origin by half the width and height in `draw_one_enemy`.
- **Default font.** The glyph is baked with raylib's default font. A monospace font loaded with `LoadFontEx` would give cleaner characters, but that requires passing a `Font` into the bake step.

## 9. Texture Path (Not Yet Used)

`Enemy::texture_path()` returns a file path, which may be empty. The rendering code does not use it yet. When an enemy has a texture path, the renderer should:

1. Load the texture once and cache it, keyed by path. Gameplay code never loads textures.
2. Draw the texture at the enemy's position and size instead of the glyph texture.
3. Fall back to the glyph texture when the path is empty or the file fails to load.

The same cache lifetime rules apply: add the new textures to `unload_enemy_textures`.

## 10. Open Items

- Texture path loading, caching, and drawing (section 9).
- Choosing a monospace `Font` for the bake step instead of the default font.
- Confirming whether `Enemy` positions are top-left or center.
- Drawing enemy bullets and the player's ship, which are outside this document.
