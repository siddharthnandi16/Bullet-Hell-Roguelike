#pragma once
#include <set>
#include <string>
#include <vector>
#include "content/stage_def.h"

enum class SelectMode { Practice, Run };

// Saved across runs. Only real runs add to it. Practice never does.
struct ProfileProgress {
    std::set<std::string> entered_stages;
};

struct StageEntry {
    std::string stage_id;
    Difficulty difficulty;
    bool selectable;
    std::string reason;    // shown when not selectable; empty otherwise
};

// Practice: everything is selectable.
// Run: a stage is selectable once entered (stage 1 always is). Hard is locked when
// run_hard_locked is true, with reason "Continue used this run".
std::vector<StageEntry> build_stage_select(const std::vector<StageDef>& stages,
                                           SelectMode mode,
                                           const ProfileProgress& progress,
                                           bool run_hard_locked);

// Call when a real run enters a stage. Never call in practice mode.
void record_entered(ProfileProgress& progress, const std::string& stage_id);
