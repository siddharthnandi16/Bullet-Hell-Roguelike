#include "run/stage_runner.h"

#include <stdexcept>

StageRunner::StageRunner(StagePlan plan, const ContentDatabase& db)
    : plan_(std::move(plan)), db_(db) {}

std::vector<std::string> StageRunner::tick(const ConditionContext& world) {
    if (!current_)
        throw std::logic_error("StageRunner::tick: no wave is running");
    if (current_->finished())
        throw std::logic_error("StageRunner::tick: the current wave has already ended");

    current_->tick(world);

    if (!current_->finished() || ended_reported_) return {};
    ended_reported_ = true;

    // Triggers fire only when the wave ends cleared. A timed-out wave fires nothing.
    if (!current_->cleared()) return {};

    // next_wave_ counts the waves started so far, so it is also the position of the wave that just ended.
    std::vector<std::string> ids;
    for (const CutsceneTrigger& t : plan_.triggers)
        if (t.after_wave == static_cast<int>(next_wave_))
            ids.push_back(t.cutscene_id);
    return ids;
}

bool StageRunner::wave_ended() const {
    return current_ && current_->finished();
}

bool StageRunner::wave_cleared() const {
    return current_ && current_->finished() && current_->cleared();
}

StageEvent StageRunner::next() {
    if (boss_defeated_)
        return {StageEventKind::Complete, {}};
    if (boss_started_)
        throw std::logic_error("StageRunner::next: the boss fight is still running");
    if (current_ && !current_->finished())
        throw std::logic_error("StageRunner::next: the current wave is still running");

    current_.reset();
    ended_reported_ = false;

    if (next_wave_ < plan_.waves.size()) {
        const std::string& id = plan_.waves[next_wave_].wave_id;
        ++next_wave_;
        current_.emplace(db_.waves.at(id), db_);
        return {StageEventKind::StartWave, id};
    }

    boss_started_ = true;
    return {StageEventKind::StartBoss, plan_.boss_id};
}

void StageRunner::on_boss_defeated() {
    if (!boss_started_)
        throw std::logic_error("StageRunner::on_boss_defeated: the boss has not started");
    boss_defeated_ = true;
}

const std::vector<WeaponShot>& StageRunner::shots() const {
    static const std::vector<WeaponShot> none;
    return current_ ? current_->shots() : none;
}

const std::vector<PatternStart>& StageRunner::pattern_starts() const {
    static const std::vector<PatternStart> none;
    return current_ ? current_->pattern_starts() : none;
}

EnemyPool& StageRunner::enemies() {
    if (!current_)
        throw std::logic_error("StageRunner::enemies: no wave is running");
    return current_->enemies();
}

const EnemyPool& StageRunner::enemies() const {
    if (!current_)
        throw std::logic_error("StageRunner::enemies: no wave is running");
    return current_->enemies();
}

const StagePlan& StageRunner::plan() const {
    return plan_;
}

const WaveDef& StageRunner::ended_wave() const {
    if (!current_)
        throw std::logic_error("StageRunner::ended_wave: no wave has been started");
    // next() increments next_wave_ when it starts a wave, so the current wave is at next_wave_ - 1.
    return db_.waves.at(plan_.waves[next_wave_ - 1].wave_id);
}

int StageRunner::ended_wave_frames() const {
    return current_ ? current_->wave_frame() : 0;
}