#include "run/run.h"

#include "gameplay/player.h"

Run::Run(Player& player, const ContentDatabase& db, Ledger& ledger)
    : player_(player), db_(db), ledger_(ledger), progression_(db) {}

bool Run::buy(const UpgradeDef& upgrade) {
    // Once per run.
    if (bought.count(upgrade.id)) return false;

    // Check affordability before changing anything.
    if (ledger_.currency() < upgrade.price) return false;

    // Apply the upgrade first. If this throws, nothing has been spent or recorded.
    player_.add_upgrade(upgrade, db_);

    // The check above guarantees this succeeds.
    ledger_.spend(upgrade.price);
    bought.insert(upgrade.id);
    return true;
}

void Run::rebuild_inventory() {
    // bought is a std::set, so upgrades are reapplied in id order, not purchase order.
    for(const std::string& id : bought)
        player_.add_upgrade(db_.upgrades.at(id), db_);
}

bool Run::begin_stage(const std::string& stage_id) {
    if (!progression_.can_start(stage_id, player_.get_current_lives())) return false;
    if (progression_.is_replay(stage_id)) player_.take_hit();
    return true;
}

void Run::on_stage_cleared(const StageDef& stage, Difficulty played) {
    progression_.on_stage_cleared(stage, played);
}

int Run::currency() const {
    return ledger_.currency();
}