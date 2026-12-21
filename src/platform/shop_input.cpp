#include "shop_input.h"

#include <string>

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

}  // namespace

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

    if (k.enter && s.focus == ShopFocus::Menu) {
        if (s.menu_cursor == kMenuLeave) {
            shop.leave();
            return;
        }

        // Buy.
        if (count == 0) {
            s.status = "Nothing to buy";
        } else if (shop.can_buy(static_cast<int>(s.cursor), run)) {
            s.dialog = ShopDialog::ConfirmBuy;
        } else {
            s.status = offer_block_reason(shop, run, s.cursor);
        }
    }
}