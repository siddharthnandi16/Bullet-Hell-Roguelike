#include "run/run.h"

#include "gameplay/player.h"

Run::Run(Player& player, const ContentDatabase& db)
    : player_(player), db_(db) {}

bool Run::buy(const UpgradeDef& upgrade) {
    if (bought.count(upgrade.id)) return false;

    // TODO: subtract upgrade.price from the run's currency once the currency system exists.

    player_.add_upgrade(upgrade, db_);
    bought.insert(upgrade.id);
    return true;
}

void Run::rebuild_inventory() {
    // bought is a std::set, so upgrades are reapplied in id order, not purchase order.
    for (const std::string& id : bought)
        player_.add_upgrade(db_.upgrades.at(id), db_);
}
