#pragma once
#include "data/content_database.h"
#include "enemy.h"

#include <cstddef>
#include <vector>

// Tracks progress through one wave's spawn list.
struct WaveCursor {
    std::size_t next_spawn = 0;        // index of the next SpawnDef to use
    std::size_t next_owner_index = 0;  // index given to each enemy's script, used in error messages
};

// Creates every enemy whose start_frame has been reached. frame is measured from the wave's start.
void spawn_due_enemies(const WaveDef& wave, int frame, const ContentDatabase& db,
                       WaveCursor& cursor, EnemyPool& enemies);

// True once every spawn in the wave has been created.
bool all_spawns_made(const WaveDef& wave, const WaveCursor& cursor);

// Runs one wave frame by frame. The wave and database must outlive the runner.
class WaveRunner {
public:
    WaveRunner(const WaveDef& wave, const ContentDatabase& db);

    EnemyPool& enemies() { return enemies_; }
    const EnemyPool& enemies() const { return enemies_; }

    // Spawns due enemies, updates them, and records the shots and pattern starts they produced.
    void tick(const ConditionContext& world);

    // True when all spawns are made and no enemies remain, or the timeout is reached.
    bool finished() const;

    // This frame's output. Valid until the next tick.
    const std::vector<WeaponShot>& shots() const { return shots_; }
    const std::vector<PatternStart>& pattern_starts() const { return pattern_starts_; }

    int wave_frame() const { return wave_frame_; }
      bool cleared() const;

private:
    const WaveDef& wave_;
    const ContentDatabase& db_;
    WaveCursor cursor_;
    EnemyPool enemies_;
    std::vector<WeaponShot> shots_;
    std::vector<PatternStart> pattern_starts_;
    int wave_frame_ = 0;
};
