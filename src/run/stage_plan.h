#pragma once
#include <string>
#include <vector>
#include "content/stage_def.h"
#include "content/wave_pool.h"

struct PlannedWave {
    int position;          // 1-based index in this stage's sequence
    std::string wave_id;
};

// The fixed sequence for one visit to a stage. Built once, before the stage starts.
struct StagePlan {
    std::string stage_id;
    Difficulty difficulty;
    std::string boss_id;
    std::vector<PlannedWave> waves;
    std::vector<CutsceneTrigger> triggers;
};

StagePlan build_stage_plan(const StageDef& stage, Difficulty difficulty,
                           const WavePool& pool, Rng& rng);
