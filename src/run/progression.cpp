#include "run/progression.h"

#include <stdexcept>

namespace {

// A replay costs one life. At one life it would end the run, so it is blocked.
constexpr int kReplayLifeCost = 1;
constexpr int kMinLivesToReplay = kReplayLifeCost + 1;

}  // namespace

Progression::Progression(const ContentDatabase& db) {
    const StageDef* start = nullptr;
    for (const auto& entry : db.stages) {
        if (entry.second.is_start) start = &entry.second;
    }
    // check_start_and_final runs at load, so a start stage always exists.
    if (start == nullptr)
        throw std::logic_error("progression: no start stage in the database");

    unlocked_.insert(start->id);
}

const std::set<std::string>& Progression::unlocked() const {
    return unlocked_;
}

const std::set<std::string>& Progression::cleared() const {
    return cleared_;
}

bool Progression::is_unlocked(const std::string& stage_id) const {
    return unlocked_.count(stage_id) > 0;
}

bool Progression::is_replay(const std::string& stage_id) const {
    return cleared_.count(stage_id) > 0;
}

StageStatus Progression::stage_status(const std::string& stage_id, int lives) const {
    if (!is_unlocked(stage_id)) return StageStatus::Locked;
    if (!is_replay(stage_id)) return StageStatus::Selectable;
    if (lives < kMinLivesToReplay) return StageStatus::NotEnoughLives;
    return StageStatus::Replay;
}

bool Progression::can_start(const std::string& stage_id, int lives) const {
    const StageStatus status = stage_status(stage_id, lives);
    return status == StageStatus::Selectable || status == StageStatus::Replay;
}

void Progression::on_stage_cleared(const StageDef& stage, Difficulty played) {
    if (!is_unlocked(stage.id))
        throw std::logic_error("progression: stage '" + stage.id +
                               "' was cleared but never unlocked");

    cleared_.insert(stage.id);

    // The final stage has no next stage, so next_stage is empty.
    if (!stage.next_stage.empty()) unlocked_.insert(stage.next_stage);

    last_cleared_ = played;
}

std::optional<Difficulty> Progression::last_cleared_difficulty() const {
    return last_cleared_;
}
