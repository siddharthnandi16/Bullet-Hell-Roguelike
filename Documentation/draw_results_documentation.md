# Results Screen Rendering: `render/results_render.h`

This header draws the results screen: score, currency, lives remaining, and lives lost, in large type. It is header-only. Every function is `inline`, so it can be included from more than one source file. Rendering reads its inputs and never changes them.

## Dependencies

| Include | Used for |
|---|---|
| `raylib.h` | `DrawText`, `MeasureText`, `DrawRectangle`, `Color`, `RAYWHITE` |
| `economy/currency.h` | `Ledger`, for score and currency |
| `gameplay/player.h` | `Player`, for current lives |
| `<algorithm>` | `std::min` |
| `<string>` | `std::to_string` |

## Inputs

`draw_results` takes its values as arguments, so the header does not depend on `PlayState` or `Run`.

| Parameter | Type | Source in the game |
|---|---|---|
| `ledger` | `const Ledger&` | `play->run.ledger()`. Gives `score()` and `currency()`. |
| `player` | `const Player&` | `play->player`. Gives `get_current_lives()`. |
| `lives_lost` | `int` | `play->lives_lost_total`. Passed in because `Player` has no getter for it. |
| `win_w`, `win_h` | `int` | `GetScreenWidth()`, `GetScreenHeight()` |

## Constants

All constants are in `draw_results.h`.

| Name | Value | Meaning |
|---|---|---|
| `kTitleSize` | 80 | Font size of the "RESULTS" heading |
| `kLabelSize` | 40 | Font size of each row label |
| `kValueSize` | 60 | Font size of each row value |
| `kRowSpacing` | 90 | Vertical distance between rows, in pixels |
| `kMaxPanelWidth` | 760 | Widest the results panel can be |
| `kRuleThickness` | 3 | Height of the rule under the title |

The hint text uses a local size of 24, and the panel colours are also local to `draw_results`.

## Functions

### `draw_result_row`

```cpp
void draw_result_row(const char* label, const std::string& value,
                     int y, int left, int right, Color color);
```

Draws one row. The label starts at `left`, and the value is right-aligned to `right`. The label is vertically centred against the value, so the two share a baseline.

### `draw_results`

```cpp
void draw_results(const Ledger& ledger, const Player& player,
                  int lives_lost, int win_w, int win_h);
```

Draws the whole screen, in this order:

1. The "RESULTS" heading, centred horizontally. Its top edge is at `win_h / 2 - 3 * kRowSpacing`.
2. A rule under the heading, the width of the panel.
3. Four rows, one every `kRowSpacing` pixels: SCORE, CURRENCY, LIVES, LIVES LOST.
4. "Press Enter to continue", centred, 60 pixels above the bottom edge.

The panel is `win_w - 40` pixels wide, capped at `kMaxPanelWidth`, and centred.

## Usage

Call it from `main.cpp`, in the `RunStep::Results` case of the draw switch, between `BeginDrawing` and `EndDrawing`:

```cpp
case RunStep::Results:
    results_render::draw_results(play->run.ledger(), play->player,
                                 play->lives_lost_total, winW, winH);
    break;
```

Do not call it from `PlayState` or `update_stage`. Those are logic code and must not call raylib. Draw it only on the `Results` step, or its text will show over other screens.

## Known limitations

- **Fixed pixel layout.** Sizes and spacing do not scale with the window. The vertical layout breaks below about 540 pixels of window height. The heading starts above the top edge, and the rows overlap the hint.
- **Hint text is hardcoded.** "Press Enter to continue" is not read from data.
- **No number formatting.** Values print as plain integers, with no thousands separators.
- **Wide values are not checked.** A value wider than the panel would overlap its label. Values are small in practice, but nothing enforces it.
- **Colours are hardcoded.** The text and dim colours are not in `palette.json`, so they will not follow a recolour of the palette.
