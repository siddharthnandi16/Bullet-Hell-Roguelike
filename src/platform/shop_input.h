#pragma once
#include <cstddef>
#include <string>

#include "run/shop.h"   // Shop

class Run;

// Which list the cursor is in.
enum class ShopFocus { Offers, Menu };

// Menu rows. Index into ShopScreenState::menu_cursor.
constexpr std::size_t kMenuBuy = 0;
constexpr std::size_t kMenuLeave = 1;
constexpr std::size_t kMenuCount = 2;

// Dialog shown over the shop. Only one is open at a time.
enum class ShopDialog { None, ConfirmBuy, Bought };

// Everything the shop screen remembers between frames.
// Reset it with reset_shop_screen() each time a shop visit starts.
struct ShopScreenState {
    ShopFocus focus = ShopFocus::Offers;
    std::size_t cursor = 0;          // highlighted offer row
    std::size_t menu_cursor = kMenuBuy;
    ShopDialog dialog = ShopDialog::None;
    std::string status;              // reason shown in the status line
    std::string bought_name;         // set when dialog == Bought
};

// One frame of key state. Each field is true only on the frame the key
// was pressed, so holding a key does not repeat.
struct ShopKeys {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool enter = false;
    bool escape = false;
};

// Reads the keyboard for this frame (arrows and WASD, Enter, Escape).
// Uses raylib, so it belongs in platform/. Call it once per frame and
// pass the result to shop_input.
ShopKeys read_shop_keys();

// Clears the screen state for a new visit.
void reset_shop_screen(ShopScreenState& s);

// Why offer `index` cannot be bought right now. Empty if it can be.
// Shared with the renderer so it can show the same text.
std::string offer_block_reason(const Shop& shop, const Run& run, std::size_t index);

// Handles one frame of input on the shop screen.
// Calls Shop::buy when a purchase is confirmed, and Shop::leave when the
// player leaves. After Shop::leave, shop.finished() is true and the
// caller moves on to the next step.
void shop_input(ShopScreenState& s, Shop& shop, Run& run, const ShopKeys& keys);
