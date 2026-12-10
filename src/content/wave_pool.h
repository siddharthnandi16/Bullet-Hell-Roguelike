#pragma once
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "content/stage_def.h"

class Rng;
struct WaveDef;   // defined in data/content_database.h

// Difficulty of the wave is WaveDef::difficulty; a 1 is an intro wave.
struct WavePoolEntry {
    std::string wave_id;                 // references waves/*.json
    std::map<Difficulty, int> weight;    // 0 means never picked at that difficulty
};

struct WavePool {
    std::string id;
    std::vector<WavePoolEntry> entries;
};

// Uniform pick of a wave count in [variant.min_waves, variant.max_waves].
int pick_wave_count(const StageVariant& variant, Rng& rng);

// Picks `count` distinct entries by weight for this difficulty, then orders them:
//  - the first two are always difficulty 1
//  - the rest are sorted by WaveDef::difficulty, ascending
// Throws DataError if `count` < 2, or if fewer than `count` entries have weight > 0.
std::vector<std::string> select_waves(const WavePool& pool, Difficulty difficulty,
                                      int count,
                                      const std::map<std::string, WaveDef>& waves,
                                      Rng& rng);