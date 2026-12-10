#include <optional>
#include <set>
#include <string>

#include "content/stage_def.h"
#include "data/content_database.h"

class Progression {
public:
    explicit Progression(const ContentDatabase& db);   // unlocks the start stage

    const std::set<std::string>& unlocked() const;
    const std::set<std::string>& cleared() const;

    bool is_unlocked(const std::string& stage_id) const;
    bool is_replay(const std::string& stage_id) const;   // cleared earlier in this run

    // False if the stage is locked, or if it is a replay and the replay
    // would leave no lives. Blocked at one life, as agreed.
    bool can_start(const std::string& stage_id, int lives) const;

    void on_stage_cleared(const StageDef& stage, Difficulty played);

    std::optional<Difficulty> last_cleared_difficulty() const;

private:
    std::set<std::string> unlocked_;
    std::set<std::string> cleared_;
    std::optional<Difficulty> last_cleared_;
};