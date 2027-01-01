# Controls and Settings Documentation

This document covers the rebindable control system: the `Action` and `Controls` types, the bindings file, loading and saving, the Settings screen, and how `main.cpp` connects them to gameplay. It is written for a programmer who will add actions, keys, or menu features.

## 1. Overview

Gameplay never reads the keyboard directly. It asks for an abstract action:

```
controls.txt -> load_controls -> Controls -> read_direction / controls.down(Action::Fire) -> PlayerInput -> update_stage
                                    ^
                                    |  save_controls (on leaving Settings)
                                    |
Title -> SETTINGS -> settings_update (platform/settings_menu) -> settings_render (render/)
```

Raylib calls are allowed in `platform/` and `render/`, and in `main.cpp`. The settings logic in `settings_menu.cpp` uses raylib only for key code constants. Gameplay code does not call raylib for input.

## 2. Files

| File | Contents |
|---|---|
| `platform/controls.h/.cpp` | `Action`, `Controls`, `default_controls`, `load_controls`, `save_controls`, `action_name`, `key_name`, the key name table |
| `platform/default_controls.txt` | Reference copy of the default bindings. Not read automatically |
| `platform/controls.txt` | The live bindings file. Read at startup and written when Settings is closed |
| `platform/input.h/.cpp` | `read_direction(const Controls&)`: movement and slow mode from bindings |
| `platform/settings_menu.h/.cpp` | `SettingsState`, `open_settings`, `settings_update`. Menu logic, no drawing |
| `render/settings_render.h/.cpp` | `draw_settings`. Draws the Settings screen |
| `render/titlescreen_render.h/.cpp` | `TitleButton` includes `Settings` |
| `run/save.h/.cpp` | `write_text_atomic`, used by `save_controls` |
| `main.cpp` | Owns the `Controls` object and the `SettingsState`. Routes input and drawing by `Screen` |

## 3. Actions

```cpp
enum class Action { Up, Down, Left, Right, Fire, Slow, Bomb, Count };
inline constexpr std::size_t kActionCount = static_cast<std::size_t>(Action::Count);
```

| Action | Name in file | Default keys | Used for |
|---|---|---|---|
| `Up` | `up` | UP, W | Move up |
| `Down` | `down` | DOWN, S | Move down |
| `Left` | `left` | LEFT, A | Move left |
| `Right` | `right` | RIGHT, D | Move right |
| `Fire` | `fire` | SPACE | Hold to fire |
| `Slow` | `slow` | LSHIFT | Slow movement |
| `Bomb` | `bomb` | X | Reserved. Bombs are not built yet |

`Count` is a sentinel. Do not use it as an action.

**To add an action:**

1. Add it to the `Action` enum, before `Count`.
2. Add its name to the `names` array in `action_name`, in the same position.
3. Add its default keys to `default_controls()`.
4. Add its default line to `default_controls.txt`.
5. Add it to the menu, which is automatic, since the menu uses `kActionCount`.

If steps 2 and 4 are skipped, the action will not load or save correctly. Keep the enum, the name array, and the defaults in the same order.

## 4. Controls

```cpp
class Controls {
public:
    bool down(Action a) const;      // held this frame, by any bound key
    bool pressed(Action a) const;   // went down this frame, by any bound key

    std::vector<int>& keys(Action a);
    const std::vector<int>& keys(Action a) const;

    void bind(Action a, int key);   // gives key to a; removes it from every other action
};
```

- Each action holds a list of raylib key codes. Several keys can map to one action, and the same action can be reached by any of them.
- `down` and `pressed` check every key in the list.
- `bind` removes the key from all actions, then appends it to `a`. It does not clear `a`'s other keys. To replace an action's keys, clear the list first, then call `bind`.

### 4.1 Default controls

`default_controls()` returns the table in section 3. It is the fallback used whenever a binding is missing or invalid.

## 5. Bindings file

### 5.1 Location

`main.cpp` uses this path:

```cpp
static const char* const kControlsPath = "src/platform/controls.txt";
```

The path is relative to the working directory. It works when the program runs from the project root, which is where the `.exe` lives in this project. In Visual Studio, set Project Properties → Debugging → Working Directory to `$(ProjectDir)` if the game can't find the file.

A missing or unreadable file does not stop the game. `load_controls` returns the defaults. `save_controls` does fail and reports an error (section 7.3).

### 5.2 Format

One action per line, `action=KEY,KEY,...`:

```
# Key bindings. One action per line.
up=UP,W
down=DOWN,S
left=LEFT,A
right=RIGHT,D
fire=SPACE
slow=LSHIFT
bomb=X
```

- Lines starting with `#` and blank lines are ignored.
- Spaces around names are ignored.
- Key names are case-insensitive: `fire=space` works.
- A later line for the same action replaces an earlier one.

### 5.3 Key names

Names come from the table `kKeyNames` in `controls.cpp`. It covers:

- Letters `A` to `Z` and digits `0` to `9`
- Punctuation: `APOSTROPHE`, `COMMA`, `MINUS`, `PERIOD`, `SLASH`, `SEMICOLON`, `EQUAL`, `LBRACKET`, `BACKSLASH`, `RBRACKET`, `GRAVE`
- Whitespace and editing: `SPACE`, `ENTER`, `TAB`, `BACKSPACE`, `INSERT`, `DELETE`
- Navigation: `UP`, `DOWN`, `LEFT`, `RIGHT`, `HOME`, `END`, `PAGEUP`, `PAGEDOWN`
- System: `ESCAPE`, `PRINTSCREEN`, `PAUSE`, `CAPSLOCK`, `SCROLLLOCK`, `NUMLOCK`, `MENU`
- Function keys: `F1` to `F12`
- Modifiers: `LSHIFT`, `RSHIFT`, `LCTRL`, `RCTRL`, `LALT`, `RALT`, `LSUPER`, `RSUPER`
- Keypad: `KP0` to `KP9`, `KPDECIMAL`, `KPDIVIDE`, `KPMULTIPLY`, `KPSUBTRACT`, `KPADD`, `KPENTER`, `KPEQUAL`

Names are stored in the file, not raw key codes, so the file stays readable and survives changes to raylib's numbering.

A key code that is not in the table cannot be saved. `save_controls` skips it silently. Any key you allow in the menu must be in the table.

### 5.4 Loading: `load_controls(path)`

1. If the file can't be opened, return `default_controls()`. No warning is printed, so the first run works.
2. For each line, split at `=`. An unknown action name, a malformed line, or an unknown key name is printed to `stderr` with the line number, and that entry is skipped.
3. Each action's key list is replaced by the keys read for it.
4. Any action left with no keys gets its default keys. A bad file can never leave the player without a control.

### 5.5 Saving: `save_controls(c, path)`

Writes every action on its own line, in enum order, with a header comment. The write goes through `write_text_atomic`, which writes a temporary file and renames it over the original. If the write fails, `DataError` is thrown and the old file is kept.

## 6. Gameplay input

`read_direction` takes the bindings:

```cpp
Direction read_direction(const Controls& c);   // platform/input.h
```

It sets `dx`, `dy`, `moving_diagonally`, and `slow_mode` from the `Left`, `Right`, `Up`, `Down`, and `Slow` actions. `main.cpp` copies this into `PlayerInput` and adds the fire state:

```cpp
PlayerInput input;
const Direction dir = read_direction(controls);
input.dx = dir.dx;
input.dy = dir.dy;
input.moving_diagonally = dir.moving_diagonally;
input.slow_mode = dir.slow_mode;
input.fire_held = controls.down(Action::Fire);
```

`controls` is loaded once at startup. It is replaced only when the Settings screen saves successfully.

## 7. Settings screen

### 7.1 Opening and closing

- The title screen has a SETTINGS button, the third in the list.
- Pressing it calls `open_settings(controls)`. The menu works on a copy called `working`. Changes do not affect gameplay until the menu closes and saves.
- The menu closes in two ways, and both save:
  - Escape, when not capturing a key.
  - The Back row, with Enter.

Escape does not discard changes. To add a discard path, return a third `SettingsResult` and skip the save in `main.cpp`.

### 7.2 Rows

| Row | Index | Enter does |
|---|---|---|
| One row per action | `0` to `kActionCount - 1` | Starts capturing a key for that action |
| Reset to defaults | `kActionCount` | Replaces `working` with `default_controls()`. Nothing is saved until Back |
| Back | `kActionCount + 1` | Closes the menu and saves |

Up and Down move the cursor with wraparound. Mouse input is not used on this screen.

### 7.3 Capturing a key

While capturing, the next key pressed is the candidate. `capture()` applies these rules in order:

| Key | Result |
|---|---|
| Enter or KP Enter | Rejected. "Enter is reserved for menus." |
| Not in the key name table | Rejected. "That key cannot be bound." |
| Would leave another action with no keys | Rejected, and the message names that action |
| Anything else | Accepted. The action's keys are replaced with this one key |

Escape cancels capture and is handled before `capture()` is called. Escape therefore can't be bound.

A successful capture replaces all of the action's keys. A key already held by another action is removed from that action by `bind`.

### 7.4 Saving failures

If `save_controls` throws `DataError`, `main.cpp` keeps the menu open and shows `Could not save: <reason>` in the status line. Gameplay bindings are not changed, so the player can fix the problem and try again.

### 7.5 Key handling in `main.cpp`

```cpp
const int key = GetKeyPressed();   // drained every frame
const SettingsResult r = settings_update(*settings,
                                         settings->capturing ? key : 0,
                                         IsKeyPressed(KEY_UP),
                                         IsKeyPressed(KEY_DOWN),
                                         IsKeyPressed(KEY_ENTER),
                                         IsKeyPressed(KEY_ESCAPE));
```

The key queue is drained every frame, even when not capturing. Otherwise a key pressed before capture starts would be taken as the new binding.

### 7.6 The menu's own keys

Up, Down, Enter, and Escape are fixed on this screen. They can be bound to gameplay actions, but the menu itself always reads the raylib keys directly. The title screen and pause menu also use fixed keys.

## 8. Rendering

`draw_settings(const SettingsState&, winW, winH)` draws:

- A heading, "CONTROLS".
- One row per action: the action name on the left, and its keys on the right. A row being captured shows "Press a key...".
- The selected row has a highlight box.
- The status line, from `SettingsState::message`.
- A footer: "Enter: change     Escape: back".

## 9. Known limits

- **One key per capture.** The menu replaces an action's keys. Two keys per action can be set only by editing `controls.txt` by hand. An Add mode in the menu is the planned next step.
- **Menu keys are fixed.** Up, Down, Enter, and Escape can't be remapped, and they can't be bound to gameplay actions in the menu.
- **Bomb has no effect yet.** The `bomb` action loads and saves, but no gameplay code reads it.
- **Path is relative.** `src/platform/controls.txt` depends on the working directory. Release builds should place the file next to the executable, or in the user's app data folder.
- **Silent fallback on load.** A missing file gives the defaults with no message. A bad line is reported to `stderr` only, so the player is not told.
- **Escape saves.** There is no way to leave Settings without saving.

## 10. Adding features

| Change | Where |
|---|---|
| Add a gameplay action | Section 3 steps, then read it with `controls.down(Action::X)` |
| Add a key name | `kKeyNames` in `controls.cpp`. Also allowed in the menu, automatically |
| Add two keys per action in the menu | `capture()` in `settings_menu.cpp`: add to the list instead of clearing it. Consider a separate Add row or a modifier key |
| Discard changes on Escape | Add a `SettingsResult` value and skip `save_controls` for it in `main.cpp` |
| Remap menu keys | Move the fixed key checks in `main.cpp` and `settings_menu.cpp` to `Controls` |
| Bindings in release builds | Change `kControlsPath` to a path built from the executable's location |

## 11. Change log

- Added `Action` and `Controls` with multi-key support.
- Added `load_controls` and `save_controls`, using names in the file, a key name table covering all standard keys, and atomic saves.
- Added `read_direction(const Controls&)`.
- Added the Settings screen: `settings_menu` logic, `settings_render` drawing, and the SETTINGS title button.
- `controls` is loaded once at startup, not on every frame.
- Key queue drained every frame on the Settings screen.
