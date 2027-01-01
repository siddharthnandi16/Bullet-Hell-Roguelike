# Code Documentation

## Overview

`main.cpp` runs the window and the main loop. It has three top-level screens, set by `Screen`:

- **Title:** the menu, with START GAME, PRACTICE MODE, and SETTINGS.
- **Run:** a run in progress. A run is one `PlayState`, created when START GAME or PRACTICE MODE is chosen and destroyed when the run returns to the title. A `PlayState` is either a **Run** (START GAME, a real playthrough with progression) or a **Practice** session (PRACTICE MODE, any stage at either difficulty with nothing recorded).
- **Settings:** the controls menu, opened from the title. It edits a copy of the bindings and saves them when it closes. See the Settings screen section.

Inside a run, the current `RunStep` decides what is on screen and what input does:

| Step | What happens | Input handled by |
|---|---|---|
| `StageSelect` | The stage select screen | `stage_select_input` |
| `Stage` | Gameplay | `update_stage` |
| `Stage` with the pause menu open | Paused, with the pause menu on screen | Fixed keys in `main` (see Pause menu) |
| `Stage` with the continue prompt open | Paused, with the prompt on screen | `continue_prompt_input` |
| `Results` | Results screen | `confirm` (Enter) |
| `Shop` | Shop screen | `update_shop` with `read_shop_keys()` |
| `Ending` | Placeholder screen | `confirm` (Enter) |
| `Over` | The run is finished | `main` returns to the title |

Gameplay logic lives in `gameplay/play_state.cpp`. `main.cpp` reads the keyboard, calls those functions, and draws the result. Nothing in `play_state.cpp` calls raylib.

## Files

| File | Role |
|---|---|
| `main.cpp` | Window, screen routing, title input, run input, settings input, drawing, main loop, stage select dialogs |
| `render/titlescreen_render.h/.cpp` | `TitleButton`, `TitleButtonRect`, `TitleButtonAt`, `DrawTitle`. The title screen's layout, hit-testing, and drawing. No game logic |
| `gameplay/play_state.h/.cpp` | `PlayState`, `RunStep`, `Dialog`, `PlayerInput`, `update_stage`, `stage_select_input`, `continue_prompt_input`, `confirm`, `update_shop` |
| `gameplay/continues.h/.cpp` | `ContinueState`, `ZeroLivesAction`, `on_zero_lives`, `apply_continue`, `continued`. No raylib |
| `run/run.h/.cpp` | `Run`. Owns the run's `ContinueState`, exposed through `continues()` |
| `run/stage_select.h/.cpp` | Stage select logic: frames, status, cursor, line colour. No raylib |
| `platform/controls.h/.cpp` | `Action`, `Controls`, `default_controls`, `load_controls`, `save_controls`, `action_name`, `key_name`. Key names are in `kKeyNames` |
| `platform/default_controls.txt` | Reference copy of the default bindings. Not read automatically |
| `platform/controls.txt` | The live bindings file. Read at startup. Written when the Settings screen closes |
| `platform/input.h/.cpp` | `read_direction(const Controls&)`, which returns a `Direction` for movement and slow mode |
| `platform/settings_menu.h/.cpp` | `SettingsState`, `open_settings`, `settings_update`. Menu logic for the Settings screen. No drawing |
| `platform/stage_select_input.h/.cpp` | `read_cursor_move()`, which returns one move per key press on the stage select screen |
| `render/settings_render.h/.cpp` | `draw_settings`. Draws the Settings screen |
| `render/pause.h/.cpp` | `draw_pause_menu`. Draws the pause menu over the playfield. Draws only |
| `render/layout.h` | `Layout`, `ComputeLayout`, `ToScreen` |
| `render/player_render.h` | `draw_player` |
| `render/bullet_render.h` | `draw_bullets` |
| `render/enemy_render.h` | `draw_enemies`, `unload_enemy_textures` |
| `render/stage_select_render.h/.cpp` | `draw_stage_select`: frames, lines, cursor, status box |
| `render/continue_render.h/.cpp` | `draw_continue_prompt`: the continue prompt over the playfield. Draws only |
| `render/shop_render.h` | `draw_shop` |
| `render/draw_results.h` | `results_render::draw_results` |
| `run/save.h/.cpp` | `write_text_atomic`, used by `save_controls` |

Render headers must include the gameplay headers for any type they name. For example, `player_render.h` includes `gameplay/player.h` for `Player`.

## Constants

- `kPlayW`, `kPlayH`: playfield size in logic units, 384 × 448 (Touhou's 6:7 playfield). One unit is one original Touhou pixel. Declared in `render/layout.h`.
- `kHudW`: width of the HUD in screen pixels, 240.
- The initial window is 858 × 721 and resizable.
- Each bullet tracker holds up to 2048 bullets (`BulletTracker(2048, kPlayW, kPlayH)`).
- The pattern runtime holds up to 100 active patterns. This is a placeholder and will move to `tuning.json`.
- Title buttons are 240 × 56 screen pixels, 16 pixels apart. The first button's top edge is at 55% of the window height. There are three buttons.
- `kControlsPath` is `"platform/controls.txt"`. The path is relative to the working directory, which must be `src/` for the file to be found. See Controls.
- The player's lives are set to `tuning.max_lives` at the start of a run, and again on each continue.

## Layout

`struct Layout` holds:

- `scale`: screen pixels per logic unit.
- `play`: the playfield rectangle on screen.
- `hud`: the HUD rectangle on screen, to the right of the playfield.

`ComputeLayout(winW, winH)` picks the largest scale that fits the playfield height and leaves `kHudW` for the HUD. It clamps the scale to at least 1.0. The playfield is anchored at the top-left.

`ToScreen(layout, x, y)` converts logic coordinates to screen pixels. Use it only when drawing.

## Controls

`main` loads the bindings once, before the main loop:

```cpp
Controls controls = load_controls(kControlsPath);
```

Gameplay reads actions through `controls`, never raw keys. The bindings are replaced only when the Settings screen saves successfully, so gameplay always uses the last saved set.

Default bindings (`platform/default_controls.txt`):

| Action | Default keys | Used for |
|---|---|---|
| `up`, `down`, `left`, `right` | UP/W, DOWN/S, LEFT/A, RIGHT/D | Movement |
| `fire` | SPACE | Hold to fire |
| `slow` | LSHIFT | Slow movement |
| `bomb` | X | Reserved. Bombs are not built yet |

Each action can have several keys, and the file can list them comma-separated. See `controls_and_settings_documentation.md` for the file format, key names, and the rebinding rules.

## Input

Keys, by screen. Gameplay and the Settings screen use the bound keys from `controls`. Navigation, Enter, and Escape are fixed.

| Key | Title | Stage | Stage select | Pause menu | Settings | Other steps |
|---|---|---|---|---|---|---|
| Up, Down | Move the title cursor | | Move the cursor (arrows, WASD) | Move the pause cursor | Move the row cursor | |
| Movement bindings (default arrows or WASD) | | Move | | | | |
| Fire binding (default Space) | | Fire (held) | | | | |
| Slow binding (default Left Shift) | | Slow movement | | | | |
| Enter | Press the highlighted button | Yes in the continue prompt | Start the cursor's stage. Yes in a dialog | Activate the highlighted option | Change the selected row, or activate Reset or Back | Continue to the next screen |
| Escape | Quit the game | Open the pause menu. No in the continue prompt (ends the run) | Ask whether to leave the run. No in a dialog | Resume | Cancel a key capture, or close the menu and save | |

Mouse: hovering a title button moves the cursor onto it. A left click presses it.

### Keys handled by raylib

raylib closes the window on Escape by default. `main` calls `SetExitKey(KEY_NULL)` at startup, so Escape reaches the stage, the pause menu, the stage select dialogs, the continue prompt, and the Settings screen. The title screen checks for Escape itself and breaks out of the main loop, so Escape still quits from the title.

### Title input

On the `Screen::Title` screen, `main` keeps `title_selected` (a `TitleButton`). Each frame:

1. Escape breaks out of the main loop.
2. Up and Down move `title_selected`, wrapping at the ends, using `MoveTitleSelection`.
3. If the mouse is over a button, `title_selected` becomes that button.
4. Enter, or a left click on a button, activates `title_selected`:
   - `Start` creates `PlayState(db)` in Run mode and switches to the run screen.
   - `Practice` creates `PlayState(db, SelectMode::Practice)` and switches to the run screen.
   - `Settings` calls `open_settings(controls)` and switches to the Settings screen.

`title_selected` is kept between visits to the title, so the cursor stays where it was left.

### Gameplay input

`main.cpp` builds a `PlayerInput` each frame while on the `Stage` step, unless the continue prompt or the pause menu is open:

```cpp
struct PlayerInput {
    double dx, dy;             // movement direction
    bool moving_diagonally;
    bool slow_mode;
    bool fire_held;
};
```

The direction comes from `read_direction(controls)` in `platform/input.h`, which returns a `Direction` struct. The fire state comes from `controls.down(Action::Fire)`. Gameplay code never reads the keyboard. It only receives `PlayerInput`.

```cpp
PlayerInput input;
const Direction dir = read_direction(controls);
input.dx = dir.dx;
input.dy = dir.dy;
input.moving_diagonally = dir.moving_diagonally;
input.slow_mode = dir.slow_mode;
input.fire_held = controls.down(Action::Fire);
update_stage(*play, input, dt);
```

While the continue prompt is open, `main` reads Enter and Escape instead and calls `continue_prompt_input`. `update_stage` is not called in that case. While the pause menu is open, `main` handles the pause keys and `update_stage` is not called either (see Pause menu).

```cpp
case RunStep::Stage:
    if (play->dialog == Dialog::ConfirmContinue) {
        continue_prompt_input(*play, IsKeyPressed(KEY_ENTER), IsKeyPressed(KEY_ESCAPE));
    } else if (play->paused) {
        // pause menu keys, see Pause menu
    } else if (IsKeyPressed(KEY_ESCAPE)) {
        play->paused = true;
        play->pause_option = PauseOption::Resume;
    } else {
        // build PlayerInput from controls and call update_stage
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

`read_cursor_move()` returns the first arrow or WASD press this frame, once per press. Holding a key does not repeat it. Do not also call `confirm` on this step, or Enter is handled twice. The stage select cursor uses fixed keys, not the bindings.

## Pause menu

Escape during a stage opens the pause menu. It has two options, in this order:

| Option | Enum value | Enter does |
|---|---|---|
| Resume | `PauseOption::Resume` | Closes the menu. The stage continues where it stopped |
| Return to title | `PauseOption::ReturnToTitle` | Sets the step to `Over`, which returns to the title. Nothing is recorded |

While paused:

- Up or Down toggles `pause_option` between the two options.
- Escape resumes. The option cursor is reset to Resume when the menu next opens.
- Enter activates the highlighted option. Either way, `paused` is cleared.
- `update_stage` is not called, so nothing moves, fires, or ticks.
- The menu is not shown while the continue prompt is open. The prompt takes priority.

The pause menu uses the fixed keys above. It does not read `controls`.

`draw_pause_menu(layout, play->pause_option)` is drawn last in the Stage branch, after the playfield and the HUD. Like the continue prompt, it draws only.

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
| `paused` | `bool` | True while the pause menu is open. The stage is frozen |
| `pause_option` | `PauseOption` | `Resume` or `ReturnToTitle`. Reset to `Resume` when the menu opens |
| `last_clear` | `std::optional<LastClear>` | The stage just cleared. Starts the line on stage select. Never set in Practice |
| `ending` | `std::optional<Ending>` | Set when the final stage is cleared |

Members are declared in construction order. The constructor initializes `db`, `mode`, `player_tracker`, `enemy_tracker`, `player`, and `run` in that order. The rest use their default initializers.

The constructor signature is `PlayState(const ContentDatabase& db, SelectMode mode = SelectMode::Run)`. It adds the ship's starting weapon, then opens the stage select screen. A new run or practice session therefore starts on stage select.

### RunStep

| Step | Drawn by | Enter does |
|---|---|---|
| `StageSelect` | `draw_stage_select`, the HUD frame, and the dialog if one is open | Handled by `stage_select_input` |
| `Stage` | Playfield frame, HUD frame, player, both bullet trackers, enemies while a wave runs. The continue prompt or the pause menu when open | Nothing. Input is read every frame. While the continue prompt is open, Enter and Escape go to `continue_prompt_input`. While paused, the pause keys apply |
| `Results` | `results_render::draw_results` | `confirm` |
| `Shop` | `draw_shop` | `update_shop` with `read_shop_keys()` |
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
3. Clears the previous visit's state: the stage, plan, post-stage flow, select state, dialog, pause state, both bullet trackers, and the pattern runtime.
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

## Settings screen

SETTINGS on the title screen opens the controls menu. `main` holds it as `std::optional<SettingsState> settings`, created by `open_settings(controls)` and destroyed when the menu closes.

**Working copy.** The menu edits `settings->working`, a copy of `controls`. Gameplay keeps using `controls` until the menu saves.

**Rows.** One row per action, then "Reset to defaults", then "Back":

| Row | Enter does |
|---|---|
| Each action | Starts capturing a key for that action |
| Reset to defaults | Replaces the working copy with `default_controls()`. Nothing is saved until the menu closes |
| Back | Closes the menu and saves |

Up and Down move the row cursor with wraparound.

**Capturing.** While capturing, the next key pressed is applied to the selected action. A key is rejected if it is Enter, if it is not in the key name table, or if it would leave another action with no keys. Escape cancels the capture. Escape is handled before a key is bound, so it can't be bound. See the controls documentation for the full rules.

**Closing.** Escape, when not capturing, and the Back row both close the menu and save.

```cpp
if (r == SettingsResult::Close) {
    try {
        save_controls(settings->working, kControlsPath);
        controls = settings->working;   // gameplay now uses the new bindings
        settings.reset();
        screen = Screen::Title;
    } catch (const DataError& e) {
        settings->message = std::string("Could not save: ") + e.what();
    }
}
```

If the save fails, the menu stays open and shows the error. The gameplay bindings are not changed, so the player can try again.

**Key queue.** `main` drains `GetKeyPressed()` on every frame of the Settings screen, and passes the key to `settings_update` only while capturing. Otherwise a key pressed before capture starts could be taken as the new binding.

```cpp
const int key = GetKeyPressed();
const SettingsResult r = settings_update(*settings,
                                         settings->capturing ? key : 0,
                                         IsKeyPressed(KEY_UP),
                                         IsKeyPressed(KEY_DOWN),
                                         IsKeyPressed(KEY_ENTER),
                                         IsKeyPressed(KEY_ESCAPE));
```

**Menu keys.** Up, Down, Enter, and Escape are fixed on this screen and are not remapped.

## Drawing

`main.cpp` draws each frame between `BeginDrawing` and `EndDrawing`, after the logic for that frame:

- **Title:** `DrawTitle(winW, winH, title_selected)` draws the title text and all three buttons, with the selected button highlighted.
- **Settings:** `draw_settings(*settings, winW, winH)`.
- **Stage:** `DrawPlayfieldFrame`, `DrawHudFrame`, `draw_player`, `draw_bullets` for the player's bullets, `draw_bullets` for the enemy bullets, then `draw_enemies` if a wave is running. If the continue prompt is open, `draw_continue_prompt(layout)` is drawn next. If the pause menu is open, `draw_pause_menu(layout, play->pause_option)` is drawn last. Each of these must be the last thing drawn in its case, or later draws cover it.
- **StageSelect:** `DrawHudFrame`, then `draw_stage_select` if `select` is engaged, then the playfield border, then `DrawStageDialog` if a dialog is open.
- **Results:** `results_render::draw_results(play->run.ledger(), play->player, lives lost, winW, winH)`.
- **Shop:** `draw_shop(*play->shop, play->run, play->shop_screen, layout, db.palette)` if a shop is open.
- **Ending:** `DrawPlaceholderScreen` with the ending heading and a hint.

`DrawStageDialog` dims the playfield and draws a box with the message and "Enter: yes     Escape: no". The message is "This stage costs one life. Start it?" for a replay, and "Leave this run and return to the title?" for an exit.

`draw_continue_prompt` dims only `layout.play`, so the HUD stays visible. It draws its own box and text, with "CONTINUE?" and "Enter: yes     Escape: no".

Drawing reads state and never changes it.

## Title Screen

Implemented in `render/titlescreen_render.h/.cpp`, with input handled in `main.cpp`.

- `TitleButton` is `Start` (START GAME), `Practice` (PRACTICE MODE), or `Settings` (SETTINGS), in stacking order. `kTitleButtonCount` is 3.
- `TitleButtonRect(winW, winH, button)` returns the button rectangle. Buttons are centred horizontally and stacked from 55% of the window height.
- `TitleButtonAt(winW, winH, point)` returns the button under a point, or nothing. `main` uses it for hover and click.
- `DrawTitle(winW, winH, selected)` draws the title text, then all three buttons. The selected button has the lighter fill. It clears the background itself.
- Up and Down move the cursor. Hover moves the cursor. Enter or a click activates it.
- Escape quits the game.

## Main Loop

1. Read the frame time, capped at 0.05 seconds, the window size, and the layout.
2. On the title screen, handle Escape, cursor movement, hover, and activation (see Title input).
3. On the Settings screen, drain the key queue and call `settings_update`. Save and close when it returns `Close` (see Settings screen).
4. On the run screen, switch on `play->step`:
   - `Stage`: if the continue prompt is open, call `continue_prompt_input`. If paused, handle the pause keys. If Escape is pressed, open the pause menu. Otherwise build `PlayerInput` from `controls` and call `update_stage`.
   - `StageSelect`: call `stage_select_input`.
   - `Results`: Enter calls `confirm`.
   - `Shop`: call `update_shop` with `read_shop_keys()`.
   - `Ending`: Enter calls `confirm`.
   - `Over`: destroy the run and return to the title.
5. Begin drawing. Draw the title, the Settings screen, or the screen for the current step, with any overlays last.
6. End drawing.

On exit, `main` calls `unload_enemy_textures`, `unload_stage_select_textures`, and `CloseWindow`.

## Known Limitations

- **Ending is a placeholder.** It shows fixed headings rather than the text in `endings.json`.
- **Bosses are placeholders.** The boss counts as defeated when the waves run out.
- **Cutscenes are not played.** Cutscene ids are returned and ignored.
- **Practice has no persistent state.** Nothing from a Practice session is saved, and it is not shown anywhere after it ends.
- **Dialogs are drawn in `main.cpp`.** They are not in the stage select renderer. Moving them there is an option if the renderer should own all of the screen.
- **Stage pictures load on first draw.** `draw_stage_select` loads each picture from `Data/textures/` the first time it is shown. The path is fixed to `Data/`, the same folder `main` loads content from.
- **Controls path is relative.** `kControlsPath` is `platform/controls.txt`, relative to the working directory. The game falls back to defaults on load if the file is not found, and Settings fails to save with "could not open for writing" in that case. Release builds should use a path next to the executable or in the user's app data folder.
- **Settings always saves on close.** Escape does not discard changes.
- **Menu keys are fixed.** Up, Down, Enter, and Escape on the title, pause, stage select, and Settings screens cannot be rebound.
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
- The title screen's layout, hit-testing, and drawing moved to `render/titlescreen_render.h/.cpp`. Up and Down move the cursor, and hover follows the mouse.
- `PlayState` gained `mode` (`SelectMode`). Practice skips `begin_stage` and `on_stage_cleared`, does not set `last_clear`, always gives the bad ending, and creates its post-stage flow with `practice` set.
- `StartButtonRect` and the title drawing in `main.cpp` were replaced by the title render module.
- Continue system added. `gameplay/continues.h/.cpp` holds `ContinueState` and the continue logic. `Run` owns the state and exposes it through `continues()`.
- `Dialog::ConfirmContinue` added. `handle_zero_lives`, `abandon_stage`, and `continue_prompt_input` added to `play_state.cpp`. `update_stage` returns early while the prompt is open.
- `Player::set_lives` added. Lives are restored on continue and on a Practice abandon.
- `finish_stage` uses `!continued(run.continues())` for `one_credit`, replacing the hardcoded `true`.
- `build_stage_select` is called with `hard_locked = false`. Continues no longer lock hard stages.
- `draw_continue_prompt` added in `render/continue_render.h/.cpp`, drawn last in the Stage branch.
- Pause menu added. Escape during a stage sets `paused`, and `PauseOption` chooses Resume or Return to title. `draw_pause_menu` added in `render/pause.h/.cpp`.
- Settings screen added. `Screen::Settings`, `settings_menu` logic, `draw_settings`, and a third title button, SETTINGS. The title now has three buttons.
- Gameplay input uses rebindable actions. `controls` is loaded once from `platform/controls.txt` and used by `read_direction` and `Action::Fire`. It was previously read from the file every frame.
- The title's Enter handling switches on the button. Previously any button other than START GAME started Practice.
- Results and Shop are drawn and updated by the render and shop modules, as shown in the Main loop and RunStep tables. Their detailed behaviour is not documented here.
