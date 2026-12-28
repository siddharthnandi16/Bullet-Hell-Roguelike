#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "data/content_database.h"
#include "gameplay/wave_runner.h"
#include "run/stage_plan.h"

enum class StageEventKind { StartWave, StartBoss, Complete };

struct StageEvent {
    StageEventKind kind;
    std::string id;   // wave id or boss id; empty for Complete
};

// Runs one StagePlan. Owns the WaveRunner for the current wave.
// The game loop owns the clock and the cutscene queue.
class StageRunner {
public:
    StageRunner(StagePlan plan, const ContentDatabase& db);

    // Advances the current wave by one frame. Returns the cutscene ids to queue
    // on the frame the wave ends cleared, in data order. Empty otherwise.
    // Only call while a wave is running.
    std::vector<std::string> tick(const ConditionContext& world);

    // True once the current wave has ended, whether cleared or timed out.
    bool wave_ended() const;

    // True if the current wave ended cleared rather than timed out.
    bool wave_cleared() const;

    // Call when the previous wave has ended and the cutscene queue is empty.
    // Returns the next wave, then the boss once the waves run out.
    // After on_boss_defeated, returns Complete.
    StageEvent next();

    // Call when the boss fight ends in defeat.
    void on_boss_defeated();

    // Output of the current wave, valid until the next tick.
    // Empty when no wave is running.
    const std::vector<WeaponShot>& shots() const;
    const std::vector<PatternStart>& pattern_starts() const;

    EnemyPool& enemies();
    const EnemyPool& enemies() const;

    const StagePlan& plan() const;
    
        // The wave that most recently started. Valid until next() is called again.
    const WaveDef& ended_wave() const;

    // Frames the most recent wave ran for. Valid until next() is called again.
    int ended_wave_frames() const;
private:
    StagePlan plan_;
    const ContentDatabase& db_;
    std::size_t next_wave_ = 0;          // index into plan_.waves of the next wave to start
    std::optional<WaveRunner> current_;
    bool boss_started_ = false;
    bool boss_defeated_ = false;
     bool ended_reported_ = false;   // true once tick has reported the current wave's end
};