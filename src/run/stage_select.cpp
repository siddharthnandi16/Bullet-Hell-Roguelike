#include "run/stage_select.h"

#include <utility>

namespace {

constexpr const char* kNotReached = "Not reached yet";
constexpr const char* kHardLocked = "Continue used this run";

}  // namespace

std::vector<StageEntry> build_stage_select(const std::vector<StageDef>& stages,
                                           SelectMode mode,
                                           const ProfileProgress& progress,
                                           bool run_hard_locked) {
    std::vector<StageEntry> entries;

    for (const StageDef& stage : stages) {
        // In a run, a stage is reachable once it has been entered. The start stage always is.
        const bool reached = stage.is_start || progress.entered_stages.count(stage.id) > 0;

        for (const StageVariant& v : stage.variants) {
            StageEntry e;
            e.stage_id = stage.id;
            e.difficulty = v.difficulty;

            if (mode == SelectMode::Practice) {
                e.selectable = true;
            } else if (!reached) {
                e.selectable = false;
                e.reason = kNotReached;
            } else if (v.requires_no_continue && run_hard_locked) {
                e.selectable = false;
                e.reason = kHardLocked;
            } else {
                e.selectable = true;
            }

            entries.push_back(std::move(e));
        }
    }
    return entries;
}

void record_entered(ProfileProgress& progress, const std::string& stage_id) {
    progress.entered_stages.insert(stage_id);
}
