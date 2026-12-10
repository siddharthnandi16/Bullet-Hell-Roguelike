#include "content/wave_pool.h"

#include <algorithm>
#include <string>
#include <vector>

#include "data/content_database.h"   // WaveDef
#include "data/json_loader.h"        // DataError
#include "util/rng.h"                // Rng: uniform_int(lo, hi) is inclusive on both ends

namespace {

// Removes and returns one wave id from `candidates`, chosen with probability
// proportional to its weight at `d`. Each call removes one entry, so the same
// wave can never be drawn twice.
std::string draw_weighted(std::vector<const WavePoolEntry*>& candidates, Difficulty d,
                          Rng& rng) {
    int total = 0;
    for (const WavePoolEntry* e : candidates) total += e->weight.at(d);

    int r = rng.uniform_int(0, total - 1);
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        r -= candidates[i]->weight.at(d);
        if (r < 0) {
            std::string id = candidates[i]->wave_id;
            candidates.erase(candidates.begin() + static_cast<std::ptrdiff_t>(i));
            return id;
        }
    }
    // Unreachable when weights are positive and total is correct.
    throw DataError("weighted draw fell through; weights are inconsistent");
}

int difficulty_of(const std::map<std::string, WaveDef>& waves, const std::string& id,
                  const std::string& pool_id) {
    auto it = waves.find(id);
    if (it == waves.end())
        throw DataError("wave pool '" + pool_id + "': unknown wave '" + id + "'");
    return it->second.difficulty;
}

}  // namespace

int pick_wave_count(const StageVariant& variant, Rng& rng) {
    return rng.uniform_int(variant.min_waves, variant.max_waves);
}

std::vector<std::string> select_waves(const WavePool& pool, Difficulty difficulty,
                                      int count,
                                      const std::map<std::string, WaveDef>& waves,
                                      Rng& rng) {
    if (count < 2)
        throw DataError("wave pool '" + pool.id + "': a stage needs at least 2 waves, asked for " +
                        std::to_string(count));

    // Entries with weight > 0 at this difficulty are the only ones eligible.
    std::vector<const WavePoolEntry*> eligible;
    for (const WavePoolEntry& e : pool.entries)
        if (e.weight.at(difficulty) > 0) eligible.push_back(&e);

    if (static_cast<int>(eligible.size()) < count)
        throw DataError("wave pool '" + pool.id + "': needs " + std::to_string(count) +
                        " waves with weight > 0, has " + std::to_string(eligible.size()));

    // Split eligible entries into intro waves (difficulty 1) and the rest.
    std::vector<const WavePoolEntry*> intro;
    std::vector<const WavePoolEntry*> others;
    for (const WavePoolEntry* e : eligible) {
        if (difficulty_of(waves, e->wave_id, pool.id) == 1) intro.push_back(e);
        else others.push_back(e);
    }
    if (intro.size() < 2)
        throw DataError("wave pool '" + pool.id + "': needs two intro waves (difficulty 1)");

    // The two intro slots are always filled, from the intro group only.
    std::vector<std::string> picked;
    picked.push_back(draw_weighted(intro, difficulty, rng));
    picked.push_back(draw_weighted(intro, difficulty, rng));

    // The remaining slots come from everything not yet picked. Any further intro
    // waves drawn here sort to the front with the first two.
    std::vector<const WavePoolEntry*> rest;
    rest.insert(rest.end(), intro.begin(), intro.end());
    rest.insert(rest.end(), others.begin(), others.end());
    for (int i = 2; i < count; ++i)
        picked.push_back(draw_weighted(rest, difficulty, rng));

    // Easier to harder. Every intro wave has difficulty 1, so the two intro picks
    // stay first. stable_sort keeps the draw order among equal difficulties.
    std::stable_sort(picked.begin(), picked.end(),
                     [&](const std::string& a, const std::string& b) {
                         return difficulty_of(waves, a, pool.id) <
                                difficulty_of(waves, b, pool.id);
                     });
    return picked;
}
