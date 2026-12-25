# Shop System Documentation

This document covers the shop system as currently written: the upgrade data, how offers are rolled, how a purchase is made, the input and rendering of the shop screen, and how the shop fits into the run's flow. It is written for a programmer who will extend the shop or implement what upgrades do.

Status: the shop is built, wired into the run flow, and runs correctly. Several upgrade effects are not implemented (section 10).

## 1. Overview

After each non-final stage in a Run, the post-stage flow moves through Results, then the shop, then stage select. The shop offers a set of upgrades. The player can buy one. The purchase spends currency and records the upgrade in the run's `bought` set. The shop then closes.

```
stage Complete -> finish_stage -> Run::on_stage_cleared
                                     |
                       PostStageFlow: Results -> Shop -> StageSelect
                                                  |
Results (Enter) -> confirm -> sync_step -> open_shop (roll offers)
Shop (each frame) -> update_shop -> shop_input -> Shop::buy -> Run::buy
                                                 |             |
                                                 |        Player::add_upgrade
                                                 |        Ledger::spend
                                                 |        run.bought.insert
                                          shop.finished() -> post->advance -> sync_step
draw (each frame) -> draw_shop(shop, run, shop_screen, layout, palette)
```

Gameplay and logic code does not call raylib. Input reading is in `platform/`, and drawing is in `render/`.

Practice mode never opens the shop. Its post-stage flow skips that step.

## 2. Files

| File | Contents |
|---|---|
| `Data/upgrades.json` | Upgrade definitions |
| `content/upgrades.h/.cpp` | `UpgradeKind`, `UpgradeDef`, `UpgradePool`, `roll_shop`, `placeholder_upgrade_pool` |
| `economy/currency.h/.cpp` | `Ledger`: currency and score |
| `run/run.h/.cpp` | `Run::currency`, `Run::buy`, the `bought` set |
| `gameplay/player.h/.cpp` | `Player::add_upgrade`, which applies an upgrade's effects |
| `run/shop.h/.cpp` | `Shop`: one visit's offers, purchase state, and leave state |
| `platform/shop_input.h/.cpp` | `ShopScreenState`, `ShopKeys`, `read_shop_keys`, `shop_input`, `offer_block_reason`, `reset_shop_screen` |
| `render/shop_render.h/.cpp` | `draw_shop` |
| `gameplay/play_state.h/.cpp` | `open_shop`, `update_shop`, `sync_step`, the `shop` and `shop_screen` members |
| `main.cpp` | Routes the Shop step to `update_shop` and `draw_shop` |

Include directions: `run/shop.h` depends on `content/upgrades.h`. `platform/shop_input.h` depends on `run/shop.h`. `render/shop_render.h` depends on `platform/shop_input.h`. `play_state.h` depends on both `run/shop.h` and `platform/shop_input.h`.

## 3. Upgrade Data

Upgrades are defined in `Data/upgrades.json`. The full field list is in `Data_Files_and_Loader_Reference.md`. The fields the shop reads are:

| Field | Type in code | Used by |
|---|---|---|
| `id` | `std::string` | Offer identity, the `bought` set |
| `display_name` | `std::string` | Table, description, dialogs |
| `description` | `std::string` | Description box |
| `kind` | `UpgradeKind` | Kind column, cooldown line |
| `price` | `int` | Price column, affordability |
| `cooldown_frames` | `std::optional<int>` | Cooldown line, specials only |
| `effects` | list | `Player::add_upgrade` |

`UpgradeKind` has four values: `Stat`, `Special`, `Weapon`, and `Life`. The JSON strings `"stat"`, `"special"`, `"weapon"`, and `"life"` map to them when the loader reads the file.

`max_purchases` is in the data format, but the shop does not enforce it. Every upgrade can be bought once per run, because `Run::bought` blocks repeats (section 5.2).

### 3.1 Pools

`UpgradePool` is `std::map<std::string, UpgradeDef>`, keyed by id. The shop reads `db.upgrades`.

`placeholder_upgrade_pool()` returns a pool containing one blank upgrade (id `"placeholder"`, price 0, no effects). It is available for testing. If it is also in `db.upgrades`, the placeholder is offered in the shop. Buying it adds its id to `run.bought` and changes nothing else.

## 4. Offer Generation

```cpp
std::vector<UpgradeDef> roll_shop(const UpgradePool& pool,
                                  const std::set<std::string>& owned,
                                  int count, Rng& rng);
```

`roll_shop`:

1. Throws `DataError` if `count` is negative.
2. Collects every upgrade whose id is not in `owned`.
3. Draws up to `count` of them uniformly, without replacement.

It returns fewer than `count` items when fewer are available. The draw does not consider price, kind, or the player's currency.

The offer size is `db.tuning.shop_size`. The design calls for up to 8. Offers are rolled once when the shop opens, in `Shop`'s constructor. They do not change during the visit.

Upgrades that were offered but not bought can appear again on a later visit, because only `run.bought` is excluded.

## 5. The Shop Visit (`run/shop.h`)

```cpp
class Shop {
public:
    Shop(const UpgradePool& pool, const Run& run, int offer_size, Rng& rng);

    const std::vector<UpgradeDef>& items() const;
    bool can_buy(int index, const Run& run) const;
    bool buy(int index, Run& run);
    bool purchased() const;
    void leave();
    bool finished() const;
};
```

One `Shop` object is one visit. It is created in `open_shop` and destroyed when the visit ends.

### 5.1 Members

| Member | Meaning |
|---|---|
| `items_` | The offers for this visit, rolled in the constructor |
| `purchased_` | True after a successful purchase. Blocks any further purchase this visit |
| `finished_` | True after `leave()`. Blocks everything, and tells the caller the visit is over |

### 5.2 can_buy

`can_buy(index, run)` returns true only when all of these hold:

1. The shop is not finished.
2. No purchase was made this visit.
3. `index` is in range.
4. The upgrade's id is not in `run.bought`.
5. `run.currency()` is at least the upgrade's price.

### 5.3 buy

`buy(index, run)` calls `can_buy`. If that returns false, it changes nothing and returns false. Otherwise it calls `Run::buy` on the item. If `Run::buy` succeeds, it sets `purchased_` and returns true.

### 5.4 leave and finished

`leave()` sets `finished_`. It is called after a purchase closes its dialog, or when the player leaves without buying. `finished()` is what `update_shop` checks each frame.

## 6. Purchases (`run/run.h`, `run/run.cpp`)

```cpp
bool Run::buy(const UpgradeDef& upgrade);
```

The order is deliberate:

1. Return false if `upgrade.id` is already in `bought`.
2. Return false if `ledger_.currency()` is below `upgrade.price`.
3. Call `player_.add_upgrade(upgrade, db_)`. This is the only step that can fail after the checks, and it runs before any state changes.
4. Call `ledger_.spend(upgrade.price)`. The check in step 2 guarantees this succeeds.
5. Insert `upgrade.id` into `bought`.

If the effect application fails, the player keeps their currency and the purchase is not recorded. Spending first would leave the player paying for an upgrade they did not receive.

`bought` is a `std::set<std::string>`. Rebuilding from it on resume adds upgrades in id order, not purchase order.

### 6.1 Currency

The `Ledger` (`economy/currency.h`) is the single store of currency. `PlayState` owns it, and `Run` holds a reference:

| Method | Effect |
|---|---|
| `currency()` | Current currency, const |
| `score()` | Score, const |
| `earn(n)` | Adds `n` to currency and to score |
| `spend(n)` | Subtracts `n` from currency only. Returns false, and changes nothing, if `n` exceeds the currency |

Spending does not reduce score. Boss rewards are paid through `earn`, so they count toward both.

`Run::currency()` returns `ledger_.currency()`. The shop reads currency through `Run`, never through the ledger directly.

## 7. The Shop Screen (`platform/shop_input.h`)

### 7.1 State

```cpp
enum class ShopFocus { Offers, Menu };
enum class ShopDialog { None, ConfirmBuy, Bought };

constexpr std::size_t kMenuBuy = 0;
constexpr std::size_t kMenuLeave = 1;

struct ShopScreenState {
    ShopFocus focus = ShopFocus::Offers;
    std::size_t cursor = 0;            // highlighted offer
    std::size_t menu_cursor = kMenuBuy;
    ShopDialog dialog = ShopDialog::None;
    std::string status;                // reason shown under the menu
    std::string bought_name;           // set when dialog == Bought
};
```

`ShopScreenState` lives in `PlayState::shop_screen`. `reset_shop_screen` clears it. It is called when a visit opens, when a visit closes, and when a stage starts.

### 7.2 Keys

`read_shop_keys()` builds a `ShopKeys` from `IsKeyPressed`. Each field is true only on the frame the key goes down, so holding a key does not repeat.

| Key | Action |
|---|---|
| Up, W | Move the cursor up in the focused list |
| Down, S | Move the cursor down in the focused list |
| Left, A | Focus the offers table |
| Right, D | Focus the menu |
| Enter | Act on the focused item (see 7.3) |
| Escape | Leave the shop, or cancel a dialog |

Up and Down move the offer cursor when the table has focus. When the menu has focus, they switch between Buy and Leave.

### 7.3 Enter

| Context | Enter does |
|---|---|
| Offers focused | Starts a purchase of the highlighted offer |
| Menu, Buy selected | Starts a purchase of the highlighted offer |
| Menu, Leave selected | Leaves the shop |
| Confirm dialog | Buys the offer |
| Bought dialog | Closes the dialog and leaves the shop |

"Starts a purchase" means: if `can_buy` is true, open the `ConfirmBuy` dialog. Otherwise set `status` to the reason from `offer_block_reason`. An empty offer list sets status to `"Nothing to buy"`.

### 7.4 Escape

| Context | Escape does |
|---|---|
| No dialog | Leaves the shop, with no confirmation |
| Confirm dialog | Cancels the dialog |
| Bought dialog | Closes the dialog and leaves the shop |

### 7.5 Dialog flow

```
(no dialog) --Enter on offer or Buy--> ConfirmBuy
ConfirmBuy  --Enter, buy succeeds---> Bought
ConfirmBuy  --Enter, buy fails------> (no dialog), status = reason
ConfirmBuy  --Escape----------------> (no dialog)
Bought      --Enter or Escape-------> shop.leave()
```

While a dialog is open, the other inputs are ignored.

### 7.6 offer_block_reason

`offer_block_reason(shop, run, index)` returns the text shown when an offer cannot be bought. It returns an empty string if the offer can be bought. Checks run in this order:

| Condition | Text |
|---|---|
| Shop already bought something this visit | `Already bought this visit` |
| Shop is finished | `The shop is closed` |
| Index out of range | `Nothing to buy` |
| Id in `run.bought` | `Already owned this run` |
| Currency below price | `Costs N. You have M.` |

The renderer calls this function too, so the Buy button and the status line agree.

## 8. Rendering (`render/shop_render.h`)

```cpp
void draw_shop(const Shop& shop, const Run& run, const ShopScreenState& s,
               const Layout& layout, const std::map<std::string, Rgba>& palette);
```

`draw_shop` reads its inputs and changes nothing. It draws the whole playfield.

### 8.1 Layout (logic units)

| Region | x, y | Size | Contents |
|---|---|---|---|
| Portrait | 328, 8 | 48 x 56 | Placeholder box labelled SHOP |
| Description | 8, 8 | 312 x 112 | Highlighted offer: name, kind, cost, cooldown (specials), wrapped description |
| Currency | 8, 300 | 152 x 24 | Current currency |
| Offers table | 168, 128 | 208 x 226 | Header (18 units), then rows up to 26 units each |
| Buy button | 8, 344 | 152 x 28 | Greyed when the highlighted offer is blocked |
| Leave button | 8, 378 | 152 x 28 | Always enabled |
| Status | 8, 408 | 152 x up to 2 lines | Blocked reason, in the warning colour |
| Dialog | centred | 260 x 96 | Confirm or Bought, over a dimmed playfield |

### 8.2 Table behaviour

- Columns are Kind, Name, and Price.
- The highlighted row has a lighter fill. The fill is brighter when the table has focus.
- Owned and unaffordable rows are greyed. The price is shown in the warning colour when the item cannot be afforded.
- The row height shrinks when there are more offers than fit, so no offer is hidden.
- Names are shortened with `...` when they do not fit.

### 8.3 Description behaviour

- The name is drawn in the accent colour, shortened if needed.
- The description is word-wrapped. Lines that do not fit are dropped, not shrunk.
- A word wider than the box is placed on its own line and is not broken.

### 8.4 Palette roles

Each role is optional. A missing role falls back to a built-in colour.

| Role | Used for |
|---|---|
| `shop_background` | Playfield background |
| `shop_frame` | Borders |
| `shop_text` | Normal text |
| `shop_text_dim` | Labels, owned rows, greyed text |
| `shop_accent` | Names, focused borders, dialog titles |
| `shop_panel` | Panel fills |
| `shop_row` | Highlighted row, unfocused table |
| `shop_row_cursor` | Highlighted row, focused table, focused button |
| `shop_warning` | Unaffordable prices, status text |

## 9. Flow in PlayState (`gameplay/play_state.h/.cpp`)

### 9.1 Members

| Member | Type | Meaning |
|---|---|---|
| `shop` | `std::optional<Shop>` | Engaged only while `step == RunStep::Shop` |
| `shop_screen` | `ShopScreenState` | Cursor, focus, dialog, and status for the visit |

### 9.2 Functions

| Function | Role |
|---|---|
| `open_shop(s)` | Creates the `Shop` with `db.upgrades`, `s.run`, `db.tuning.shop_size`, and `s.rng`. Resets `shop_screen`. Sets the step to `Shop`. Called from `sync_step` |
| `sync_step(s)` | Maps the post-stage step to a `RunStep`. The `Shop` case calls `open_shop` |
| `update_shop(s, keys)` | Runs one frame. Calls `shop_input`. When `shop->finished()`, resets the shop and advances the post-stage flow, then calls `sync_step` |
| `confirm(s)` | Handles Enter on Results and Ending only. The Shop step is ignored, because `update_shop` owns its input |
| `start_stage(s, ...)` | Clears `shop` and `shop_screen` before a new stage |

### 9.3 Main loop wiring

```cpp
case RunStep::Shop:
    update_shop(*play, read_shop_keys());
    break;

// Drawing
case RunStep::Shop:
    if (play->shop) {
        draw_shop(*play->shop, play->run, play->shop_screen, layout, db.palette);
    }
    break;
```

`main.cpp` must not send Enter on the Shop step to `confirm`, and must not draw the placeholder there. The `if (play->shop)` guard is needed because `update_shop` resets the shop on the frame the visit ends, and the step has already moved on by the next draw.

### 9.4 Post-stage order

| Mode | Stage | Order |
|---|---|---|
| Run | Non-final | Results, Shop, StageSelect |
| Run | Final | Results, Ending |
| Practice | Non-final | Results, StageSelect |
| Practice | Final | Results, Ending, StageSelect |

Boss rewards are paid before the shop opens, so the shop shows the new balance.

## 10. Known Gaps and Limitations

- **Most upgrade effects do nothing.** `Player::add_upgrade` handles only `grant_weapon`. Stat changes, lives, specials, and weapon-level increases are recorded in `bought` and otherwise have no effect. Buying one of these looks like it did nothing.
- **`max_purchases` is not enforced.** The shop only checks `run.bought`, so each upgrade can be bought once per run. An upgrade with `max_purchases` above 1 cannot currently be bought twice.
- **The placeholder may be offered.** If `"placeholder"` is in `db.upgrades`, it is free and changes nothing. Remove it from the data once real items exist.
- **Offers can be fewer than `shop_size`.** When the pool is small or most of it is owned, the shop shows fewer items, and the table has fewer rows.
- **Shop state is not saved.** Suspending in the shop loses the offers. On resume the shop is rolled again. Saving the offers would need the `Shop` items stored in the run.
- **Escape leaves immediately.** There is no confirmation on the shop screen, unlike Escape on stage select.
- **Long text is clipped.** Lines that do not fit in the description box are dropped without a marker.
- **No automated tests.** The shop has no unit tests yet. Verification so far is by building and playing the game.

## 11. Changing the Shop

| To change | Edit |
|---|---|
| Offer count | `tuning.json` `shop_size` |
| Which upgrades can appear | `upgrades.json`, or the pool passed to `Shop` |
| Price rules | `UpgradeDef::price` in data. `Run::buy` and `Shop::can_buy` read it |
| What an upgrade does | `Player::add_upgrade`, one branch per effect type |
| Once-per-run rule | `Shop::can_buy` and `Run::buy` (both check `bought`) |
| Key bindings | `read_shop_keys` |
| Enter and Escape behaviour | `shop_input` |
| Blocked-purchase text | `offer_block_reason` |
| Layout and colours | Constants and `load_colors` in `shop_render.cpp` |
| Post-stage order | `PostStageFlow` in `run/post_stage.cpp` |
