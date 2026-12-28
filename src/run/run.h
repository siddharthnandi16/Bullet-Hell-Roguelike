#pragma once
#include <set>
#include <string>

#include "data/content_database.h"   // UpgradeDef, ContentDatabase, StageDef
#include "run/progression.h"
#include "economy/currency.h"
#include "gameplay/continues.h"

class Player;

// Run state for one playthrough. Owns the stage progression and records which upgrades were bought.
// The player's granted inventory is derived from `bought`.
class Run {
public:
    Run(Player& player, const ContentDatabase& db, Ledger& ledger);

    int currency() const;

    // Ids of upgrades bought this run. Each can be bought once. This is the saved record.
    std::set<std::string> bought;

    // Records the purchase and applies the upgrade to the player.
    // Returns false if the upgrade was already bought this run.
    bool buy(const UpgradeDef& upgrade);

    // Applies every bought upgrade to the player again.
    // Use after resuming a suspended run, on a freshly constructed Player
    // (the ship's starting weapon is set up by the caller, not removed here).
    void rebuild_inventory();

    // Starts a stage visit. Returns false if the stage is locked, or if it is a
    // replay and the player has too few lives. A replay costs one life.
    // The caller must call this before building the stage plan.
    bool begin_stage(const std::string& stage_id);

    // Single hookup for a finished boss, whether it hit 0 HP or timed out.
    // Both count as a clear. Call this once per stage visit.
    void on_stage_cleared(const StageDef& stage, Difficulty played);

    Progression& progression() { return progression_; }
    const Progression& progression() const { return progression_; }
    const Ledger& ledger() const { return ledger_; }
     const ContinueState& continues() const { return continues_; }
    ContinueState& continues() { return continues_; }
private:
    ContinueState continues_;
    Player& player_;
    const ContentDatabase& db_;
     Ledger& ledger_;
    Progression progression_;   // declared after db_, so it is built from a valid db
};