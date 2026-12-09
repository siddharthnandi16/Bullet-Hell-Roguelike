#pragma once
#include <map>
#include <string>
#include <vector>

#include "content/stage_def.h"
#include "content/wave_pool.h"

class Rng;
struct WaveDef;   // defined in data/content_database.h

struct PlannedWave {
    int position = 0;        // 1-based index in this stage's sequence
    std::string wave_id;
};

// The fixed sequence for one visit to a stage. Built once, before the stage starts.
struct StagePlan {
    std::string stage_id;
    Difficulty difficulty = Difficulty::Easy;
    std::string boss_id;
    std::vector<PlannedWave> waves;
    std::vector<CutsceneTrigger> triggers;
};

// Chooses the wave count and the waves for one visit. `pool` must be the pool
// that `stage` names for `difficulty`. Throws DataError if the stage has no
// variant at that difficulty, or if the pool does not match the variant.
StagePlan build_stage_plan(const StageDef& stage, Difficulty difficulty,
                           const WavePool& pool,
                           const std::map<std::string, WaveDef>& waves,
                           Rng& rng);
