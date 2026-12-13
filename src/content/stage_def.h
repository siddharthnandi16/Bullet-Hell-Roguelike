#pragma once
#include <string>
#include <vector>

enum class Difficulty { Easy, Hard };

// Two endings only. The source is the difficulty of the stage before the final stage.
enum class Ending { Secret, Bad };

// Fires after the wave at this 1-based position in the stage's sequence ends cleared.
struct CutsceneTrigger {
    int after_wave = 0;
    std::string cutscene_id;
};

struct StageVariant {
    Difficulty difficulty = Difficulty::Easy;
    std::string wave_pool_id;   // references wave_pools/*.json
    std::string boss_id;        // references bosses/*.json
    int min_waves = 0;          // at least 2, so the two intro waves always fit
    int max_waves = 0;
    bool requires_no_continue = false;  // true for hard variants
};

struct StageDef {
    std::string id;             // e.g. "stage_03"
    std::string name;
    std::string background;
    std::string image;          // optional stage picture for the stage select frame; empty = none
    bool is_start = false;      // stage 1: one variant
    bool is_final = false;      // final stage: one variant
    std::string next_stage;     // empty only on the final stage
    std::vector<StageVariant> variants;          // 1 for start and final, 2 otherwise
    std::vector<CutsceneTrigger> cutscene_triggers;

    // Returns nullptr if the stage has no variant of that difficulty.
    const StageVariant* variant(Difficulty d) const;
};

// Maps the difficulty of the stage before the final stage to an ending.
// Hard gives Secret. Easy gives Bad.
Ending select_ending(Difficulty source_difficulty, bool one_credit);
