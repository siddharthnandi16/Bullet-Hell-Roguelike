#include "run/shop.h"

#include <cstddef>

#include "run/run.h"    // Run: bought, currency, buy
#include "util/rng.h"   // Rng

Shop::Shop(const UpgradePool& pool, const Run& run, int offer_size, Rng& rng)
    : items_(roll_shop(pool, run.bought, offer_size, rng)) {}

const std::vector<UpgradeDef>& Shop::items() const {
    return items_;
}

bool Shop::can_buy(int index, const Run& run) const {
    if (finished_ || purchased_) return false;
    if (index < 0 || static_cast<std::size_t>(index) >= items_.size()) return false;

    const UpgradeDef& u = items_[static_cast<std::size_t>(index)];
    if (run.bought.count(u.id)) return false;   // once per run
    return run.currency() >= u.price;
}

bool Shop::buy(int index, Run& run) {
    if (!can_buy(index, run)) return false;
    if (!run.buy(items_[static_cast<std::size_t>(index)])) return false;
    purchased_ = true;
    return true;
}



bool Shop::purchased() const {
    return purchased_;
}

void Shop::leave() {
    finished_ = true;
}

bool Shop::finished() const {
    return finished_;
}
