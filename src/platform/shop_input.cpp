#include "platform/shop_input.h"

#include <string>

#include "raylib.h"
#include "run/run.h"    // Run: bought, currency, buy

namespace {

std::size_t offer_count(const Shop& shop) {
    return shop.items().size();
}

// Keeps the cursor inside the offer list after the list changes.
void clamp_cursor(ShopScreenState& s, std::size_t count) {
    if (count == 0) {
        s.cursor = 0;
    } else if (s.cursor >= count) {
        s.cursor = count - 1;
    }
}

// Starts a purchase of the highlighted offer. Opens the confirm dialog if the
// offer can be bought, otherwise shows the reason in the status line.
void request_purchase(ShopScreenState& s, const Shop& shop, const Run& run) {
    if (shop.items().empty()) {
        s.status = "Nothing to buy";
        return;
    }
    if (shop.can_buy(static_cast<int>(s.cursor), run)) {
        s.status.clear();
        s.dialog = ShopDialog::ConfirmBuy;
    } else {
        s.status = offer_block_reason(shop, run, s.cursor);
    }
}

}  // namespace

ShopKeys read_shop_keys() {
    ShopKeys k;
    k.up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    k.down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    k.left = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A);
    k.right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D);
    k.enter = IsKeyPressed(KEY_ENTER);
    k.escape = IsKeyPressed(KEY_ESCAPE);
    return k;
}

void reset_shop_screen(ShopScreenState& s) {
    s = ShopScreenState{};
}

std::string offer_block_reason(const Shop& shop, const Run& run, std::size_t index) {
    if (shop.purchased()) return "Already bought this visit";
    if (shop.finished()) return "The shop is closed";
    if (index >= shop.items().size()) return "Nothing to buy";

    const UpgradeDef& u = shop.items()[index];
    if (run.bought.count(u.id)) return "Already owned this run";

    const int have = run.currency();
    if (have < u.price) {
        return "Costs " + std::to_string(u.price) + ". You have " + std::to_string(have) + ".";
    }
    return "";
}

void shop_input(ShopScreenState& s, Shop& shop, Run& run, const ShopKeys& k) {
    if (shop.finished()) return;

    const std::size_t count = offer_count(shop);
    clamp_cursor(s, count);

    // Bought dialog: Enter or Escape closes the shop.
    if (s.dialog == ShopDialog::Bought) {
        if (k.enter || k.escape) {
            s.dialog = ShopDialog::None;
            shop.leave();
        }
        return;
    }

    // Confirm dialog: Enter buys, Escape cancels.
    if (s.dialog == ShopDialog::ConfirmBuy) {
        if (k.escape) {
            s.dialog = ShopDialog::None;
            return;
        }
        if (k.enter) {
            s.dialog = ShopDialog::None;
            const std::size_t i = s.cursor;
            if (shop.buy(static_cast<int>(i), run)) {
                s.bought_name = shop.items()[i].display_name;
                s.status.clear();
                s.dialog = ShopDialog::Bought;
            } else {
                // Currency or ownership changed since the dialog opened.
                s.status = offer_block_reason(shop, run, i);
            }
        }
        return;
    }

    // No dialog open.
    if (k.escape) {
        shop.leave();
        return;
    }

    if (k.left) {
        s.focus = ShopFocus::Offers;
    }
    if (k.right) {
        s.focus = ShopFocus::Menu;
    }

    if (k.up != k.down) {
        s.status.clear();
        if (s.focus == ShopFocus::Offers) {
            if (count > 0) {
                if (k.up && s.cursor > 0) --s.cursor;
                if (k.down && s.cursor + 1 < count) ++s.cursor;
            }
        } else {
            s.menu_cursor = k.up ? kMenuBuy : kMenuLeave;
        }
    }

    if (k.enter) {
        if (s.focus == ShopFocus::Offers) {
            // Enter on a highlighted offer goes straight to the purchase confirmation.
            request_purchase(s, shop, run);
        } else if (s.menu_cursor == kMenuLeave) {
            shop.leave();
        } else {
            // Buy button, same as Enter on the offer.
            request_purchase(s, shop, run);
        }
    }
}
