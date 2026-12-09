#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/content_database.h"   // UpgradeDef

class Rng;

// All upgrades, keyed by id. Matches ContentDatabase::upgrades.
using UpgradePool = std::map<std::string, UpgradeDef>;

// Placeholder pool with one blank upgrade, used until upgrades.json is loaded.
UpgradePool placeholder_upgrade_pool();

// Picks up to `count` distinct upgrades from the pool, skipping any id in `owned`.
// Each pick is uniform among the remaining candidates. Returns fewer than `count`
// if fewer candidates exist. Price and weighting are not used yet.
std::vector<UpgradeDef> roll_shop(const UpgradePool& pool,
                                  const std::set<std::string>& owned,
                                  int count, Rng& rng);
