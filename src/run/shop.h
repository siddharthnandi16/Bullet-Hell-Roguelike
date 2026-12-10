#pragma once
#include <string>
#include <vector>

#include "content/upgrades.h"   // UpgradePool, UpgradeDef

class Run;
class Rng;

// One visit to the shop. Built when a stage ends.
// The offer is rolled once and does not change until the next visit.
// Unbought items may appear again on later visits.
class Shop {
public:
    Shop(const UpgradePool& pool, const Run& run, int offer_size, Rng& rng);

    const std::vector<UpgradeDef>& items() const;

    // False if the index is out of range, the item is unaffordable,
    // or a purchase was already made during this visit.
    bool can_buy(int index, const Run& run) const;

    // Buys one item through Run::buy, which spends currency and records the purchase.
    // Returns false and changes nothing if can_buy is false.
   bool buy(int index, Run& run);

    bool purchased() const;

    // Ends the visit. Called after a purchase, or when the player leaves without buying.
    void leave();
    bool finished() const;

private:
    std::vector<UpgradeDef> items_;
    bool purchased_ = false;
    bool finished_ = false;
};
