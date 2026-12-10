#include "content/upgrades.h"

#include <algorithm>
#include <utility>

#include "data/json_loader.h"   // DataError
#include "util/rng.h"          // Rng

UpgradePool placeholder_upgrade_pool() {
    UpgradePool pool;
    UpgradeDef blank;
    blank.id = "placeholder";
    pool.emplace(blank.id, blank);
    return pool;
}

std::vector<UpgradeDef> roll_shop(const UpgradePool& pool,
                                  const std::set<std::string>& owned,
                                  int count, Rng& rng) {
    if (count < 0)
        throw DataError("roll_shop: count must be 0 or more, got " + std::to_string(count));

    std::vector<const UpgradeDef*> candidates;
    for (const auto& [id, upgrade] : pool)
        if (!owned.count(id)) candidates.push_back(&upgrade);

    const int available = static_cast<int>(candidates.size());
    const int take = std::min(count, available);

    // Partial Fisher-Yates shuffle: each pick is uniform among the candidates not yet picked.
    std::vector<UpgradeDef> offer;
    offer.reserve(static_cast<std::size_t>(take));
    for (int i = 0; i < take; ++i) {
        const int j = rng.uniform_int(i, available - 1);
        std::swap(candidates[static_cast<std::size_t>(i)], candidates[static_cast<std::size_t>(j)]);
        offer.push_back(*candidates[static_cast<std::size_t>(i)]);
    }
    return offer;
}
