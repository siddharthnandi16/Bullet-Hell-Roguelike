#pragma once

#include <optional>
#include <set>
#include <string>

#include "content/stage_def.h"
#include "data/content_database.h"

// What the run's progression allows for a stage. Continue locks are not here;
// they belong to the run and are applied by the stage select screen.
enum class StageStatus { Locked, NotEnoughLives, Replay, Selectable };

class Progression {
public:
    explicit Progression(const ContentDatabase& db);   // unlocks the start stage

    const std::set<std::string>& unlocked() const;
    const std::set<std::string>& cleared() const;

    bool is_unlocked(const std::string& stage_id) const;
    bool is_replay(const std::string& stage_id) const;   // cleared earlier in this run

    // Locked: not unlocked. NotEnoughLives: a replay that would leave no lives.
    // Replay: a cleared stage with enough lives. Selectable: unlocked and not cleared.
    StageStatus stage_status(const std::string& stage_id, int lives) const;

    // True for Selectable and Replay.
    bool can_start(const std::string& stage_id, int lives) const;

    void on_stage_cleared(const StageDef& stage, Difficulty played);

    std::optional<Difficulty> last_cleared_difficulty() const;

private:
    std::set<std::string> unlocked_;
    std::set<std::string> cleared_;
    std::optional<Difficulty> last_cleared_;
};
