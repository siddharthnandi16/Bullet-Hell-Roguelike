#pragma once
#include <set>
#include <string>

#include "data/content_database.h"   // UpgradeDef, ContentDatabase

class Player;

// Placeholder until run state and the currency system exist.
// Records which upgrades were bought. The player's granted inventory is derived from `bought`.
class Run {
public:
    // The run refers to the player and the database; the caller keeps both alive.
    Run(Player& player, const ContentDatabase& db);

    // Ids of upgrades bought this run. Each can be bought once. This is the saved record.
    std::set<std::string> bought;

    // Placeholder: there is no currency system yet, so the run has none.
    int currency() const { return 0; }

    // Records the purchase and applies the upgrade to the player.
    // Returns false if the upgrade was already bought this run.
    bool buy(const UpgradeDef& upgrade);

    // Applies every bought upgrade to the player again.
    // Use after resuming a suspended run, on a freshly constructed Player
    // (the ship's starting weapon is set up by the caller, not removed here).
    void rebuild_inventory();

private:
    Player& player_;
    const ContentDatabase& db_;
};
