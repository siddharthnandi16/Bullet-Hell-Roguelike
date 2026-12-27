# Code Documentation

## Overview

`main.cpp` runs the window and the main loop. It has two top-level screens: the title screen, and a run. A run is one `PlayState`, created when a title button is pressed and destroyed when the run returns to the title. A `PlayState` is either a **Run** (START GAME, a real playthrough with progression) or a **Practice** session (PRACTICE MODE, any stage at either difficulty with nothing recorded).

Inside a run, the current `RunStep` decides what is on screen and what input does:

| Step | What happens | Input handled by |
|---|---|---|
| `StageSelect` | The stage select screen | `stage_select_input` |
| `Stage` | Gameplay | `update_stage` |
| `Stage` with the continue prompt open | Paused, with the prompt on screen | `continue_prompt_input` |
| `Results`, `Shop`, `Ending` | Placeholder screens | `confirm` (Enter) |
| `Over` | The run is finished | `main` returns to the title |

Gameplay logic lives in `gameplay/play_state.cpp`. `main.cpp` reads the keyboard, calls those functions, and draws the result. Nothing in `play_state.cpp` calls raylib.

## Files

| File | Role |
|---|---|
| `main.cpp` | Window, title screen input routing, run input routing, drawing, main loop, stage select dialogs |
| `render/titlescreen_render.h/.cpp` | `TitleButton`, `TitleButtonRect`, `TitleButtonAt`, `DrawTitle`. The title screen's layout, hit-testing, and drawing. No game logic |
| `gameplay/play_state.h/.cpp` | `PlayState`, `RunStep`, `Dialog`, `PlayerInput`, `update_stage`, `stage_select_input`, `continue_prompt_input`, `confirm` |
| `gameplay/continues.h/.cpp` | `ContinueState`, `ZeroLivesAction`, `on_zero_lives`, `apply_continue`, `continued`. No raylib |
| `run/run.h/.cpp` | `Run`. Owns the run's `ContinueState`, exposed through `continues()` |
| `run/stage_select.h/.cpp` | Stage select logic: frames, status, cursor, line colour. No raylib |
| `platform/input.h` | `read_direction()`, which returns a `Direction` for movement |
| `platform/stage_select_input.h/.cpp` | `read_cursor_move()`, which returns one move per key press on the stage select screen |
| `render/layout.h` | `Layout`, `ComputeLayout`, `ToScreen` |
| `render/player_render.h` | `draw_player` |
| `render/bullet_render.h` | `draw_bullets` |
| `render/enemy_render.h` | `draw_enemies`, `unload_enemy_textures` |
| `render/stage_select_render.h/.cpp` | `draw_stage_select`: frames, lines, cursor, status box |
| `render/continue_render.h/.cpp` | `draw_continue_prompt`: the continue prompt over the playfield. Draws only |

Render headers must include the gameplay headers for any type they name. For example, `player_render.h` includes `gameplay/player.h` for `Player`.

## Constants

- `kPlayW`, `kPlayH`: playfield size in logic units, 384 × 448 (Touhou's 6:7 playfield). One unit is one original Touhou pixel. Declared in `render/layout.h`.
- `kHudW`: width of the HUD in screen pixels, 240.
- The initial window is 858 × 721 and resizable.
- Each bullet tracker holds up to 2048 bullets (`BulletTracker(2048, kPlayW, kPlayH)`).
- The pattern runtime holds up to 100 active patterns. This is a placeholder and will move to `tuning.json`.
- Title buttons are 240 × 56 screen pixels, 16 pixels apart. The first button's top edge is at 55% of the window height.
- The player's lives are set to `tuning.max_lives` at the start of a run, and again on each continue.

## Layout

`struct Layout` holds:

- `scale`: screen pixels per logic unit.
- `play`: the playfield rectangle on screen.
- `hud`: the HUD rectangle on screen, to the right of the playfield.

`ComputeLayout(winW, winH)` picks the largest scale that fits the playfield height and leaves `kHudW` for the HUD. It clamps the scale to at least 1.0. The playfield is anchored at the top-left.

`ToScreen(layout, x, y)` converts logic coordinates to screen pixels. Use it only when drawing.

## Input

Keys, by screen:

| Key | Title | Stage | Stage select | Other steps |
|---|---|---|---|---|
| Up, Down | Move the title cursor | | | |
| Arrow keys or WASD | | Move | Move the cursor | |
| Space | | Fire (held) | | |
| Enter | Press the highlighted button | Yes in the continue prompt | Start the cursor's stage. Yes in a dialog | Continue to the next screen |
| Escape | Quit the game | No in the continue prompt (ends the run) | Ask whether to leave the run. No in a dialog | |

Mouse: hovering a title button moves the cursor onto it. A left click presses it.

### Keys handled by raylib

raylib closes the window on Escape by default. `main` calls `SetExitKey(KEY_NULL)` at startup, so Escape reaches the stage select dialogs and the continue prompt. The title screen checks for Escape itself and breaks out of the main loop, so Escape still quits from the title.

### Title input

On the `Screen::Title` screen, `main` keeps `title_selected` (a `TitleButton`). Each frame:

1. Escape breaks out of the main loop.
2. Up and Down move `title_selected`, wrapping at the ends, using `MoveTitleSelection`.
3. If the mouse is over a button, `title_selected` becomes that button.
4. Enter, or a left click on a button, activates `title_selected`. START GAME creates `PlayState(db)` in Run mode. PRACTICE MODE creates `PlayState(db, SelectMode::Practice)`. Both switch to the run screen.

`title_selected` is kept between visits to the title, so the cursor stays where it was left.

### Gameplay input

`main.cpp` builds a `PlayerInput` each frame while on the `Stage` step, unless the continue prompt is open:

```cpp
struct PlayerInput {
    double dx, dy;             // movement direction
    bool moving_diagonally;
    bool slow_mode;
    bool fire_held;            // Space
};
```

The direction comes from `read_direction()` in `platform/input.h`, which returns a `Direction` struct. Gameplay code never reads the keyboard. It only receives `PlayerInput`.

While the continue prompt is open, `main` reads Enter and Escape instead and calls `continue_prompt_input`. `update_stage` is not called in that case:

```cpp
case RunStep::Stage:
    if (play->dialog == Dialog::ConfirmContinue) {
        continue_prompt_input(*play, IsKeyPressed(KEY_ENTER), IsKeyPressed(KEY_ESCAPE));
    } else {
        update_stage(*play, read_player_input(), dt);
    }
    break;
```

### Stage select input

On the `StageSelect` step, `main` calls:

```cpp
stage_select_input(*play,
                   read_cursor_move(),          // std::optional<CursorMove>
                   IsKeyPressed(KEY_ENTER),
                   IsKeyPressed(KEY_ESCAPE));
```

`read_cursor_move()` returns the first arrow or WASD press this frame, once per press. Holding a key does not repeat it. Do not also call `confirm` on this step, or Enter is handled twice.

## Gameplay State

### PlayState

Defined in `gameplay/play_state.h`. Owns everything one run or practice session needs.

| Member | Type | Notes |
|---|---|---|
| `db` | `const ContentDatabase&` | Must outlive the state |
| `mode` | `const SelectMode` | `Run` or `Practice`. Set by the constructor and never changed |
| `player_tracker` | `BulletTracker` | Player bullets |
| `enemy_tracker` | `BulletTracker` | Enemy bullets |
| `patterns` | `PatternRuntime` | Active enemy patterns. Cleared on a continue, a stage start, and an abandoned stage |
| `player` | `Player` | Fires into `player_tracker`. Ship is hardcoded to `"fighter_jet"`. Always fresh. Its lives are restored on a continue |
| `run` | `Run` | Progression, bought upgrades, the clear hookup, and the run's `ContinueState`. Not called in Practice |
| `rng` | `Rng` | The run's random numbers |
| `step` | `RunStep` | Which screen the run is on |
| `stage_id`, `difficulty` | | The current stage visit |
| `plan` | `std::optional<StagePlan>` | Engaged while a stage is running |
| `stage` | `std::optional<StageRunner>` | Engaged while a stage is running |
| `post` | `std::optional<PostStageFlow>` | Engaged between a stage's end and the next stage |
| `select` | `std::optional<StageSelectState>` | Engaged while on the stage select screen |
| `dialog` | `Dialog` | `None`, `ConfirmReplay`, `ConfirmExit`, or `ConfirmContinue`. While `ConfirmContinue` is open the stage is frozen |
| `last_clear` | `std::optional<LastClear>` | The stage just cleared. Starts the line on stage select. Never set in Practice |
| `ending` | `std::optional<Ending>` | Set when the final stage is cleared |

Members are declared in construction order. The constructor initializes `db`, `mode`, `player_tracker`, `enemy_tracker`, `player`, and `run` in that order. The rest use their default initializers.

The constructor signature is `PlayState(const ContentDatabase& db, SelectMode mode = SelectMode::Run)`. It adds the ship's starting weapon, then opens the stage select screen. A new run or practice session therefore starts on stage select.

### RunStep

| Step | Drawn by | Enter does |
|---|---|---|
| `StageSelect` | `draw_stage_select`, the HUD frame, and the dialog if one is open | Handled by `stage_select_input` |
| `Stage` | Playfield frame, HUD frame, player, both bullet trackers, enemies while a wave runs. The continue prompt when it is open | Nothing. Input is read every frame. While the continue prompt is open, Enter and Escape go to `continue_prompt_input` |
| `Results` | Placeholder heading and hint | `confirm` |
| `Shop` | Placeholder heading and hint | `confirm` |
| `Ending` | Placeholder heading, "SECRET ENDING" or "BAD ENDING" | `confirm` |
| `Over` | Nothing | Main discards the run and returns to the title |

### Stage select flow

- `open_stage_select` builds the screen with `build_stage_select`, passing `mode`, the run's progression, the current lives, and `last_clear`. It sets the step to `StageSelect`. It is called from the constructor, from `sync_step` when the post-stage flow reaches `StageSelect`, and from the Practice branch of the zero-lives handling.
- In Practice, `build_stage_select` marks every frame as enterable and ignores progression. `last_clear` is always empty, so no line is drawn.
- `build_stage_select` is called with `hard_locked = false`. A continue does not lock any stage, so hard frames stay selectable.
- `stage_select_input` handles one frame. With a dialog open, Enter means yes and Escape means no, and moves are ignored. With no dialog, Escape opens `ConfirmExit`, a move moves the cursor, and Enter calls `enter_selected_frame`.
- `enter_selected_frame` does nothing for a frame that is not enterable. For a replay it opens `ConfirmReplay`. Otherwise it starts the stage. In Practice no frame is a replay, so Enter starts the stage directly.
- `answer_dialog` clears the dialog. `ConfirmExit` with yes sets the step to `Over`, which returns to the title in both modes. `ConfirmReplay` with yes starts the stage under the cursor.
- `start_stage` clears `select` and `dialog`. Callers copy the frame's id and difficulty before calling it, since clearing `select` would otherwise destroy the frame they are reading.

### Stage start

`start_stage(s, id, d)`:

1. Looks up the stage and variant. Returns if the variant is missing.
2. In Run mode only, calls `run.begin_stage(id)`. Returns if the run refuses. A replay takes its life here. Practice skips this step, so it takes no life and is never refused by progression.
3. Clears the previous visit's state: the stage, plan, post-stage flow, select state, dialog, both bullet trackers, and the pattern runtime.
4. Builds the plan and the stage runner.
5. Sets `step = Stage` and calls `stage->next()` to start the first wave.

### update_stage

`update_stage(s, input, dt)` runs once per frame, only on the `Stage` step. In order:

1. If the continue prompt is open, returns immediately. Nothing moves, fires, ticks, or updates while the prompt is open.
2. Player speed, movement, and shooting.
3. If the current wave has already ended, `advance_after_wave` starts the next event and returns.
4. `stage->tick(world)`. If that ended the wave, returns. This frame's shots and pattern starts are dropped.
5. Starts each pattern requested this frame, skipping any whose owner has died.
6. `spawn_enemy_bullets` turns the stage's shots into enemy bullets. Both trackers move.
7. `resolve_player_hits` applies player bullet hits to enemies. Then the dead are swept.
8. `patterns.update` runs. It is given a callback that checks whether an enemy handle is still alive.
9. `resolve_enemy_hits` applies enemy bullet hits to the player. It prints a debug line when a life is lost.
10. `handle_zero_lives` runs. If lives are at 0, the continue flow starts (see Continue prompt).

When the boss is active, `update_boss` runs instead of steps 3 to 9. It also calls `handle_zero_lives` after a player hit. If that call pauses or abandons the stage, `update_boss` returns for the frame.

### Continue prompt

A continue is offered when the player's lives reach 0 in Run mode. A continue restores lives, clears the screen once, and lets the stage resume where it stopped. Continues are unlimited.

**The check.** `handle_zero_lives(s)` runs after any hit that can take a life, currently enemy bullets in both `update_stage` and `update_boss`. If lives are above 0 it does nothing. Otherwise it calls `on_zero_lives(s.mode)`:

- **Run:** `Dialog::ConfirmContinue` opens. The stage is frozen until the prompt is answered.
- **Practice:** `abandon_stage` runs, lives are restored to `tuning.max_lives`, and the session returns to stage select. No prompt is shown, and nothing is recorded.

**Answering the prompt.** `continue_prompt_input(s, enter, escape)` runs only while the step is `Stage` and the dialog is `ConfirmContinue`:

- **Enter (yes):** `apply_continue` is called with the run's `ContinueState`, `tuning.max_lives`, both bullet trackers, and the pattern runtime. It sets `used` to true, clears the bullets and patterns once, and returns `max_lives`. The player's lives are set to that value and the dialog closes.
- **Escape (no):** the dialog closes and the step becomes `Over`, which returns to the title.

**What a continue keeps.** Enemies, the boss, the wave, spell timers, score, currency, weapons and levels, bought upgrades, stage unlocks, and the cleared set are all unchanged. A continue does not lock any stage.

**Boss spells.** A life lost during a spell blocks that spell's capture, as it always did. A continue does not add a capture bonus for the interrupted spell.

**Ending.** The continued flag is read at the final clear, in `finish_stage`. A run that used a continue gets the bad ending, regardless of the difficulty of the stage before the final one. This is the only effect a continue has beyond the restored lives.

**Practice abandon.** `abandon_stage` pays any pending capture bonuses, releases the stage, plan, boss, and boss pool, and clears the bullets. It does not record a clear and does not touch progression.

## After a stage

`advance_after_wave` starts the next event. A boss event calls `on_boss_defeated` at once, since there is no boss fight yet. When the stage completes, `finish_stage` runs:

1. In Run mode, for the final stage, reads `last_cleared_difficulty()` before the clear. The ending depends on it.
2. In Run mode, calls `run.on_stage_cleared(stage, difficulty)` and sets `last_clear` to the stage and difficulty just played. Practice does neither, so nothing is recorded and no line is drawn.
3. For the final stage, sets `ending`. In Run mode it comes from `select_ending(source, !continued(run.continues()))`, so any continue forces the bad ending. In Practice it is always `Ending::Bad`, because a practice session cannot be a 1CC.
4. Resets the stage and plan, creates the post-stage flow with `practice` set to the mode, and calls `sync_step`.

The post-stage flow in Practice skips the shop. A non-final stage goes Results, then stage select. The final stage goes Results, then Ending, then stage select.

`sync_step` maps the post-stage step onto `RunStep`. `StageSelect` calls `open_stage_select`, so the screen rebuilds with the new line in Run mode.

## Drawing

`main.cpp` draws each frame between `BeginDrawing` and `EndDrawing`, after the logic for that frame:

- **Title:** `DrawTitle(winW, winH, title_selected)` draws the title text and both buttons, with the selected button highlighted.
- **Stage:** `DrawPlayfieldFrame`, `DrawHudFrame`, `draw_player`, `draw_bullets` for the player's bullets, `draw_bullets` for the enemy bullets, then `draw_enemies` if a wave is running. If the continue prompt is open, `draw_continue_prompt(layout)` is the last call.
- **StageSelect:** `DrawHudFrame`, then `draw_stage_select` if `select` is engaged, then the playfield border, then `DrawStageDialog` if a dialog is open.
- **Results, Shop, Ending:** `DrawPlaceholderScreen` with a heading and a hint.

`DrawStageDialog` dims the playfield and draws a box with the message and "Enter: yes     Escape: no". The message is "This stage costs one life. Start it?" for a replay, and "Leave this run and return to the title?" for an exit.

`draw_continue_prompt` dims only `layout.play`, so the HUD stays visible. It draws its own box and text, with "CONTINUE?" and "Enter: yes     Escape: no". It must be the last draw call in the Stage branch. Anything drawn after it, including the playfield fill, covers it.

Drawing reads state and never changes it.

## Title Screen

Implemented in `render/titlescreen_render.h/.cpp`, with input handled in `main.cpp`.

- `TitleButton` is `Start` (START GAME) or `Practice` (PRACTICE MODE), in stacking order. `kTitleButtonCount` is 2.
- `TitleButtonRect(winW, winH, button)` returns the button rectangle. Buttons are centred horizontally and stacked from 55% of the window height.
- `TitleButtonAt(winW, winH, point)` returns the button under a point, or nothing. `main` uses it for hover and click.
- `DrawTitle(winW, winH, selected)` draws the title text, then both buttons. The selected button has the lighter fill. It clears the background itself.
- Up and Down move the cursor. Hover moves the cursor. Enter or a click activates it.
- Escape quits the game.

## Main Loop

1. Read the frame time, capped at 0.05 seconds, the window size, and the layout.
2. On the title screen, handle Escape, cursor movement, hover, and activation (see Title input).
3. On the run screen, switch on `play->step`:
   - `Stage`: if the continue prompt is open, call `continue_prompt_input`. Otherwise read the keyboard into `PlayerInput` and call `update_stage`.
   - `StageSelect`: call `stage_select_input`.
   - `Results`, `Shop`, `Ending`: Enter calls `confirm`.
   - `Over`: destroy the run and return to the title.
4. Begin drawing. Draw the title or the screen for the current step, with the continue prompt last during a stage.
5. End drawing.

On exit, `main` calls `unload_enemy_textures`, `unload_stage_select_textures`, and `CloseWindow`.

## Known Limitations

- **Results, Shop, and Ending are placeholders.** The shop cannot buy anything, and the ending shows fixed headings rather than the text in `endings.json`.
- **Bosses are placeholders.** The boss counts as defeated when the waves run out.
- **Cutscenes are not played.** Cutscene ids are returned and ignored.
- **Practice has no persistent state.** Nothing from a Practice session is saved, and it is not shown anywhere after it ends.
- **Dialogs are drawn in `main.cpp`.** They are not in the stage select renderer. Moving them there is an option if the renderer should own all of the screen.
- **Stage pictures load on first draw.** `draw_stage_select` loads each picture from `Data/textures/` the first time it is shown. The path is fixed to `Data/`, the same folder `main` loads content from.
- **Escape does nothing during a stage**, except answer the continue prompt, where it means no and ends the run.
- **Contact damage is not applied.** Enemy and boss body contact does not reduce lives yet. When it is added, it must call `handle_zero_lives` after reducing lives.
- **Continue state is not saved.** `run.continues().used` must be written to the run record once suspend exists. Without it, a resumed run would lose the bad-ending rule.
- **`continues` in `tuning.json` is no longer read.** It should be removed from the data and the loader.
- **Debug output.** `resolve_enemy_hits` prints a line each time the player loses a life. Remove it before release.

## Change Log

- Gameplay moved out of `main.cpp` into `PlayState`, `update_stage`, and `stage_select_input`.
- `main.cpp` routes input by `RunStep`, and no longer calls `update_playing` or `wave`.
- `RunStep` gained `StageSelect` in place of the auto-picked stage. Enter on that step goes through `stage_select_input`.
- The stage select screen is drawn with `draw_stage_select`. Its replay and exit dialogs are drawn by `DrawStageDialog`.
- Escape is no longer a raylib exit key during a run. `SetExitKey(KEY_NULL)` is set, and Escape quits only from the title.
- `PlayState` gained `select`, `dialog`, and `last_clear`. `finish_stage` sets `last_clear`.
- `choose_next_stage` was removed.
- The player's bullets and the enemy bullets are drawn in separate calls.
- The title screen has two buttons, START GAME and PRACTICE MODE. Its layout, hit-testing, and drawing moved to `render/titlescreen_render.h/.cpp`. Up and Down move the cursor, and hover follows the mouse.
- `PlayState` gained `mode` (`SelectMode`). Practice skips `begin_stage` and `on_stage_cleared`, does not set `last_clear`, always gives the bad ending, and creates its post-stage flow with `practice` set.
- `StartButtonRect` and the title drawing in `main.cpp` were replaced by the title render module.
- Continue system added. `gameplay/continues.h/.cpp` holds `ContinueState` and the continue logic. `Run` owns the state and exposes it through `continues()`.
- `Dialog::ConfirmContinue` added. `handle_zero_lives`, `abandon_stage`, and `continue_prompt_input` added to `play_state.cpp`. `update_stage` returns early while the prompt is open.
- `Player::set_lives` added. Lives are restored on continue and on a Practice abandon.
- `finish_stage` uses `!continued(run.continues())` for `one_credit`, replacing the hardcoded `true`.
- `build_stage_select` is called with `hard_locked = false`. Continues no longer lock hard stages.
- `draw_continue_prompt` added in `render/continue_render.h/.cpp`, drawn last in the Stage branch.
