#pragma once
#include "data/content_database.h"
#include "enemy.h"

#include <cstddef>
#include <vector>

// Tracks progress through one wave's spawn list.
struct WaveCursor {
    std::size_t next_spawn = 0;        // index of the next SpawnDef to use
    std::size_t next_owner_index = 0;  // unique index given to each enemy's script
};

// Creates every enemy whose start_frame has been reached. frame is measured from the wave's start.
void spawn_due_enemies(const WaveDef& wave, int frame, const ContentDatabase& db,
                       WaveCursor& cursor, std::vector<Enemy>& enemies);

// True once every spawn in the wave has been created.
bool all_spawns_made(const WaveDef& wave, const WaveCursor& cursor);

// Runs one wave frame by frame. The wave and database must outlive the runner.
class WaveRunner {
public:
    WaveRunner(const WaveDef& wave, const ContentDatabase& db);
    std::vector<Enemy>& enemies() { return enemies_; };
    // Spawns due enemies, updates them, and records the shots they fired.
    void tick(const ConditionContext& world);

    // True when all spawns are made and no enemies remain, or the timeout is reached.
    bool finished() const;

    const std::vector<Enemy>& enemies() const { return enemies_; }
    const std::vector<WeaponShot>& shots() const { return shots_; }
    int wave_frame() const { return wave_frame_; }

private:
    const WaveDef& wave_;
    const ContentDatabase& db_;
    WaveCursor cursor_;
    std::vector<Enemy> enemies_;
    std::vector<WeaponShot> shots_;
    int wave_frame_ = 0;
};