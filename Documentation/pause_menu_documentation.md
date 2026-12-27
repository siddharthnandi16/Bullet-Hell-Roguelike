# Pause Menu Documentation

This document covers the pause menu: its state in `PlayState`, the input block in `main.cpp`, and the drawing code in `render/pause.h/.cpp`. It is written for a programmer who will change the menu, add an option, or wire the pause into another screen.

## 1. Overview

Pressing Escape during a stage opens a pause menu over the playfield. The menu has two options, UNPAUSE and RETURN TO TITLE, which are selected with Up and Down and activated with Enter. While paused, the game logic does not run, so bullets, enemies, patterns, and the wave timer all stop.

```
Stage step, Escape pressed
        -> play->paused = true
Each frame while paused
        -> main.cpp reads input, changes pause_option or paused, or sets step to Over
        -> update_stage is NOT called
        -> draw_pause_menu draws over the playfield
```

The pause is a flag on `PlayState`, not a new `RunStep`. The stage is still the active step, so no state is torn down when the game pauses or resumes.

## 2. Files

| File | Contents |
|---|---|
| `src/gameplay/play_state.h` | `PauseOption` enum, `paused` and `pause_option` members on `PlayState` |
| `src/render/pause.h` | Declaration of `draw_pause_menu` |
| `src/render/pause.cpp` | `draw_pause_menu` and its helpers |
| `src/main.cpp` | Pause input handling in the `RunStep::Stage` case, and the pause draw call |

Gameplay code does not call raylib. The pause state is plain data, and the drawing is in `render/`.

## 3. State

```cpp
enum class PauseOption { Resume, ReturnToTitle };

struct PlayState {
    // ... existing members ...
    bool paused = false;
    PauseOption pause_option = PauseOption::Resume;
};
```

| Member | Meaning |
|---|---|
| `paused` | True while the pause menu is open. Checked by `main.cpp` before calling `update_stage`. |
| `pause_option` | The highlighted option. Reset to `Resume` each time the menu opens. |

Both members have default initializers, so they need no constructor changes. A new `PlayState` starts unpaused.

## 4. Input

The pause input lives in the `RunStep::Stage` case of `main.cpp`. It is checked in this order, and only the first matching branch runs:

1. **Continue prompt open** (`play->dialog == Dialog::ConfirmContinue`): the prompt receives Enter and Escape through `continue_prompt_input`. Pausing is not possible while the prompt is up.
2. **Paused**: the pause menu handles input.
   - Escape: resumes (`paused = false`). The selected option is not changed.
   - Up or Down: toggles `pause_option` between the two options. Both keys do the same thing, so the selection wraps.
   - Enter: if `pause_option` is `ReturnToTitle`, sets `step = RunStep::Over`. Then clears `paused` in both cases.
3. **Not paused, Escape pressed**: sets `paused = true` and resets `pause_option` to `Resume`.
4. **Otherwise**: reads the keyboard into a `PlayerInput` and calls `update_stage`.

Up and Down are read through `read_cursor_move()` from `platform/stage_select_input.h`. That function returns one move per key press, not one per frame, so holding a key does not scroll the menu. It is called only while paused, so it does not consume arrow presses during gameplay.

Return to title uses `RunStep::Over`, the same path as the stage select exit. `main` then discards the run and returns to the title screen. The run is not saved.

## 5. Drawing

```cpp
void draw_pause_menu(const Layout& layout, PauseOption selected);
```

Defined in `render/pause.cpp`. It draws over `layout.play` and does not change any state.

What it draws, in order:

1. A translucent black fill over the playfield (alpha 170). The playfield is still visible behind the menu.
2. The title "PAUSED", centred horizontally, 120 pixels above the playfield centre.
3. Two option boxes, each 220 by 44 pixels, stacked from the playfield centre with a 12 pixel gap. The selected box has a lighter fill and a white border. The other has a dark fill and a grey border.
4. A hint line near the bottom of the playfield: "Up/Down: select   Enter: confirm   Esc: resume".

`option_label` in the anonymous namespace maps each option to its text: "UNPAUSE" or "RETURN TO TITLE".

Layout constants are at the top of `pause.cpp`:

| Constant | Value | Use |
|---|---|---|
| `kTitleSize` | 32 | Font size of "PAUSED" |
| `kOptionSize` | 20 | Font size of the option labels |
| `kHintSize` | 12 | Font size of the hint line |
| `kOptionW`, `kOptionH` | 220, 44 | Option box size, screen pixels |
| `kOptionGap` | 12 | Space between option boxes, screen pixels |

The menu is drawn over `layout.play` only. The HUD is not covered.

## 6. Main loop integration

The pause draw call goes in the `RunStep::Stage` drawing section, after the playfield, bullets, and enemies are drawn, and before the stage dialog:

```cpp
if (play->paused) {
    draw_pause_menu(layout, play->pause_option);
}
```

The draw order matters. If the pause draw ran before the bullets, the bullets would show through the overlay. If it ran after the stage dialog, the pause menu would cover the dialog, but the dialog cannot be open while paused, so this is not a current issue.

## 7. Behavior while paused

| Thing | While paused |
|---|---|
| `update_stage` | Not called. No movement, shooting, wave ticks, pattern updates, or collisions. |
| Wave timer | Frozen, because `WaveRunner::tick` is not called. |
| Bullets and enemies | Frozen in place, and still drawn under the overlay. |
| Player input | Only Escape, Up, Down, and Enter are read. Movement and fire keys are ignored. |
| Frame time `dt` | Read but not used. It is not accumulated, so there is no catch-up burst on resume. |

Because `update_stage` is skipped, nothing is advanced on resume. The game continues from the exact frame it paused on.

## 8. Known limitations

- **No pause from the continue prompt.** Escape goes to the continue prompt, not the pause menu. This is intended, but it means the pause cannot open while that prompt is shown.
- **No pause from other steps.** Pause exists only on the `RunStep::Stage` step. The stage select, shop, and placeholder screens have no pause.
- **Return to title discards the run.** Nothing is saved. Progress is lost, which is the same as the stage select exit. Saving is not built.
- **Hint text is fixed.** It says "Up/Down" and "Enter", and does not follow the actual key bindings. If bindings change, update the string in `pause.cpp`.
- **Option labels are hard-coded.** They are not read from any data file, and the menu cannot be localized yet.
- **Two options only.** `draw_pause_menu` lays out exactly two boxes. Adding an option needs a change to the `options` array in `pause.cpp`, the `PauseOption` enum, `option_label`, and the Up/Down toggle in `main.cpp`. The Up/Down toggle assumes two options, so it will need a real cursor move for three or more.
- **No audio.** The menu makes no sound, and the game has no audio system yet.

## 9. Adding an option

For a third option, these need to change together:

1. Add the value to `PauseOption` in `play_state.h`.
2. Add its label to `option_label` in `pause.cpp`.
3. Add it to the `options` array and change the loop bound in `draw_pause_menu`.
4. Replace the Up/Down toggle in `main.cpp` with a move up or down through the list, wrapping at the ends.
5. Handle its Enter behavior in the `Enter` branch in `main.cpp`.
6. Update the hint text if the key bindings change.

## 10. Change log

- Pause menu added. `PauseOption`, `paused`, and `pause_option` added to `PlayState`.
- `render/pause.h/.cpp` added with `draw_pause_menu`.
- Pause input added to the `RunStep::Stage` case in `main.cpp`. Escape pauses and resumes, Up and Down select, and Enter activates.
- Return to title uses `RunStep::Over`.
